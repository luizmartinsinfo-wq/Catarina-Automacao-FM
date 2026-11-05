//go:build windows

package main

import (
	"errors"
	"time"
)

// The audit registry is only populated after a successful experimental
// reservation. It is guarded by nativeOfficialSystem.opMu on Windows.
var nativeOfficialDetachedHistory detachedPlaybackHistory

// EXPERIMENTAL ONLY. The operator transport remains authoritative. The
// audio is prepared before locking; at the commit we revalidate its queue
// identity, current WASAPI entry and lease, then undo enqueue on save error.
func (a *App) enqueueDetachedNext(health automationHealthResult, now time.Time) error {
	if !a.canExperimentallyEnqueue(health) {
		return nil
	}
	a.store.mu.Lock()
	entry := a.store.state.Queue[0]
	track, found := a.store.trackLocked(entry.TrackID)
	a.store.mu.Unlock()
	if !found || track.Path == "" {
		return errors.New("faixa direta nao encontrada")
	}
	decoded, err := prepareDetachedPCM(entry, track)
	if err != nil {
		return err
	}

	mgr := &nativeOfficialSystem
	mgr.opMu.Lock()
	defer mgr.opMu.Unlock()
	mgr.mu.Lock()
	current := mgr.current
	mgr.mu.Unlock()
	if current == nil {
		return errors.New("WASAPI ja encerrado")
	}
	if err = a.queueDetachedPCM(health, now, entry, track, decoded, current.mixer); err != nil {
		return err
	}
	item := nativeTakenTrack{entry: entry, track: track, created: time.Now()}
	nativeOfficialRecovery.remember(current.session, item)
	nativeOfficialDetachedHistory.remember(current.session, entry, track)
	nativeOfficialReserved = &struct {
		item    nativeTakenTrack
		session string
	}{item: item, session: current.session}
	return nil
}

// Observe a real mixer token, not the intention to queue a file. Persistence
// is outside opMu so an RDS or disk stall cannot block operator transport.
func (a *App) observeDetachedAudio() error {
	mgr := &nativeOfficialSystem
	mgr.opMu.Lock()
	mgr.mu.Lock()
	current := mgr.current
	mgr.mu.Unlock()
	session := ""
	progress := nativeProgramProgress{}
	if current != nil {
		session = current.session
		progress = current.mixer.programProgress()
	}
	events := nativeOfficialDetachedHistory.observe(session, progress)
	mgr.opMu.Unlock()
	return a.applyDetachedPlaybackAudit(events)
}
