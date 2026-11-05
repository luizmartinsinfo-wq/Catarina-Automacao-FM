package main

import "testing"

func TestDetachedPrewarmOnlyAllowsDirectAudioWithoutTouchingTransport(t *testing.T) {
	base := automationHealthResult{
		Mode: "sem_proximo_preparado", AudioPlaying: true,
		RemainingSec: 50, NextCandidate: nextAudioCandidate{EntryID: "entry1", TrackID: "music1", Status: "arquivo_direto"},
	}
	if !shouldWarmDetachedNext(base) {
		t.Fatal("arquivo direto deveria poder ser preparado na memoria")
	}
	tests := []struct {
		name string
		edit func(*automationHealthResult)
	}{
		{"interface presente", func(h *automationHealthResult) { h.Mode = "interface_ativa" }},
		{"wasapi parado", func(h *automationHealthResult) { h.AudioPlaying = false }},
		{"pausa", func(h *automationHealthResult) { h.AudioPaused = true }},
		{"proximo reservado", func(h *automationHealthResult) { h.PreparedEntry = "entry1" }},
		{"comando tts", func(h *automationHealthResult) { h.NextCandidate.Status = "requer_resolucao_do_motor" }},
		{"comando pausa", func(h *automationHealthResult) { h.NextCandidate.Status = "comando_pausa" }},
		{"proximo vazio", func(h *automationHealthResult) { h.NextCandidate.EntryID = "" }},
		{"fim iminente", func(h *automationHealthResult) { h.RemainingSec = 5 }},
		{"muito cedo", func(h *automationHealthResult) { h.RemainingSec = 150 }},
	}
	for _, tt := range tests {
		t.Run(tt.name, func(t *testing.T) {
			h := base
			tt.edit(&h)
			if shouldWarmDetachedNext(h) {
				t.Fatal("preparacao permitida em estado proibido")
			}
		})
	}
}
