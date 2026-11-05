package main

import "testing"

func TestNativeMixerMetersKeepSignalBeforeAirMute(t *testing.T) {
	samples := make([]float32, 44100*2)
	for i := range samples {
		samples[i] = 0.25
	}
	track := &mediaTrack{name: "teste.mp3", sampleRate: 44100, samples: samples}
	m := newMediaMixer(track, 0, 0)
	format := pcmFormat{sampleRate: 44100, channels: 2, bits: 16, validBits: 16, blockAlign: 4}
	buffer := make([]byte, 4410*format.blockAlign)
	if _, err := m.renderAudio(buffer, format); err != nil {
		t.Fatal(err)
	}
	left, right := m.levels()
	if left != 0 || right != 0 {
		t.Fatalf("com volume AR 0, a placa deve receber silêncio: %f %f", left, right)
	}
	left, right = m.sourceLevels()
	if left <= 0 || right <= 0 {
		t.Fatalf("os VUs individuais devem continuar medindo o áudio: %f %f", left, right)
	}
	m.setPaused(true)
	if _, err := m.renderAudio(buffer, format); err != nil {
		t.Fatal(err)
	}
	left, right = m.sourceLevels()
	if left != 0 || right != 0 {
		t.Fatal("pausa real deve zerar os medidores individuais")
	}
}
