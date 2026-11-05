package main

import (
	"testing"
)

func TestR4P24CueProgressiveWaitsForDecodedSamplesWithoutAdvancing(t *testing.T) {
	progress := &cuePCMProgress{}
	track := &mediaTrack{sampleRate: 10, pcm16: make([]int16, 20), stream: progress}
	voice := &mediaVoice{track: track}
	if l, r, available := voice.nextSample(10); !available || l != 0 || r != 0 || voice.position != 0 {
		t.Fatal("pré-escuta precisa aguardar amostras prontas sem perder o início")
	}
	track.pcm16[0], track.pcm16[1] = 16384, 8192
	track.pcm16[2], track.pcm16[3] = 16384, 8192
	progress.readyFrames.Store(2)
	l, r, available := voice.nextSample(10)
	if !available || l < .49 || r < .24 || voice.position != 1 {
		t.Fatalf("amostras publicadas precisam tocar imediatamente: l=%f r=%f pos=%f", l, r, voice.position)
	}
	progress.readyFrames.Store(10)
	progress.finished.Store(true)
	if track.frames() != 10 { t.Fatal("tempo final não acompanha decodificação concluída") }
}

func TestR4P24RegularAudioRemainsUnchangedWithoutStream(t *testing.T) {
	track := &mediaTrack{sampleRate: 10, pcm16: []int16{1000, 1000, 1000, 1000}}
	voice := &mediaVoice{track: track}
	_, _, available := voice.nextSample(10)
	if !available || voice.position != 1 { t.Fatal("playout normal não pode ser alterado") }
}
