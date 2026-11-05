package main

import (
	"errors"
	"time"
)

// A detached worker may decode a known, direct queue item in advance. It
// NEVER takes an item, reserves an audio slot, changes mixer state or skips
// a command. Only the existing atomic TAKE path may make those decisions.
func shouldWarmDetachedNext(health automationHealthResult) bool {
	return health.AudioPlaying && !health.AudioPaused &&
		health.Mode == "sem_proximo_preparado" &&
		health.PreparedEntry == "" &&
		health.UpcomingClock == nil &&
		health.NextCandidate.Status == "arquivo_direto" &&
		health.NextCandidate.EntryID != "" &&
		health.RemainingSec >= 12 && health.RemainingSec <= 100
}

func (a *App) warmDetachedNext(health automationHealthResult, now time.Time) error {
	if !shouldWarmDetachedNext(health) {
		return nil
	}
	a.store.mu.Lock()
	st := &a.store.state
	if st.PauseHold || len(st.Queue) == 0 || st.Queue[0].ID != health.NextCandidate.EntryID ||
		!shouldRunDetachedClock(a.store.leaseAt, now, health.AudioPlaying) {
		a.store.mu.Unlock()
		return errors.New("a grade ou o controle da interface mudou")
	}
	entry := st.Queue[0]
	track, exists := a.store.trackLocked(entry.TrackID)
	if classifyNextAudioCandidate(entry, track, exists, false).Status != "arquivo_direto" {
		a.store.mu.Unlock()
		return errors.New("a proxima entrada exige resolucao especial")
	}
	path := track.Path
	a.store.mu.Unlock()
	// This is a bounded, shared PCM cache; it does not enqueue the track.
	_, err := officialPCMCache.load(path)
	return err
}
