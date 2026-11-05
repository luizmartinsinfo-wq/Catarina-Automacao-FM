package main

import (
	"errors"
	"reflect"
	"time"
)

// Shared with the Windows transport and headless tests: the exact same
// pre-decoded PCM is passed to the mixer, and the queue is committed only
// after enqueueAuto accepts it. On commit failure, try to undo the enqueue.
func prepareDetachedPCM(entry Entry, track Track) (*mediaTrack, error) {
	decoded, err := officialPCMCache.load(track.Path)
	if err != nil {
		return nil, err
	}
	decoded, err = nativeProgramClip(track, decoded)
	if err != nil {
		return nil, err
	}
	decoded.token = entry.ID
	return decoded, nil
}

func (a *App) queueDetachedPCM(health automationHealthResult, now time.Time, entry Entry, track Track, decoded *mediaTrack, mixer *mediaMixer) error {
	if decoded == nil || mixer == nil || decoded.token != entry.ID {
		return errors.New("audio ou token de transicao invalido")
	}
	progress := mixer.programProgress()
	if progress.CurrentEntry != health.CurrentEntry || progress.NextEntry != "" || progress.Looping ||
		progress.Paused || progress.RemainingSec < 10 || progress.RemainingSec > 30 {
		return errors.New("transicao WASAPI mudou durante a preparacao")
	}
	a.store.mu.Lock()
	allowed := shouldRunDetachedClock(a.store.leaseAt, now, true) &&
		shouldExperimentallyEnqueue(health, &a.store.state) &&
		len(a.store.state.Queue) > 0 && a.store.state.Queue[0].ID == entry.ID
	latest, exists := a.store.trackLocked(entry.TrackID)
	allowed = allowed && exists && reflect.DeepEqual(latest, track)
	a.store.mu.Unlock()
	if !allowed {
		return errors.New("interface, fila ou arquivo mudou")
	}
	if err := mixer.enqueueAuto(decoded, 0); err != nil {
		return err
	}
	if err := a.commitDetachedNext(health, entry, track); err != nil {
		if undoErr := mixer.cancelAuto(entry.ID); undoErr != nil {
			return errors.Join(err, undoErr)
		}
		return err
	}
	return nil
}
