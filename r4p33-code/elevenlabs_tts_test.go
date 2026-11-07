package main

import (
	"context"
	"encoding/json"
	"net/http"
	"net/http/httptest"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func TestElevenLabsSpeechSavesMP3(t *testing.T) {
	var gotKey, gotText, gotModel string
	server := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		if r.URL.Path != "/v1/text-to-speech/JBFqnCBsd6RMkjVDRZzb" { t.Errorf("unexpected path %s", r.URL.Path) }
		if r.URL.Query().Get("output_format") != "mp3_44100_128" { t.Error("incorrect output format") }
		gotKey = r.Header.Get("xi-api-key")
		var body struct {
			Text string `json:"text"`
			Model string `json:"model_id"`
			Settings struct { Speed float64 `json:"speed"` } `json:"voice_settings"`
		}
		if err := json.NewDecoder(r.Body).Decode(&body); err != nil { t.Errorf("invalid request: %v", err) }
		gotText, gotModel = body.Text, body.Model
		if body.Settings.Speed != 1.0 { t.Errorf("unexpected speed %.2f", body.Settings.Speed) }
		_, _ = w.Write([]byte("ID3\x03\x00\x00\x00\x00\x00\x00"))
	}))
	defer server.Close()
	path := filepath.Join(t.TempDir(), "locucao.mp3")
	q := SpeechRequest{Key: "safe-elevenlabs-key-test", Voice: "JBFqnCBsd6RMkjVDRZzb", Text: "Bom dia, Catarina FM!", Speed: 1}
	if err := elevenLabsSpeech(context.Background(), q, path, server.URL, server.Client()); err != nil { t.Fatal(err) }
	if gotKey != q.Key || gotText != q.Text || gotModel != "eleven_multilingual_v2" { t.Fatalf("unexpected request: key=%v text=%q model=%q", gotKey == q.Key, gotText, gotModel) }
	if data, err := os.ReadFile(path); err != nil || string(data[:3]) != "ID3" { t.Fatalf("mp3 not saved: %v", err) }
}

func TestElevenLabsSpeechRejectsNonAudio(t *testing.T) {
	server := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		_, _ = w.Write([]byte(`{"error":"not an mp3"}`))
	}))
	defer server.Close()
	path := filepath.Join(t.TempDir(), "locucao.mp3")
	err := elevenLabsSpeech(context.Background(), SpeechRequest{Key: "safe-elevenlabs-key-test", Voice: "JBFqnCBsd6RMkjVDRZzb", Text: "Teste", Speed: 1}, path, server.URL, server.Client())
	if err == nil || !strings.Contains(err.Error(), "MP3") { t.Fatalf("expected non-MP3 rejection, got %v", err) }
	if _, err := os.Stat(path); !os.IsNotExist(err) { t.Fatalf("invalid output file written: %v", err) }
}
