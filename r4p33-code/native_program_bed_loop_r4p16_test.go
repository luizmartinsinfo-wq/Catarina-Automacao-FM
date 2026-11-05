package main

import (
	"encoding/binary"
	"testing"
	"time"
)

func TestNativeOfficialBedLoopsWithoutReservingNextGradeEntry(t *testing.T) {
	// Uma trilha curta de 0,5 s simula diversas voltas no mesmo PCM. O
	// motor nao pode publicar uma copia do entryId como se fosse PROXIMO.
	pcm := make([]int16, 50*2)
	for i := range pcm {
		pcm[i] = 12000
	}
	bed := &mediaTrack{name: "Trilha para locucao", token: "trilha-atual", kind: "bed", sampleRate: 100, pcm16: pcm}
	m := newMediaMixer(bed, 0, 1)
	m.enableLoop(bed, bed, .1)
	format := pcmFormat{sampleRate: 100, channels: 2, bits: 16, validBits: 16, blockAlign: 4}
	buffer := make([]byte, format.blockAlign*13)
	for i := 0; i < 35; i++ {
		ended, err := m.renderAudio(buffer, format)
		if err != nil || ended {
			t.Fatalf("loop encerrou no quadro %d: ended=%v err=%v", i, ended, err)
		}
		if binary.LittleEndian.Uint16(buffer[:2]) == 0 {
			t.Fatalf("trilha ficou muda na volta %d", i)
		}
		p := m.programProgress()
		if !p.Looping || p.CurrentEntry != "trilha-atual" || p.NextEntry != "" || p.Queued != 0 {
			t.Fatalf("loop confundido com proxima faixa: %+v", p)
		}
	}
	if got := m.programProgress().Transitions; got < 7 {
		t.Fatalf("audio nao completou repeticoes reais: %d", got)
	}
}

func TestNativeOfficialNextLeavesBedLoopAndNeverReturnsToOldBed(t *testing.T) {
	mkTrack := func(id, kind string) *mediaTrack {
		pcm := make([]int16, 80*2)
		for i := range pcm {
			pcm[i] = 8000
		}
		return &mediaTrack{name: id, token: id, kind: kind, sampleRate: 100, pcm16: pcm}
	}
	bed, song := mkTrack("trilha", "bed"), mkTrack("musica-seguinte", "music")
	m := newMediaMixer(bed, 0, 1)
	m.enableLoop(bed, bed, .1)
	if err := m.enqueueAuto(song, 0); err != nil {
		t.Fatal(err)
	}
	if got := m.programProgress().NextEntry; got != song.token {
		t.Fatalf("proximo manual nao assumiu o slot real: %q", got)
	}
	if err := m.skipToQueued(); err != nil {
		t.Fatalf("PROXIMO nao trocou a trilha: %v", err)
	}
	if p := m.programProgress(); p.CurrentEntry != song.token || p.Looping {
		t.Fatalf("LOOP nao terminou ao avancar: %+v", p)
	}
	format := pcmFormat{sampleRate: 100, channels: 2, bits: 16, validBits: 16, blockAlign: 4}
	for i := 0; i < 10; i++ {
		buffer := make([]byte, format.blockAlign*10)
		if _, err := m.renderAudio(buffer, format); err != nil {
			t.Fatal(err)
		}
	}
	if p := m.programProgress(); p.CurrentEntry == bed.token || p.NextEntry == bed.token {
		t.Fatalf("trilha antiga retornou depois da musica: %+v", p)
	}
}

func TestNativeOfficialLoopSuppressesDetachedAdvanceAndAttentionAlert(t *testing.T) {
	now := time.Now()
	health := classifyAutomationHealth(now.Add(-time.Minute), now, true,
		nativeProgramProgress{CurrentEntry: "bed-atual", RemainingSec: .2, Looping: true}, 12)
	if !health.Looping || health.NeedsAttention || health.Mode != "trilha_em_loop" {
		t.Fatalf("repeticao nativa foi confundida com falha de fila: %+v", health)
	}
	if shouldWarmQtNext(health) {
		t.Fatal("Qt tentou pre-carregar proximo item com trilha em LOOP")
	}
}
