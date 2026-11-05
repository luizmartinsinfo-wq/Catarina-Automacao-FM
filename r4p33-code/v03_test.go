package main

import (
	"context"
	"encoding/base64"
	"encoding/json"
	"net/http"
	"net/http/httptest"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

const fakeGoogleCredential = "FAKE_GOOGLE_KEY_ONLY_FOR_UNIT_TESTS_12345"

func TestSavedCredentialEncryptedAndReusableAfterRestart(t *testing.T) {
	s, _ := fixture(t)
	if e := s.saveCredential("google", fakeGoogleCredential, false); e != nil {
		t.Fatal(e)
	}
	b, e := os.ReadFile(filepath.Join(s.dir, "chaves-api.json"))
	if e != nil {
		t.Fatal(e)
	}
	if strings.Contains(string(b), fakeGoogleCredential) {
		t.Fatal("credential persisted in plaintext")
	}
	again, e := openStore(s.dir)
	if e != nil {
		t.Fatal(e)
	}
	key, e := again.loadCredential("google")
	if e != nil || key != fakeGoogleCredential {
		t.Fatal("saved credential not recovered after restart", e)
	}
}
func TestCredentialStatusAndBackupNeverReturnSecret(t *testing.T) {
	a, _ := testApp(t)
	r := request(t, a, "POST", "/api/credentials", map[string]any{"provider": "google", "key": fakeGoogleCredential}, "", "", true)
	if r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	for _, path := range []string{"/api/credentials", "/api/state", "/api/backup"} {
		r = request(t, a, "GET", path, nil, "", "", true)
		if r.Code != 200 || strings.Contains(r.Body.String(), fakeGoogleCredential) {
			t.Fatal("secret exposed or endpoint failed", path)
		}
		if path == "/api/credentials" && !strings.Contains(r.Body.String(), `"google":true`) {
			t.Fatal("missing saved status")
		}
	}
}
func TestCredentialProvidersAndDeletionRemainIndependent(t *testing.T) {
	s, _ := fixture(t)
	s.saveCredential("google", fakeGoogleCredential, false)
	other := "FAKE_OPENAI_UNIT_TEST_KEY_123456789"
	s.saveCredential("openai", other, false)
	if e := s.saveCredential("google", "", true); e != nil {
		t.Fatal(e)
	}
	if key, e := s.loadCredential("google"); e != nil || key != "" {
		t.Fatal("credential not removed")
	}
	if key, e := s.loadCredential("openai"); e != nil || key != other {
		t.Fatal("other provider credential changed", e)
	}
}
func TestCredentialFailureNeverReplacesExistingKey(t *testing.T) {
	s, _ := fixture(t)
	s.saveCredential("google", fakeGoogleCredential, false)
	before, _ := os.ReadFile(filepath.Join(s.dir, "chaves-api.json"))
	for _, bad := range []string{"short", "••••••••••••••••", "key-with\nline-break-123456789"} {
		if e := s.saveCredential("google", bad, false); e == nil {
			t.Fatal("invalid key accepted")
		}
	}
	after, _ := os.ReadFile(filepath.Join(s.dir, "chaves-api.json"))
	if string(before) != string(after) {
		t.Fatal("valid credential was replaced")
	}
}
func TestModifiedCredentialCipherFailsClosed(t *testing.T) {
	s, _ := fixture(t)
	s.saveCredential("google", fakeGoogleCredential, false)
	path := filepath.Join(s.dir, "chaves-api.json")
	b, _ := os.ReadFile(path)
	var v credentialFile
	json.Unmarshal(b, &v)
	cipher, _ := base64.StdEncoding.DecodeString(v.Keys["google"])
	cipher[len(cipher)-1] ^= 255
	v.Keys["google"] = base64.StdEncoding.EncodeToString(cipher)
	b, _ = json.Marshal(v)
	os.WriteFile(path, b, 0600)
	if key, e := s.loadCredential("google"); e == nil || key != "" {
		t.Fatal("tampered credential accepted")
	}
}
func TestQueueDragMovesEntryAmongDuplicateTracks(t *testing.T) {
	a, tr := testApp(t)
	entries := []Entry{{ID: "first", TrackID: tr[0].ID}, {ID: "second", TrackID: tr[0].ID}, {ID: "third", TrackID: tr[1].ID}}
	a.store.update(func(st *State) error { st.Queue = entries; return nil })
	r := request(t, a, "POST", "/api/queue", map[string]any{"action": "reorder", "entryId": "second", "beforeId": "first"}, "", "", true)
	if r.Code != 200 || a.store.state.Queue[0].ID != "second" || a.store.state.Queue[1].ID != "first" {
		t.Fatal("wrong duplicate entry moved", r.Body.String())
	}
	r = request(t, a, "POST", "/api/queue", map[string]any{"action": "reorder", "entryId": "second", "beforeId": ""}, "", "", true)
	if r.Code != 200 || a.store.state.Queue[2].ID != "second" {
		t.Fatal("move to end failed")
	}
	again, e := openStore(a.store.dir)
	if e != nil || again.state.Queue[2].ID != "second" {
		t.Fatal("drag order lost after restart")
	}
}
func TestQueueDragStaleAnchorDoesNotChangeProgramming(t *testing.T) {
	a, tr := testApp(t)
	a.store.update(func(st *State) error {
		st.Queue = []Entry{{ID: "a", TrackID: tr[0].ID}, {ID: "b", TrackID: tr[1].ID}}
		return nil
	})
	before, _ := json.Marshal(a.store.state.Queue)
	for _, body := range []map[string]any{{"action": "reorder", "entryId": "a", "beforeId": "already-played"}, {"action": "reorder", "entryId": "already-played", "beforeId": "b"}, {"action": "add", "trackIds": []string{tr[2].ID}, "beforeId": "already-played"}} {
		r := request(t, a, "POST", "/api/queue", body, "", "", true)
		if r.Code != 400 {
			t.Fatal("stale drop accepted")
		}
		after, _ := json.Marshal(a.store.state.Queue)
		if string(before) != string(after) {
			t.Fatal("stale drag changed programming")
		}
	}
}
func TestQueueDropInsertsBeforeAnchorAndKeepsArrowControls(t *testing.T) {
	a, tr := testApp(t)
	a.store.update(func(st *State) error {
		st.Queue = []Entry{{ID: "a", TrackID: tr[0].ID}, {ID: "b", TrackID: tr[1].ID}}
		return nil
	})
	r := request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "trackIds": []string{tr[2].ID}, "beforeId": "b"}, "", "", true)
	if r.Code != 200 || len(a.store.state.Queue) != 3 || a.store.state.Queue[1].TrackID != tr[2].ID {
		t.Fatal("insert position")
	}
	id := a.store.state.Queue[1].ID
	r = request(t, a, "POST", "/api/queue", map[string]any{"action": "move", "entryId": id, "direction": -1}, "", "", true)
	if r.Code != 200 || a.store.state.Queue[0].ID != id {
		t.Fatal("arrow stopped working")
	}
	r = request(t, a, "POST", "/api/queue", map[string]any{"action": "remove", "entryId": id}, "", "", true)
	if r.Code != 200 || len(a.store.state.Queue) != 2 {
		t.Fatal("remove stopped working")
	}
}
func TestGoogleSingleInstructionStaysOutOfTranscript(t *testing.T) {
	temp := t.TempDir()
	source := filepath.Join(temp, "source.wav")
	writeTone(source, .1, 220)
	wav, _ := os.ReadFile(source)
	instruction := "Tom jornalístico natural, sem ler esta instrução."
	transcript := "Catarina FM 87,9."
	srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		var p map[string]any
		json.NewDecoder(r.Body).Decode(&p)
		part := p["input"].([]any)[0].(map[string]any)["content"].([]any)[0].(map[string]any)
		if part["text"] != transcript {
			t.Error("instruction entered transcript")
		}
		style := part["annotations"].([]any)[0].(map[string]any)["style"].(string)
		if !strings.Contains(style, instruction) || strings.Contains(style, "LEGACY_CONTEXT") {
			t.Error("single instruction not respected")
		}
		json.NewEncoder(w).Encode(map[string]any{"steps": []any{map[string]any{"type": "model_output", "content": []any{map[string]string{"type": "audio", "data": base64.StdEncoding.EncodeToString(wav)}}}}})
	}))
	defer srv.Close()
	e := googleSpeech(context.Background(), SpeechRequest{Key: fakeGoogleCredential, Voice: "Charon", Text: transcript, Instruction: instruction, Scene: "LEGACY_CONTEXT", Context: "LEGACY_CONTEXT", Speed: 1}, filepath.Join(temp, "out.wav"), srv.URL, srv.Client())
	if e != nil {
		t.Fatal(e)
	}
}
