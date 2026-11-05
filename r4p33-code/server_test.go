package main

import (
	"bytes"
	"context"
	"encoding/json"
	"io"
	"net/http"
	"net/http/httptest"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func testApp(t *testing.T) (*App, []Track) {
	s, tr := fixture(t)
	return &App{store: s, token: strings.Repeat("a", 64), host: "127.0.0.1:18790", shutdown: make(chan struct{}, 1)}, tr
}
func request(t *testing.T, a *App, method, path string, body any, origin, owner string, auth bool) *httptest.ResponseRecorder {
	t.Helper()
	var reader io.Reader
	if body != nil {
		b, e := json.Marshal(body)
		if e != nil {
			t.Fatal(e)
		}
		reader = bytes.NewReader(b)
	}
	r := httptest.NewRequest(method, "http://"+a.host+path, reader)
	if auth {
		r.AddCookie(&http.Cookie{Name: "catarina_session", Value: a.token})
	}
	if origin != "" {
		r.Header.Set("Origin", origin)
	}
	r.Header.Set("X-Playout-Owner", owner)
	w := httptest.NewRecorder()
	a.handler().ServeHTTP(w, r)
	return w
}
func TestLocalSessionAuthAndOrigin(t *testing.T) {
	a, _ := testApp(t)
	if r := request(t, a, "GET", "/api/state", nil, "", "", false); r.Code != 401 {
		t.Fatal(r.Code)
	}
	if r := request(t, a, "GET", "/api/state", nil, "https://evil.example", "", true); r.Code != 403 {
		t.Fatal(r.Code)
	}
	if r := request(t, a, "GET", "/?token="+a.token, nil, "", "", false); r.Code != 303 || !strings.Contains(r.Header().Get("Set-Cookie"), "HttpOnly") {
		t.Fatal("bootstrap", r.Code)
	}
	if r := request(t, a, "GET", "/api/state", nil, "", "", true); r.Code != 200 {
		t.Fatal(r.Code)
	}
}
func TestOnlyOnePlayoutWindowAndAtomicTake(t *testing.T) {
	a, tr := testApp(t)
	owner := "window-one-123456789"
	if r := request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	if r := request(t, a, "POST", "/api/lease", map[string]string{"owner": "window-two-123456789"}, "", "", true); r.Code != 409 {
		t.Fatal("two owners accepted")
	}
	a.store.update(func(st *State) error {
		st.Tracks[0].Kind = "commercial"
		st.Queue = []Entry{{ID: uid(), TrackID: tr[0].ID}}
		return nil
	})
	if r := request(t, a, "POST", "/api/take", map[string]bool{"onlyMusic": true}, "", owner, true); r.Code != 409 || len(a.store.state.Queue) != 1 {
		t.Fatal("commercial overlapped music")
	}
	if r := request(t, a, "POST", "/api/take", map[string]bool{}, "", "wrong-owner", true); r.Code != 409 {
		t.Fatal("unleased playback")
	}
	if r := request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true); r.Code != 200 || len(a.store.state.Queue) != 0 {
		t.Fatal("queue not consumed", r.Body.String())
	}
}
func TestMediaSupportsSeekAndCannotReadArbitraryPaths(t *testing.T) {
	a, tr := testApp(t)
	r := httptest.NewRequest("GET", "http://"+a.host+"/api/media/"+tr[0].ID, nil)
	r.AddCookie(&http.Cookie{Name: "catarina_session", Value: a.token})
	r.Header.Set("Range", "bytes=0-43")
	w := httptest.NewRecorder()
	a.handler().ServeHTTP(w, r)
	if w.Code != 206 || w.Body.Len() != 44 || w.Body.String()[:4] != "RIFF" {
		t.Fatal("range not supported", w.Code)
	}
	if r := request(t, a, "GET", "/api/media/not-a-track", nil, "", "", true); r.Code != 404 {
		t.Fatal("unregistered media allowed")
	}
}
func TestInvalidScheduleAndSettingsAreRejected(t *testing.T) {
	a, _ := testApp(t)
	if r := request(t, a, "POST", "/api/schedule", map[string]any{"schedule": Schedule{Name: "Test", At: "99:00", Days: []int{5}}}, "", "", true); r.Code != 400 {
		t.Fatal("invalid schedule")
	}
	settings := a.store.state.Settings
	settings.Crossfade = 900
	if r := request(t, a, "POST", "/api/settings", settings, "", "", true); r.Code != 400 {
		t.Fatal("invalid settings")
	}
}
func TestSpeechHTTPContractAndNoErrorAsAudio(t *testing.T) {
	var called bool
	key := "test-api-key-never-persisted"
	srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		called = true
		if r.Header.Get("Authorization") != "Bearer "+key {
			t.Error("missing auth")
		}
		var payload map[string]any
		json.NewDecoder(r.Body).Decode(&payload)
		if payload["model"] != "gpt-4o-mini-tts" || payload["response_format"] != "mp3" || payload["input"] != "Bom dia" {
			t.Error("wrong speech contract", payload)
		}
		w.Header().Set("Content-Type", "audio/mpeg")
		w.Write([]byte("ID3\x04\x00\x00test-mp3"))
	}))
	defer srv.Close()
	path := filepath.Join(t.TempDir(), "voice.mp3")
	e := cloudSpeech(context.Background(), SpeechRequest{Text: "Bom dia", Voice: "onyx", Speed: 1, Key: key}, path, srv.URL, srv.Client())
	if e != nil || !called {
		t.Fatal(e)
	}
	b, _ := os.ReadFile(path)
	if !bytes.HasPrefix(b, []byte("ID3")) {
		t.Fatal("audio missing")
	}
	bad := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) { w.Write([]byte(`{"error":"proxy failure"}`)) }))
	defer bad.Close()
	path2 := filepath.Join(t.TempDir(), "bad.mp3")
	if e = cloudSpeech(context.Background(), SpeechRequest{Voice: "onyx", Key: key}, path2, bad.URL, bad.Client()); e == nil {
		t.Fatal("JSON saved as audio")
	}
	if _, e = os.Stat(path2); !os.IsNotExist(e) {
		t.Fatal("invalid output exists")
	}
}
