package main

import (
	"testing"
	"time"
)

func detachedCommitFixture(t *testing.T) (*App, Entry, Track, automationHealthResult) {
	t.Helper()
	a, tracks := testApp(t)
	entry := Entry{ID: "proxima-faixa", TrackID: tracks[0].ID, Source: "manual"}
	if err := a.store.update(func(st *State) error {
		st.Queue = []Entry{entry, {ID: "depois", TrackID: tracks[1].ID}}
		st.Settings.MusicJingles = false
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	a.store.mu.Lock()
	a.store.leaseAt = time.Now().Add(-25 * time.Second)
	a.store.mu.Unlock()
	health := automationHealthResult{
		Mode: "sem_proximo_preparado", AudioPlaying: true,
		CurrentEntry: "tocando", RemainingSec: 20,
		NextCandidate: nextAudioCandidate{EntryID: entry.ID, TrackID: entry.TrackID, Status: "arquivo_direto"},
	}
	health.schedulerFingerprint = schedulerFingerprint(&a.store.state)
	return a, entry, tracks[0], health
}

func TestDetachedCommitConsumesOnlyExpectedHeadAndPersists(t *testing.T) {
	a, entry, track, health := detachedCommitFixture(t)
	if err := a.commitDetachedNext(health, entry, track); err != nil {
		t.Fatal(err)
	}
	if got := a.store.state.Queue; len(got) != 1 || got[0].ID != "depois" {
		t.Fatalf("entrada errada retirada da fila: %+v", got)
	}
	reopened, err := openStore(a.store.dir)
	if err != nil {
		t.Fatal(err)
	}
	if len(reopened.state.Queue) != 1 || reopened.state.Queue[0].ID != "depois" {
		t.Fatal("transicao nao foi persistida corretamente")
	}
}

func TestDetachedCommitRejectsChangedLeaseQueueOrTrack(t *testing.T) {
	tests := []struct {
		name   string
		change func(*App)
	}{
		{"janela voltou", func(a *App) { a.store.leaseAt = time.Now() }},
		{"cabeca mudou", func(a *App) { a.store.state.Queue[0].ID = "outra" }},
		{"arquivo editado", func(a *App) { a.store.state.Tracks[0].Title = "novo titulo" }},
		{"mapa ativado", func(a *App) { a.store.state.Settings.MapPlanEnabled = true }},
		{"grade pausada", func(a *App) { a.store.state.PauseHold = true }},
	}
	for _, tt := range tests {
		t.Run(tt.name, func(t *testing.T) {
			a, entry, track, health := detachedCommitFixture(t)
			a.store.mu.Lock()
			tt.change(a)
			expected := a.store.state.Queue[0].ID
			a.store.mu.Unlock()
			if err := a.commitDetachedNext(health, entry, track); err == nil {
				t.Fatal("mudanca concorrente deveria bloquear a transicao")
			}
			if len(a.store.state.Queue) != 2 || a.store.state.Queue[0].ID != expected {
				t.Fatalf("falha alterou a fila: %+v", a.store.state.Queue)
			}
		})
	}
}
