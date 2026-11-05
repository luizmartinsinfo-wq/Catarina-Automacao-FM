package main

import (
	"math"
	"testing"
)

func syntheticFadeTrack(loudSeconds, quietSeconds float64) *mediaTrack {
	const rate = 1000
	total := int((loudSeconds + quietSeconds) * rate)
	pcm := make([]int16, total*2)
	for i := 0; i < int(loudSeconds*rate); i++ {
		pcm[2*i], pcm[2*i+1] = 18000, 18000
	}
	return &mediaTrack{kind: "music", sampleRate: rate, pcm16: pcm}
}

func TestAutomaticSegueDetectsSustainedQuietTail(t *testing.T) {
	track := syntheticFadeTrack(12, 4)
	lead := detectQuietTail(track)
	if lead < 4 || lead > 4.3 {
		t.Fatalf("4s de silencio final deviam antecipar o SEGUE; obtido %.3f", lead)
	}
	track.quietLead = lead
	if got := cueLeadForTrack(track, 1.5); got != lead {
		t.Fatalf("antecipacao de silencio ignorada: %.3f", got)
	}
	cut := syntheticFadeTrack(14, 0)
	if got := detectQuietTail(cut); got != 0 || cueLeadForTrack(cut, 0) != 2 {
		t.Fatalf("final com som deve usar 2s: silence %.2f, segue %.2f", got, cueLeadForTrack(cut, 0))
	}
}

func TestAutomaticSegueManualAndJingleSafety(t *testing.T) {
	track := syntheticFadeTrack(11, 5)
	track.quietLead = detectQuietTail(track)
	track.segueLead = 3
	if got := cueLeadForTrack(track, 2); got != 3 {
		t.Fatalf("SEGUE manual deveria prevalecer sobre inteligencia: %.2f", got)
	}
	track.segueLead = 1
	if got := cueLeadForTrack(track, 2); got != 1 {
		t.Fatalf("SEGUE manual em 1s deveria prevalecer sobre crossfade de 2s: %.2f", got)
	}
	track.kind = "jingle"
	track.segueLead, track.quietLead = 0, 5
	if got := cueLeadForTrack(track, 0); got != 0 {
		t.Fatalf("vinheta nao pode ser cortada automaticamente: %.2f", got)
	}
}

func TestAutomaticSegueDoesNotInferQuietAcrossWholeAnalysisWindow(t *testing.T) {
	// Quiet content is not necessarily silence between records. With no
	// audible boundary observed, prefer the operator's conservative 2s cue.
	track := syntheticFadeTrack(10, 14)
	if got := detectQuietTail(track); got != 0 {
		t.Fatalf("12s completos abaixo do limiar nao bastam para assumir fim: %.2f", got)
	}
	if got := cueLeadForTrack(track, 0); got != 2 {
		t.Fatalf("sem deteccao segura, SEGUE padrao deve ser 2s: %.2f", got)
	}
}

func TestMixerStartsMusicSegueBeforeTheEndWithoutSilence(t *testing.T) {
	first := syntheticFadeTrack(8, 2)
	first.token = "musica"
	first.quietLead = detectQuietTail(first)
	next := syntheticFadeTrack(5, 0)
	next.token = "vinheta"
	m := newMediaMixer(first, 0, 1)
	if err := m.enqueueAuto(next, 1.5); err != nil {
		t.Fatal(err)
	}
	if len(m.autoQueue) != 1 || m.autoQueue[0].cueLeadSec < 2 {
		t.Fatalf("ponto antecipado nao preparado: %+v", m.autoQueue)
	}
	format := pcmFormat{sampleRate: 1000, channels: 2, bits: 16, validBits: 16, blockAlign: 4}
	buffer := make([]byte, 4*100)
	startedAt := math.NaN()
	for i := 0; i < 100; i++ {
		if _, err := m.renderAudio(buffer, format); err != nil {
			t.Fatal(err)
		}
		if m.next != nil && math.IsNaN(startedAt) {
			startedAt = m.main.position / float64(m.main.track.sampleRate)
		}
	}
	if math.IsNaN(startedAt) || startedAt < 7.6 || startedAt > 8.1 {
		t.Fatalf("transicao deveria iniciar ao entrar no silencio final (8s): %.3f", startedAt)
	}
}
