package main

import "testing"

// Reproduces the operator's actual GRADE: an ordinary song is on air, a bed
// is inserted after it, and another song is already prepared behind the bed.
// The old fix only enabled the loop when the bed was the FIRST PLAY.
func TestOfficialGradeBedLoopsAfterPreviousMusicAndWaitsForManualNext(t *testing.T) {
	mk := func(token, kind string, frames int) *mediaTrack {
		samples := make([]int16, frames*2)
		for i := range samples {
			samples[i] = 11000
		}
		return &mediaTrack{name: token, token: token, kind: kind, sampleRate: 100, pcm16: samples}
	}
	song := mk("musica-inicial", "music", 80)
	bed := mk("trilha-inserida", "bed", 40)
	after := mk("musica-apos-trilha", "music", 120)
	m := newMediaMixer(song, 0, 1)
	m.officialBedLoops = true
	if err := m.enqueueAuto(bed, 0.1); err != nil {
		t.Fatal(err)
	}
	if err := m.enqueueAuto(after, 0); err != nil {
		t.Fatal(err)
	}
	format := pcmFormat{sampleRate: 100, channels: 2, bits: 16, validBits: 16, blockAlign: 4}
	buffer := make([]byte, format.blockAlign*10)
	bedStarted := false
	for i := 0; i < 50; i++ {
		ended, err := m.renderAudio(buffer, format)
		if err != nil || ended {
			t.Fatalf("a GRADE parou: quadro %d, ended=%v, err=%v", i, ended, err)
		}
		p := m.programProgress()
		if p.CurrentEntry == bed.token {
			bedStarted = true
			if !p.Looping || p.NextEntry != after.token {
				t.Fatalf("trilha na GRADE perdeu o loop ou a reserva: %+v", p)
			}
		} else if bedStarted {
			t.Fatalf("trilha avançou sozinha sem PRÓXIMO: %+v", p)
		}
	}
	if !bedStarted {
		t.Fatal("trilha nunca entrou após a música anterior")
	}
	if m.programProgress().Transitions < 6 {
		t.Fatal("trilha não repetiu várias vezes")
	}
	if err := m.skipToQueued(); err != nil {
		t.Fatalf("PRÓXIMO deveria avançar para a música preparada: %v", err)
	}
	if p := m.programProgress(); p.CurrentEntry != after.token || p.Looping {
		t.Fatalf("PRÓXIMO não saiu corretamente da trilha: %+v", p)
	}
}

func TestOfficialGradeDirectQueueDoesNotBreakBedLoop(t *testing.T) {
	bed := &mediaTrack{name: "bed", token: "bed", kind: "bed", sampleRate: 100, pcm16: make([]int16, 40*2)}
	song := &mediaTrack{name: "song", token: "song", kind: "music", sampleRate: 100, pcm16: make([]int16, 60*2)}
	m := newMediaMixer(bed, 0, 1)
	m.officialBedLoops = true
	m.enableLoop(bed, bed, 0.1)
	if err := m.queue(song, 0.25); err != nil {
		t.Fatal(err)
	}
	format := pcmFormat{sampleRate: 100, channels: 2, bits: 16, validBits: 16, blockAlign: 4}
	for i := 0; i < 20; i++ {
		if ended, err := m.renderAudio(make([]byte, format.blockAlign*10), format); err != nil || ended {
			t.Fatalf("loop interrompido: %v, %v", ended, err)
		}
		if p := m.programProgress(); !p.Looping || p.CurrentEntry != bed.token || p.NextEntry != song.token {
			t.Fatalf("reserva de música causou transição automática: %+v", p)
		}
	}
	if err := m.skipToQueued(); err != nil {
		t.Fatal(err)
	}
	if p := m.programProgress(); p.CurrentEntry != song.token || p.Looping {
		t.Fatalf("PRÓXIMO não avançou: %+v", p)
	}
}
