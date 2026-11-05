package main

import (
	"errors"
	"net/http"
)

func (a *App) transitionBatch(w http.ResponseWriter, r *http.Request) {
	if !a.requireLease(w, r) {
		return
	}
	var q struct {
		Seconds  float64  `json:"seconds"`
		TrackIDs []string `json:"trackIds"`
		All      bool     `json:"all"`
		Replace  bool     `json:"replace"`
	}
	if !decode(w, r, &q) {
		return
	}
	if !finite(q.Seconds) || q.Seconds < 0 || q.Seconds > 15 || (!q.All && len(q.TrackIDs) == 0) {
		fail(w, errors.New("informe 0 a 15 segundos e selecione músicas"), 400)
		return
	}
	ids := map[string]bool{}
	for _, id := range q.TrackIDs {
		ids[id] = true
	}
	count := 0
	err := a.store.update(func(st *State) error {
		for i := range st.Tracks {
			t := &st.Tracks[i]
			if t.Kind != "music" || (!q.All && !ids[t.ID]) {
				continue
			}
			if t.Edit != nil && t.Edit.TransitionSeconds != nil && !q.Replace {
				continue
			}
			if t.Edit == nil {
				t.Edit = &AudioEdit{Gain: 1}
			}
			value := q.Seconds
			t.Edit.TransitionSeconds = &value
			count++
		}
		return nil
	})
	if err != nil {
		fail(w, err, 400)
		return
	}
	send(w, map[string]any{"ok": true, "updated": count})
}
