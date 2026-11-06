package main

import (
	"bytes"
	"os"
	"path/filepath"
	"testing"
	"time"
)

func TestNativeClockStagingMakesHCPlayable(t *testing.T) {
	root := t.TempDir()
	for _, tc := range []struct{ mime, ext string }{
		{"audio/wav", ".wav"}, {"audio/mpeg", ".mp3"},
	} {
		t.Run(tc.ext, func(t *testing.T) {
			data := []byte("synthetic-clock-bytes-" + tc.ext)
			media := &ClockMedia{Audio: data, MIME: tc.mime, Minute: time.Now().Unix() / 60,
				Track: Track{ID: "@HC", Title: "Hora certa"}}
			if err := stageNativeClock(root, media); err != nil {
				t.Fatal(err)
			}
			if filepath.Ext(media.Track.Path) != tc.ext {
				t.Fatalf("extensao invalida: %q", media.Track.Path)
			}
			got, err := os.ReadFile(media.Track.Path)
			if err != nil || !bytes.Equal(got, data) {
				t.Fatalf("HC nao foi salvo sem alteracoes: %v", err)
			}
			entry := Entry{ID: uid(), TrackID: "@HC"}
			rememberNativeTake(entry, media.Track)
			defer consumeNativeTake(entry.ID)
			registered, err := getNativeTake(entry.ID, media.Track.ID)
			if err != nil || registered.track.Path != media.Track.Path {
				t.Fatalf("WASAPI recusou HC ja preparado: %v", err)
			}
		})
	}
}

func TestNativeClockStagingRejectsInvalidData(t *testing.T) {
	root := t.TempDir()
	for _, media := range []*ClockMedia{
		{MIME: "audio/wav", Minute: 1, Track: Track{ID: "@HC"}},
		{Audio: []byte("abc"), MIME: "text/plain", Minute: 1, Track: Track{ID: "@HC"}},
	} {
		if err := stageNativeClock(root, media); err == nil {
			t.Fatal("HC sem audio utilizavel foi aceito")
		}
	}
}
