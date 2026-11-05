package main

import (
	"net/url"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func TestV482DurationPreviewStreamsOnlyAudioFiles(t *testing.T) {
	a, _ := testApp(t)
	dir := t.TempDir()
	audioPath := filepath.Join(dir, "Musica da radio.wav")
	if err := writeTone(audioPath, 2, 440); err != nil {
		t.Fatal(err)
	}
	address := "/api/files/audio-preview?path=" + url.QueryEscape(audioPath)
	r := request(t, a, "GET", address, nil, "", "", true)
	if r.Code != 200 || r.Body.Len() < 1000 {
		t.Fatalf("audio preview returned %d, bytes=%d", r.Code, r.Body.Len())
	}
	if err := os.WriteFile(filepath.Join(dir, "not_audio.txt"), []byte("hello"), 0600); err != nil {
		t.Fatal(err)
	}
	r = request(t, a, "GET", "/api/files/audio-preview?path="+url.QueryEscape(filepath.Join(dir, "not_audio.txt")), nil, "", "", true)
	if r.Code != 400 || !strings.Contains(r.Body.String(), "inválido") {
		t.Fatalf("non-audio could be previewed: %d %s", r.Code, r.Body.String())
	}
}
