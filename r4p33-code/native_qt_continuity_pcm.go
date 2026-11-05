package main

import (
	"errors"
	"reflect"
	"time"
)

// This function is testable with a synthetic PCM mixer on Linux: the Windows
// device callback consumes the exact same queued PCM. No browser transport
// or remote audio device is necessary for this unit test.
func (a *App) queueQtPCM(health automationHealthResult, now time.Time, session string, entry Entry, track Track, decoded *mediaTrack, mixer *mediaMixer) error {
	if decoded == nil || mixer == nil || decoded.token != entry.ID {
		return errors.New("PCM ou identidade da faixa Qt invalida")
	}
	progress := mixer.programProgress()
	if progress.CurrentEntry != health.CurrentEntry || progress.NextEntry != "" || progress.Paused || progress.Looping ||
		progress.RemainingSec < 0.75 || progress.RemainingSec > 45 {
		return errors.New("ponto de transicao Qt nao esta mais seguro")
	}
	a.store.mu.Lock()
	allowed := a.qtContinuityAllowedLocked(session) && shouldQtEnqueueAt(health, &a.store.state, now) &&
		len(a.store.state.Queue) > 0 && reflect.DeepEqual(a.store.state.Queue[0], entry)
	latest, exists := a.qtResolvedTrackAtLocked(entry, qtProjectedPlayTime(now, health.RemainingSec))
	allowed = allowed && exists && reflect.DeepEqual(latest, track)
	a.store.mu.Unlock()
	if !allowed {
		return errors.New("controle, grade ou arquivo mudaram antes da transicao Qt")
	}
	if err := mixer.enqueueAuto(decoded, 0); err != nil {
		return err
	}
	if err := a.commitQtNext(health, session, entry, track); err != nil {
		if undo := mixer.cancelAuto(entry.ID); undo != nil {
			return errors.Join(err, undo)
		}
		return err
	}
	return nil
}

func (a *App) commitQtNext(health automationHealthResult, session string, entry Entry, track Track) error {
	return a.store.update(func(st *State) error {
		latest, exists := a.qtResolvedTrackAtLocked(entry, qtProjectedPlayTime(time.Now(), health.RemainingSec))
		if !a.qtContinuityAllowedLocked(session) || !shouldQtEnqueueAt(health, st, time.Now()) ||
			!exists || !reflect.DeepEqual(latest, track) ||
			len(st.Queue) == 0 || !reflect.DeepEqual(st.Queue[0], entry) {
			return errors.New("mudanca de grade ou controle; desfazer reserva Qt")
		}
		st.Queue = st.Queue[1:]
		if entry.SelectedTrackID != "" && entry.TrackID != entry.SelectedTrackID {
			rememberPreselectedFolderTrack(st, entry.TrackID, track)
		}
		rememberSelection(st, track)
		a.store.queuePassageJingle(st, entry, track, time.Now())
		return nil
	})
}

func shouldWarmQtNext(health automationHealthResult) bool {
	eligible := health.NextCandidate.Status == "arquivo_direto" ||
		health.NextCandidate.Status == "requer_resolucao_do_motor"
	return health.AudioPlaying && !health.AudioPaused && !health.Looping &&
		health.PreparedEntry == "" && health.UpcomingClock == nil &&
		eligible &&
		health.NextCandidate.EntryID != "" &&
		health.RemainingSec >= 12 && health.RemainingSec <= 100
}

func (a *App) warmQtNext(health automationHealthResult, session string) error {
	if !shouldWarmQtNext(health) {
		return nil
	}
	a.store.mu.Lock()
	st := &a.store.state
	if !a.qtContinuityAllowedLocked(session) || st.PauseHold ||
		len(st.Queue) == 0 || st.Queue[0].ID != health.NextCandidate.EntryID ||
		health.schedulerFingerprint != schedulerFingerprint(st) {
		a.store.mu.Unlock()
		return errors.New("alteracao na grade antes da pre-carga Qt")
	}
	entry := st.Queue[0]
	track, exists := a.qtResolvedTrackAtLocked(entry, qtProjectedPlayTime(time.Now(), health.RemainingSec))
	if !exists {
		a.store.mu.Unlock()
		return errors.New("proxima entrada Qt nao possui audio validado")
	}
	path := track.Path
	a.store.mu.Unlock()
	_, err := officialPCMCache.load(path)
	return err
}
