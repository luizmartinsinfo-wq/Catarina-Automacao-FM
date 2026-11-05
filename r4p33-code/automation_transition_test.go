package main

import (
	"testing"
	"time"
)

func TestExperimentalDetachedTransitionRejectsSchedulingAndCommands(t *testing.T) {
	h := automationHealthResult{
		Mode: "sem_proximo_preparado", AudioPlaying: true,
		CurrentEntry: "tocando", RemainingSec: 20,
		NextCandidate: nextAudioCandidate{EntryID: "proxima", TrackID: "audio", Status: "arquivo_direto"},
	}
	st := defaults()
	st.Queue = []Entry{{ID: "proxima", TrackID: "audio"}}
	h.schedulerFingerprint = schedulerFingerprint(&st)
	if !shouldExperimentallyEnqueue(h, &st) {
		t.Fatal("fila manual direta deveria ser aceita apenas no laboratorio")
	}
	tests := []struct {
		name string
		edit func(*automationHealthResult, *State)
	}{
		{"grade TXT ativa", func(_ *automationHealthResult, st *State) { st.Settings.TextPlanEnabled = true }},
		{"mapa comercial ativo", func(_ *automationHealthResult, st *State) { st.Settings.MapPlanEnabled = true }},
		{"grade em pausa", func(_ *automationHealthResult, st *State) { st.PauseHold = true }},
		{"agendamentos", func(_ *automationHealthResult, st *State) { st.Schedules = []Schedule{{ID: "clock"}} }},
		{"campanhas comerciais", func(_ *automationHealthResult, st *State) { st.Campaigns = []CommercialCampaign{{ID: "campaign"}} }},
		{"outra entrada", func(_ *automationHealthResult, st *State) { st.Queue[0].ID = "alterada" }},
		{"pausa do motor", func(h *automationHealthResult, _ *State) { h.AudioPaused = true }},
		{"proxima faixa ja preparada", func(h *automationHealthResult, _ *State) { h.PreparedEntry = "outra" }},
		{"TTS", func(h *automationHealthResult, _ *State) { h.NextCandidate.Status = "requer_resolucao_do_motor" }},
		{"audio ausente", func(h *automationHealthResult, _ *State) { h.AudioPlaying = false }},
		{"janela ativa", func(h *automationHealthResult, _ *State) { h.Mode = "interface_ativa" }},
		{"entrada sem identidade", func(h *automationHealthResult, _ *State) { h.NextCandidate.EntryID = "" }},
		{"antes da janela de transicao", func(h *automationHealthResult, _ *State) { h.RemainingSec = 35 }},
		{"fim muito proximo", func(h *automationHealthResult, _ *State) { h.RemainingSec = 3 }},
	}
	for _, tt := range tests {
		t.Run(tt.name, func(t *testing.T) {
			gotHealth, gotState := h, st
			gotState.Queue = append([]Entry(nil), st.Queue...)
			tt.edit(&gotHealth, &gotState)
			if shouldExperimentallyEnqueue(gotHealth, &gotState) {
				t.Fatal("transicao experimental autorizada em condicao proibida")
			}
		})
	}
}

func TestScheduledExperimentalTransitionHonorsDueClockAndMAPAPriority(t *testing.T) {
	brasil := time.FixedZone("BRT", -3*60*60)
	now := time.Date(2026, 10, 24, 9, 0, 5, 0, brasil)
	health := automationHealthResult{
		Mode: "sem_proximo_preparado", AudioPlaying: true,
		CurrentEntry: "atual", RemainingSec: 20,
		NextCandidate: nextAudioCandidate{EntryID: "mapa-1", Status: "arquivo_direto"},
	}
	st := defaults()
	st.Settings.MapPlanEnabled = true
	st.Settings.TextPlanEnabled = true
	st.Queue = []Entry{
		{ID: "mapa-1", TrackID: "comercial", BlockID: "mapa", BlockKind: "commercial", ScheduledAt: "2026-10-24T09:00:00-03:00"},
		{ID: "grade-1", TrackID: "musica", BlockID: "grade", BlockKind: "musical", ScheduledAt: "2026-10-24T09:00:00-03:00"},
	}
	health.schedulerFingerprint = schedulerFingerprint(&st)
	if !shouldExperimentallyEnqueueAt(health, &st, now) {
		t.Fatal("comercial ja vencido deveria poder ser preparado no laboratorio")
	}
	if shouldExperimentallyEnqueueAt(health, &st, now.Add(-10*time.Second)) {
		t.Fatal("comercial entrou antes da hora marcada")
	}
	health.UpcomingClock = &UpcomingBlock{Source: "MAPA", At: now.Add(10 * time.Second), Kind: "commercial"}
	if shouldExperimentallyEnqueueAt(health, &st, now) {
		t.Fatal("transicao passou por horario concorrente iminente")
	}
	health.UpcomingClock = nil
	st.Queue[0], st.Queue[1] = st.Queue[1], st.Queue[0]
	health.NextCandidate.EntryID = "grade-1"
	if shouldExperimentallyEnqueueAt(health, &st, now) {
		t.Fatal("musica saltou o comercial no empate de horario")
	}
}

func TestExperimentalTransitionIsDisabledByDefault(t *testing.T) {
	app := &App{}
	if app.canExperimentallyEnqueue(automationHealthResult{}) {
		t.Fatal("transicao experimental nunca deve iniciar por padrao")
	}
}
