package main

import (
	"errors"
	"reflect"
	"time"
)

// All persistent changes for a laboratory transition go through one atomic
// Store.update. The mixer may only invoke this after accepting the PCM; if
// this returns an error, its caller must attempt to cancel that reservation.
func (a *App) commitDetachedNext(health automationHealthResult, entry Entry, track Track) error {
	return a.store.update(func(st *State) error {
		if !shouldRunDetachedClock(a.store.leaseAt, time.Now(), true) ||
			!shouldExperimentallyEnqueue(health, st) ||
			!reflect.DeepEqual(trackForState(st, entry.TrackID), track) ||
			len(st.Queue) == 0 || !reflect.DeepEqual(st.Queue[0], entry) {
			return errors.New("fila, faixa ou controle alterado; desfazer antecipacao")
		}
		st.Queue = st.Queue[1:]
		rememberSelection(st, track)
		a.store.queuePassageJingle(st, entry, track, time.Now())
		return nil
	})
}

func trackForState(st *State, id string) Track {
	for _, track := range st.Tracks {
		if track.ID == id {
			return track
		}
	}
	return Track{}
}
