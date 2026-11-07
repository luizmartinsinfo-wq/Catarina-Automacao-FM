package main

import (
	"context"
	"errors"
	"testing"
	"time"
)

func qtSpeechWarmFixture(t *testing.T) (*App, Entry, automationHealthResult) {
	t.Helper()
	a, command, _ := speechFixture(t)
	entry := queueSpeech(t, a, command)
	armQtContinuityForTest(a)
	health := automationHealthResult{
		Mode: "interface_ativa", AudioPlaying: true, CurrentEntry: "tocando", RemainingSec: 70,
		NextCandidate: nextAudioCandidate{EntryID: entry.ID, TrackID: entry.TrackID, Status: "requer_resolucao_do_motor"},
	}
	health.schedulerFingerprint = schedulerFingerprint(&a.store.state)
	return a, entry, health
}

func TestQtSpeechWarmupOnlyAutomaticAuthorizedAndUnprepared(t *testing.T) {
	a, entry, health := qtSpeechWarmFixture(t)
	now := time.Now()
	if selected, at, ok := a.qtSpeechWarmCandidate(health, qtTestSession, now); !ok || selected != entry.ID || at.Before(now.Add(60*time.Second)) {
		t.Fatal("Qt nao identificou TTS automatico pendente para o horario futuro")
	}
	checks := []struct {
		name   string
		change func(*App, *automationHealthResult)
	}{
		{"sem controle", func(a *App, _ *automationHealthResult) { a.store.lease = "browser" }},
		{"em pausa", func(_ *App, h *automationHealthResult) { h.AudioPaused = true }},
		{"sem audio", func(_ *App, h *automationHealthResult) { h.AudioPlaying = false }},
		{"horario iminente", func(_ *App, h *automationHealthResult) { h.RemainingSec = 8 }},
		{"fora do horizonte", func(_ *App, h *automationHealthResult) { h.RemainingSec = 200 }},
		{"bloco prioritario", func(_ *App, h *automationHealthResult) { h.UpcomingClock = &UpcomingBlock{Kind: "commercial"} }},
		{"PAUSA na grade", func(a *App, _ *automationHealthResult) { a.store.state.PauseHold = true }},
		{"manual", func(a *App, _ *automationHealthResult) {
			a.store.state.SpeechCommands[speechIndex(&a.store.state, a.store.state.Queue[0].TrackID)].DeliveryMode = "manual"
		}},
		{"leitura", func(a *App, _ *automationHealthResult) {
			a.store.state.SpeechCommands[speechIndex(&a.store.state, a.store.state.Queue[0].TrackID)].DeliveryMode = "text"
		}},
		{"entrada alterada", func(a *App, _ *automationHealthResult) { a.store.state.Queue[0].ID = "outra" }},
	}
	for _, tc := range checks {
		t.Run(tc.name, func(t *testing.T) {
			b, _, h := qtSpeechWarmFixture(t)
			b.store.mu.Lock()
			tc.change(b, &h)
			b.store.mu.Unlock()
			if _, _, ok := b.qtSpeechWarmCandidate(h, qtTestSession, now); ok {
				t.Fatal("Qt tentou gerar TTS nao autorizado")
			}
		})
	}
}

func TestQtSpeechWarmupAcceptsTTSWithBackgroundBed(t *testing.T) {
	a, entry, health := qtSpeechWarmFixture(t)
	a.store.mu.Lock()
	a.store.state.SpeechCommands[speechIndex(&a.store.state, entry.TrackID)].BedID = "trilha"
	a.store.mu.Unlock()
	id, _, eligible := a.qtSpeechWarmCandidate(health, qtTestSession, time.Now())
	if !eligible || id != entry.ID {
		t.Fatal("Qt deveria preparar TTS com trilha de fundo antes de entrar na grade")
	}
}

func TestQtSpeechWarmupDoesNotBlockClockOrConsumeQueue(t *testing.T) {
	a, entry, health := qtSpeechWarmFixture(t)
	started := make(chan struct{}, 1)
	release := make(chan struct{})
	a.synthesize = func(ctx context.Context, q SpeechRequest, path string) error {
		started <- struct{}{}
		select {
		case <-release:
			return writeTone(path, .2, 300)
		case <-ctx.Done():
			return ctx.Err()
		}
	}
	ctx, cancel := context.WithCancel(context.Background())
	defer cancel()
	var worker qtSpeechWarmWorker
	now := time.Now()
	begin := time.Now()
	worker.tick(ctx, a, health, qtTestSession, now)
	if time.Since(begin) > time.Second || !worker.inFlight {
		t.Fatal("geracao TTS bloqueou o relogio ou nao iniciou")
	}
	select {
	case <-started:
	case <-time.After(3 * time.Second):
		t.Fatal("motor TTS nao recebeu preparacao em segundo plano")
	}
	if len(a.store.state.Queue) != 1 || a.store.state.Queue[0].ID != entry.ID {
		t.Fatal("geracao pendente alterou a grade")
	}
	close(release)
	deadline := time.Now().Add(3 * time.Second)
	for worker.inFlight && time.Now().Before(deadline) {
		worker.tick(ctx, a, health, qtTestSession, time.Now())
		if worker.inFlight {
			time.Sleep(5 * time.Millisecond)
		}
	}
	if worker.inFlight {
		t.Fatal("TTS em segundo plano nao concluiu")
	}
	a.store.mu.Lock()
	defer a.store.mu.Unlock()
	if len(a.store.state.Queue) != 1 || a.store.state.Queue[0].ID != entry.ID ||
		a.store.state.Queue[0].Speech == nil {
		t.Fatal("locucao preparada nao foi preservada na mesma posicao da grade")
	}
	if _, ready := a.qtResolvedTrackAtLocked(a.store.state.Queue[0], qtProjectedPlayTime(now, health.RemainingSec)); !ready {
		t.Fatal("locucao antecipada nao esta valida para a transicao Qt")
	}
}

func TestQtSpeechWarmupFailurePreservesQueueAndRetryBudget(t *testing.T) {
	a, entry, health := qtSpeechWarmFixture(t)
	attempts := make(chan struct{}, 3)
	a.synthesize = func(context.Context, SpeechRequest, string) error {
		attempts <- struct{}{}
		return errors.New("servico TTS indisponivel no teste")
	}
	ctx, cancel := context.WithCancel(context.Background())
	defer cancel()
	var worker qtSpeechWarmWorker
	now := time.Now()
	for iteration := 0; iteration < 2; iteration++ {
		worker.tick(ctx, a, health, qtTestSession, now.Add(time.Duration(iteration)*30*time.Second))
		select {
		case <-attempts:
		case <-time.After(3 * time.Second):
			t.Fatal("tentativa TTS nao foi executada")
		}
		deadline := time.Now().Add(3 * time.Second)
		for worker.inFlight && time.Now().Before(deadline) {
			worker.tick(ctx, a, health, qtTestSession, now.Add(time.Duration(iteration)*30*time.Second))
			if worker.inFlight {
				time.Sleep(5 * time.Millisecond)
			}
		}
		if worker.inFlight {
			t.Fatal("tentativa TTS nao foi liberada")
		}
	}
	worker.tick(ctx, a, health, qtTestSession, now.Add(90*time.Second))
	if worker.inFlight || worker.attempts != qtSpeechWarmMaxAttempts ||
		len(a.store.state.Queue) != 1 || a.store.state.Queue[0].ID != entry.ID {
		t.Fatal("repeticoes excederam limite ou consumiram entrada TTS")
	}
}
