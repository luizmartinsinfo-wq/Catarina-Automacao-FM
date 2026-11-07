//go:build windows

package main

import (
	"errors"
	"time"
)

func officialQtSession() string {
	mgr := &nativeOfficialSystem
	mgr.opMu.Lock()
	defer mgr.opMu.Unlock()
	mgr.mu.Lock()
	defer mgr.mu.Unlock()
	if mgr.current == nil {
		return ""
	}
	return mgr.current.session
}

// Go owns the transition even with an active Qt window. The same mixer token
// and atomic Store.update rules used in LAB-1J protect the queued entry.
func (a *App) enqueueQtNext(health automationHealthResult, now time.Time) error {
	mgr := &nativeOfficialSystem
	mgr.opMu.Lock()
	mgr.mu.Lock()
	current := mgr.current
	mgr.mu.Unlock()
	if current == nil || !a.qtContinuityAllows(current.session) {
		mgr.opMu.Unlock()
		return errors.New("sessao Qt nao esta autorizada")
	}
	session := current.session
	mgr.opMu.Unlock()

	if !a.canQtEnqueue(health, session, now) {
		return errors.New("fila ou controle Qt mudou durante a transicao")
	}
	a.store.mu.Lock()
	entry := a.store.state.Queue[0]
	track, found := a.qtResolvedTrackAtLocked(entry, qtProjectedPlayTime(now, health.RemainingSec))
	a.store.mu.Unlock()
	if !found || track.Path == "" {
		return errors.New("proxima faixa Qt nao selecionada ou indisponivel")
	}
	decoded, err := prepareDetachedPCM(entry, track)
	if err != nil {
		return err
	}
	if track.Kind == "voice" || track.Kind == "news" {
		// Match normal WASAPI playout: a TTS bed is prepared outside the
		// real-time audio callback and travels with the queued PCM.
		// If the bed is unavailable the voice itself still goes on air.
		decoded.voiceBed, decoded.voiceBedGain = a.officialVoiceBackground(track)
	}

	mgr.opMu.Lock()
	defer mgr.opMu.Unlock()
	mgr.mu.Lock()
	current = mgr.current
	mgr.mu.Unlock()
	if current == nil || current.session != session {
		return errors.New("sessao WASAPI mudou durante a antecipacao")
	}
	if err := a.queueQtPCM(health, now, session, entry, track, decoded, current.mixer); err != nil {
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
