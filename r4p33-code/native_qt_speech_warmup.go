package main

import (
	"context"
	"errors"
	"log"
	"strings"
	"time"
)

const (
	qtSpeechWarmMinRemaining = 15.0
	qtSpeechWarmMaxRemaining = 110.0
	qtSpeechWarmTimeout      = 40 * time.Second
	qtSpeechWarmRetryDelay   = 25 * time.Second
	qtSpeechWarmMaxAttempts  = 2
)

// Qt can request the existing voice service while a song is still playing.
// The decision is read-only: the queue is consumed only later by the mixer.
// The actual provider call is always run in a separate bounded goroutine.
func (a *App) qtSpeechWarmCandidate(health automationHealthResult, session string, now time.Time) (string, time.Time, bool) {
	if !a.nativeShell || !health.AudioPlaying || health.AudioPaused ||
		health.CurrentEntry == "" || health.PreparedEntry != "" || health.UpcomingClock != nil ||
		health.RemainingSec < qtSpeechWarmMinRemaining || health.RemainingSec > qtSpeechWarmMaxRemaining ||
		(health.Mode != "interface_ativa" && health.Mode != "relogio_independente" && health.Mode != "sem_proximo_preparado") {
		return "", time.Time{}, false
	}
	a.store.mu.Lock()
	defer a.store.mu.Unlock()
	st := &a.store.state
	if !a.qtContinuityAllowedLocked(session) || st.PauseHold || len(st.Queue) == 0 ||
		health.schedulerFingerprint != schedulerFingerprint(st) {
		return "", time.Time{}, false
	}
	head := st.Queue[0]
	if head.ID == "" || head.ID != health.NextCandidate.EntryID ||
		head.TrackID != health.NextCandidate.TrackID ||
		health.NextCandidate.Status != "requer_resolucao_do_motor" {
		return "", time.Time{}, false
	}
	if head.ScheduledAt != "" {
		scheduled, err := time.Parse(time.RFC3339, head.ScheduledAt)
		if err != nil || scheduled.After(now) {
			return "", time.Time{}, false
		}
	}
	// Never turn a manually triggered voice, live reading or unmixed bed into
	// an automatic playout. The ordinary preparation API still handles them.
	if speechModeForState(st, head.TrackID) != "auto" {
		return "", time.Time{}, false
	}
	bed := ""
	switch {
	case strings.HasPrefix(head.TrackID, speechPrefix):
		idx := speechIndex(st, head.TrackID)
		if idx < 0 {
			return "", time.Time{}, false
		}
		bed = st.SpeechCommands[idx].BedID
	case strings.HasPrefix(head.TrackID, smartPrefix):
		script, found := findSmartScript(st, strings.TrimPrefix(head.TrackID, smartPrefix))
		if !found {
			return "", time.Time{}, false
		}
		bed = script.BedID
	default:
		return "", time.Time{}, false
	}
	if bed != "" && bed != "none" {
		return "", time.Time{}, false
	}
	at := qtProjectedPlayTime(now, health.RemainingSec)
	if _, ready := qtPreparedVoice(st, head, at); ready {
		return "", time.Time{}, false
	}
	return head.ID, at, true
}

// Enforces the same owner/entry checks on both sides of provider preparation.
// A failed TTS is never silently skipped or replaced by a different audio.
func (a *App) prepareQtSpeech(ctx context.Context, session, entryID string, at time.Time) error {
	if ctx.Err() != nil || !a.qtContinuityAllows(session) || entryID == "" {
		return errors.New("Qt perdeu controle antes da preparacao TTS")
	}
	a.store.mu.Lock()
	if len(a.store.state.Queue) == 0 || a.store.state.Queue[0].ID != entryID || a.store.state.PauseHold {
		a.store.mu.Unlock()
		return errors.New("grade Qt mudou durante a preparacao TTS")
	}
	ref := a.store.state.Queue[0].TrackID
	mode := speechModeForState(&a.store.state, ref)
	a.store.mu.Unlock()
	if mode != "auto" {
		return errors.New("comando TTS nao e automatico")
	}
	var err error
	switch {
	case strings.HasPrefix(ref, speechPrefix):
		_, _, err = a.prepareSpeechEntry(ctx, entryID, at)
	case strings.HasPrefix(ref, smartPrefix):
		_, _, err = a.prepareSmartEntry(ctx, entryID, at)
	default:
		return errors.New("entrada nao e um comando TTS")
	}
	if err != nil {
		return err
	}
	if ctx.Err() != nil || !a.qtContinuityAllows(session) {
		return errors.New("Qt perdeu controle apos preparar TTS; audio nao reservado")
	}
	a.store.mu.Lock()
	defer a.store.mu.Unlock()
	if len(a.store.state.Queue) == 0 || a.store.state.Queue[0].ID != entryID {
		return errors.New("grade mudou durante TTS; nenhum audio reservado")
	}
	if _, valid := a.qtResolvedTrackAtLocked(a.store.state.Queue[0], at); !valid {
		return errors.New("TTS gerado invalido para o horario previsto")
	}
	return nil
}

type qtSpeechWarmResult struct {
	entryID string
	err     error
}

// Driven by the existing 3-second Go clock, never by the audio callback.
// One bounded background job at a time; failed entries are retried at most
// twice with a delay. A new queue head resets the budget.
type qtSpeechWarmWorker struct {
	results     chan qtSpeechWarmResult
	inFlight    bool
	entryID     string
	lastAttempt time.Time
	attempts    int
}

func (w *qtSpeechWarmWorker) tick(ctx context.Context, a *App, health automationHealthResult, session string, now time.Time) {
	if w.results == nil {
		w.results = make(chan qtSpeechWarmResult, 1)
	}
	select {
	case result := <-w.results:
		w.inFlight = false
		if result.err != nil && ctx.Err() == nil {
			log.Printf("Preparo TTS Qt %s: %v (comando preservado na grade)", result.entryID, result.err)
		}
	default:
	}
	entryID, playAt, eligible := a.qtSpeechWarmCandidate(health, session, now)
	if w.inFlight || !eligible || ctx.Err() != nil {
		return
	}
	if w.entryID != entryID {
		w.entryID = entryID
		w.attempts = 0
		w.lastAttempt = time.Time{}
	}
	if w.attempts >= qtSpeechWarmMaxAttempts ||
		(!w.lastAttempt.IsZero() && now.Sub(w.lastAttempt) < qtSpeechWarmRetryDelay) {
		return
	}
	w.lastAttempt = now
	w.attempts++
	w.inFlight = true
	go func() {
		attemptCtx, cancel := context.WithTimeout(ctx, qtSpeechWarmTimeout)
		defer cancel()
		err := a.prepareQtSpeech(attemptCtx, session, entryID, playAt)
		w.results <- qtSpeechWarmResult{entryID: entryID, err: err}
	}()
}
