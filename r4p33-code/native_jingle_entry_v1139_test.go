package main

import (
	"encoding/binary"
	"math"
	"testing"
)

func testJingleEntryTone(kind string, fadeIn float64) *mediaTrack {
	samples := make([]int16, 200*2)
	for i := range samples {
		samples[i] = 6000
	}
	return &mediaTrack{kind: kind, sampleRate: 100, pcm16: samples, fadeInSec: fadeIn}
}

func TestWASAPIVinhetaStartsAtFullLevelDuringMusicOverlap(t *testing.T) {
	format := pcmFormat{sampleRate: 100, channels: 2, bits: 16, validBits: 16, blockAlign: 4}
	music := testJingleEntryTone("music", 0)
	vinheta := testJingleEntryTone("jingle", 0)
	mixer := newMediaMixer(music, 0, 1)
	if err := mixer.queue(vinheta, 1); err != nil {
		t.Fatal(err)
	}
	frame := make([]byte, 4)
	if _, err := mixer.renderAudio(frame, format); err != nil {
		t.Fatal(err)
	}
	first := int16(binary.LittleEndian.Uint16(frame[:2]))
	if math.Abs(float64(first)-12000) > 300 {
		t.Fatalf("a vinheta deve entrar sem fade no primeiro sample: recebeu %d, esperado ~12000", first)
	}
}

func TestWASAPIVinhetaRespeitaFadeInIndividualExplicito(t *testing.T) {
	format := pcmFormat{sampleRate: 100, channels: 2, bits: 16, validBits: 16, blockAlign: 4}
	mixer := newMediaMixer(testJingleEntryTone("music", 0), 0, 1)
	if err := mixer.queue(testJingleEntryTone("jingle", 1), 1); err != nil {
		t.Fatal(err)
	}
	frame := make([]byte, 4)
	if _, err := mixer.renderAudio(frame, format); err != nil {
		t.Fatal(err)
	}
	first := int16(binary.LittleEndian.Uint16(frame[:2]))
	if first < 5950 || first > 6150 {
		t.Fatalf("fade-in individual deve prevalecer: recebeu %d, esperado ~6060", first)
	}
}
