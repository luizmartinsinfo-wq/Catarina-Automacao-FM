package main

import "testing"

func TestNativePausedAudioKeepsStreamAndPosition(t *testing.T) {
	track := &mediaTrack{name: "teste.mp3", sampleRate: 44100, samples: make([]float32, 44100*2*3)}
	m := newMediaMixer(track, 0, 0.8)
	format := pcmFormat{sampleRate: 44100, channels: 2, bits: 16, validBits: 16, blockAlign: 4}
	buffer := make([]byte, 4410*format.blockAlign)
	if ended, err := m.renderAudio(buffer, format); err != nil || ended {
		t.Fatalf("a reprodução inicial não deve terminar: ended=%t err=%v", ended, err)
	}
	_, _, positionBefore, _ := m.rehearsalNowPlaying()
	m.setPaused(true)
	for i := 0; i < 5; i++ {
		for j := range buffer { buffer[j] = 0x55 }
		if ended, err := m.renderAudio(buffer, format); err != nil || ended {
			t.Fatalf("PAUSA não pode encerrar o WASAPI: ended=%t err=%v", ended, err)
		}
		for _, b := range buffer { if b != 0 { t.Fatal("PAUSA deve produzir somente silêncio") } }
	}
	_, _, positionPaused, _ := m.rehearsalNowPlaying()
	if positionPaused != positionBefore { t.Fatalf("posição mudou na pausa: %f -> %f", positionBefore, positionPaused) }
	m.setPaused(false)
	if ended, err := m.renderAudio(buffer, format); err != nil || ended {
		t.Fatalf("retomada não pode encerrar o áudio: ended=%t err=%v", ended, err)
	}
	_, _, positionAfter, _ := m.rehearsalNowPlaying()
	if positionAfter <= positionPaused { t.Fatalf("retomada não avançou: %f -> %f", positionPaused, positionAfter) }
}

func TestNativeMixerPauseSurvivesOutputSwitchClone(t *testing.T) {
	m := newMediaMixer(nil, 0, 0.8)
	m.setPaused(true)
	if !m.paused {
		t.Fatal("o canal deve permanecer pausado")
	}
	other := m.clone()
	if !other.paused {
		t.Fatal("a pausa precisa ser preservada ao trocar a placa")
	}
	other.setPaused(false)
	if other.paused || !m.paused {
		t.Fatal("retomar um canal não pode alterar o estado do canal anterior")
	}
}
