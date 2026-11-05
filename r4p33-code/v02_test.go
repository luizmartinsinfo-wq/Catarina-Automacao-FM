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

func TestLegacySettingsUpgradeWithoutLosingQueue(t *testing.T) {
	s, tr := fixture(t)
	s.update(func(st *State) error { st.Queue = []Entry{{ID: uid(), TrackID: tr[0].ID}}; return nil })
	b, _ := os.ReadFile(filepath.Join(s.dir, "cadastro.json"))
	var old map[string]any
	json.Unmarshal(b, &old)
	settings := old["settings"].(map[string]any)
	for _, k := range []string{"officialDevice", "buttonsDevice", "cueDevice", "buttonsVolume", "cueVolume"} {
		delete(settings, k)
	}
	delete(old, "roots")
	b, _ = json.Marshal(old)
	os.WriteFile(filepath.Join(s.dir, "cadastro.json"), b, 0600)
	upgraded, e := openStore(s.dir)
	if e != nil {
		t.Fatal(e)
	}
	if len(upgraded.state.Queue) != 1 || upgraded.state.Settings.ButtonsVolume != .8 || upgraded.state.Settings.CueVolume != .7 || upgraded.state.Roots == nil {
		t.Fatal("legacy state lost or invalid defaults")
	}
}
func TestCueMayShareAnyBroadcastOutput(t *testing.T) {
	s := defaults().Settings
	s.OfficialDevice = "board-1"
	s.ButtonsDevice = "board-2"
	s.CueDevice = "board-1"
	if !validSettings(s) {
		t.Fatal("cue should be allowed to share official output")
	}
	s.CueDevice = "board-2"
	if !validSettings(s) {
		t.Fatal("cue should be allowed to share buttons output")
	}
	s.CueDevice = "board-3"
	if !validSettings(s) {
		t.Fatal("three distinct outputs rejected")
	}
}
func TestExplorerListsFoldersAndAudioOnly(t *testing.T) {
	s, tr := fixture(t)
	os.Mkdir(filepath.Join(s.dir, "Vinhetas"), 0700)
	os.WriteFile(filepath.Join(s.dir, "texto.txt"), []byte("hidden from audio explorer"), 0600)
	path, parent, files, e := directoryListing(s.dir)
	if e != nil || path != s.dir || parent == "" {
		t.Fatal(e)
	}
	audio := 0
	for _, f := range files {
		if f.Name == "texto.txt" {
			t.Fatal("non-audio exposed in audio list")
		}
		if !f.Directory {
			audio++
		}
	}
	if audio != len(tr) {
		t.Fatal("wrong number of audio files", audio)
	}
	if !files[0].Directory {
		t.Fatal("folders must sort before files")
	}
}
func TestExplorerAddsSingleFileWithoutScanningOtherFolders(t *testing.T) {
	a, tr := testApp(t)
	a.store.update(func(st *State) error { st.Tracks = []Track{}; return nil })
	r := request(t, a, "POST", "/api/files/add", map[string]any{"paths": []string{tr[1].Path}, "kind": "jingle", "enqueue": true}, "", "", true)
	if r.Code != 200 || len(a.store.state.Tracks) != 1 || a.store.state.Tracks[0].Kind != "jingle" || len(a.store.state.Queue) != 1 {
		t.Fatal(r.Body.String())
	}
	r = request(t, a, "POST", "/api/files/add", map[string]any{"paths": []string{filepath.Join(a.store.dir, "absent.wav")}, "kind": "music", "enqueue": true}, "", "", true)
	if r.Code != 400 || len(a.store.state.Queue) != 1 {
		t.Fatal("missing file changed queue")
	}
}
func TestExplorerPinnedFolderSurvivesRestart(t *testing.T) {
	a, _ := testApp(t)
	r := request(t, a, "POST", "/api/files/root", map[string]any{"path": a.store.dir, "kind": "music"}, "", "", true)
	if r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	again, e := openStore(a.store.dir)
	if e != nil || len(again.state.Roots) != 1 {
		t.Fatal("pinned root lost", e)
	}
}
func TestGoogle38ContractUsesMetadataAndVerbatimText(t *testing.T) {
	path := filepath.Join(t.TempDir(), "source.wav")
	writeTone(path, .1, 220)
	wav, _ := os.ReadFile(path)
	key := "AIza-test-key-not-real-1234"
	text := "Bom dia, Catarina FM 87,9!"
	var called bool
	srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		called = true
		if r.Header.Get("x-goog-api-key") != key || r.URL.RawQuery != "" {
			t.Error("API credential contract")
		}
		var p map[string]any
		json.NewDecoder(r.Body).Decode(&p)
		if p["model"] != "gemini-3.8-flash-tts" {
			t.Error("wrong model")
		}
		part := p["input"].([]any)[0].(map[string]any)["content"].([]any)[0].(map[string]any)
		if part["text"] != text {
			t.Error("transcript modified")
		}
		style := part["annotations"].([]any)[0].(map[string]any)["style"].(string)
		if !strings.Contains(style, "Apresentador animado") || !strings.Contains(style, "Estúdio de rádio") {
			t.Error("direction metadata lost")
		}
		json.NewEncoder(w).Encode(map[string]any{"steps": []any{map[string]any{"type": "model_output", "content": []any{map[string]string{"type": "audio", "mime_type": "audio/wav", "data": base64.StdEncoding.EncodeToString(wav)}}}}})
	}))
	defer srv.Close()
	dest := filepath.Join(t.TempDir(), "tts.wav")
	e := googleSpeech(context.Background(), SpeechRequest{Key: key, Voice: "Charon", Text: text, Scene: "Estúdio de rádio", Context: "Apresentador animado", Speed: 1}, dest, srv.URL, srv.Client())
	if e != nil || !called {
		t.Fatal(e)
	}
	out, _ := os.ReadFile(dest)
	if string(out) != string(wav) {
		t.Fatal("Google WAV was altered or wrapped twice")
	}
}
func TestGoogleRejectsNoAudioAndNeverFallsBackModel(t *testing.T) {
	for _, status := range []int{200, 403, 404, 429} {
		srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
			w.WriteHeader(status)
			w.Write([]byte(`{"error":{"message":"not available"}}`))
		}))
		dest := filepath.Join(t.TempDir(), "tts.wav")
		e := googleSpeech(context.Background(), SpeechRequest{Key: "AIza-not-real-key-123456", Voice: "Charon", Text: "Teste", Speed: 1}, dest, srv.URL, srv.Client())
		srv.Close()
		if e == nil {
			t.Fatal("bad response accepted", status)
		}
		if _, e = os.Stat(dest); !os.IsNotExist(e) {
			t.Fatal("bad WAV persisted")
		}
	}
}
