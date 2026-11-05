package main

import (
	"testing"
	"time"
)

func TestImminentClockForecastKeepsMAPABeforeHardMusical(t *testing.T) {
	now := time.Date(2026, 10, 24, 8, 59, 40, 0, time.Local)
	planned := []namedClockSchedule{
		{Source: "GRADE", Kind: "musical", Block: Schedule{ID: "grade", Name: "Musical", At: "09:00", Days: []int{6}, Enabled: true, HardStart: true}},
		{Source: "MAPA", Kind: "commercial", Block: Schedule{ID: "mapa", Name: "Comercial", At: "09:00", Days: []int{6}, Enabled: true}},
	}
	got := imminentClockPriority(now, now.Add(30*time.Second), nil, planned)
	if got == nil || got.Source != "MAPA" || got.Kind != "commercial" {
		t.Fatalf("comercial perdeu prioridade no mesmo horario: %+v", got)
	}
	if early := imminentClockPriority(now, now.Add(10*time.Second), nil, planned); early != nil {
		t.Fatalf("horario futuro fora da janela bloqueou antecipacao: %+v", early)
	}
	if skipped := imminentClockPriority(now, now.Add(30*time.Second), map[string]bool{"mapa/2026-10-24": true}, planned); skipped == nil || skipped.Source != "GRADE" {
		t.Fatalf("bloco ja executado continuou prioritario: %+v", skipped)
	}
}

func TestNextUpcomingDisplaysCommercialWhenMusicalIsHard(t *testing.T) {
	s, _ := fixture(t)
	grade := makeTXTFolder(t, s.dir, "GRADE", "SABADO", "!09:00 HC, MUSICA\n")
	mapDir := makeTXTFolder(t, s.dir, "MAPA", "MAPA", "09:00 FARMACIA, VHT\n")
	if err := s.update(func(st *State) error {
		st.Settings.TextPlanEnabled = true
		st.Settings.TextPlanPath = grade
		st.Settings.MapPlanEnabled = true
		st.Settings.MapPlanPath = mapDir
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	got, err := s.nextUpcoming(time.Date(2026, 10, 24, 8, 59, 40, 0, time.Local))
	if err != "" || got == nil || got.Source != "MAPA" || got.Kind != "commercial" {
		t.Fatalf("previsao exibiu bloco incorreto: %+v, erro=%q", got, err)
	}
}

func TestUpcomingCommercialBlocksDetachedPrewarm(t *testing.T) {
	a, _ := testApp(t)
	now := time.Date(2026, 10, 24, 8, 59, 40, 0, time.Local)
	a.store.mu.Lock()
	a.store.state.Settings.MapPlanEnabled = true
	a.store.mu.Unlock()
	a.store.planMu.Lock()
	a.store.mapStatus.Blocks = []Schedule{{ID: "mapa", At: "09:00", Days: []int{6}, Enabled: true}}
	a.store.planMu.Unlock()
	clock := a.imminentClock(now, 40)
	if clock == nil || clock.Source != "MAPA" {
		t.Fatalf("MAPA iminente nao identificado: %+v", clock)
	}
	health := automationHealthResult{
		Mode: "sem_proximo_preparado", AudioPlaying: true, RemainingSec: 40,
		NextCandidate: nextAudioCandidate{EntryID: "music", Status: "arquivo_direto"},
		UpcomingClock: clock,
	}
	if shouldWarmDetachedNext(health) {
		t.Fatal("pre-carga de musica ignorou comercial iminente")
	}
	health.UpcomingClock = nil
	if !shouldWarmDetachedNext(health) {
		t.Fatal("sem bloco iminente a pre-carga direta deveria continuar disponivel")
	}
}
