package main

import "testing"

func testNativeTrack(name string) *mediaTrack {
	return &mediaTrack{name: name, sampleRate: 44100, samples: make([]float32, 44100*2)}
}

func TestSkipToQueuedRehearsal(t *testing.T) {
	first := testNativeTrack("primeiro.mp3")
	second := testNativeTrack("segundo.mp3")
	m := newMediaMixer(first, 0, 0.8)
	if err := m.skipToQueued(); err == nil {
		t.Fatal("skip without a prepared next track should fail")
	}
	if err := m.enqueueAuto(second, 0); err != nil {
		t.Fatal(err)
	}
	m.setPaused(true)
	if err := m.skipToQueued(); err != nil {
		t.Fatal(err)
	}
	name, _, elapsed, _ := m.rehearsalNowPlaying()
	if name != "segundo.mp3" || elapsed != 0 {
		t.Fatalf("unexpected next track: %q, %.2fs", name, elapsed)
	}
	if _, queued, paused := m.rehearsalProgress(); queued != 0 || paused {
		t.Fatalf("skip should resume and consume one queued item; queued=%d paused=%t", queued, paused)
	}
}

func TestSkipDuringCrossfade(t *testing.T) {
	first := testNativeTrack("primeiro.mp3")
	second := testNativeTrack("segundo.mp3")
	m := newMediaMixer(first, 0, 0.8)
	if err := m.queue(second, 2); err != nil { t.Fatal(err) }
	if err := m.skipToQueued(); err != nil { t.Fatal(err) }
	name, next, _, _ := m.rehearsalNowPlaying()
	if name != "segundo.mp3" || next != "" {
		t.Fatalf("crossfade skip should retain only the next item: %s -> %s", name, next)
	}
}
