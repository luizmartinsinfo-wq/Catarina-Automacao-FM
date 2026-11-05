package main

import (
	"encoding/json"
	"errors"
	"net/http"
	"sort"
	"strings"
	"time"
)

const playedLimit = 50

// Clears only the studio's recent-played ribbon. Audit events and today's TXT
// run markers stay intact, so clearing cannot accidentally replay commercials.
func (a *App) clearPlayed(w http.ResponseWriter, r *http.Request) {
	if !a.requireLease(w, r) {
		return
	}
	err := a.store.update(func(st *State) error {
		st.Played = []PlaybackRecord{}
		return nil
	})
	if err != nil {
		fail(w, err, 500)
		return
	}
	send(w, map[string]bool{"ok": true})
}

var errPauseHold = errors.New("PAUSA da grade ativa: pressione PLAY para continuar")

type PlaybackRecord struct {
	BlockKind     string  `json:"blockKind,omitempty"`
	EntryID       string  `json:"entryId"`
	TrackID       string  `json:"trackId"`
	Code          string  `json:"code"`
	Title         string  `json:"title"`
	Artist        string  `json:"artist"`
	Kind          string  `json:"kind"`
	Source        string  `json:"source"`
	BlockID       string  `json:"blockId,omitempty"`
	BlockName     string  `json:"blockName,omitempty"`
	StartedAt     string  `json:"startedAt"`
	FinishedAt    string  `json:"finishedAt,omitempty"`
	Duration      float64 `json:"duration"`
	PlayedSeconds float64 `json:"playedSeconds"`
	Status        string  `json:"status"`
}

func (s *Store) appendPlayed(rec PlaybackRecord) {
	for _, old := range s.state.Played {
		if old.EntryID == rec.EntryID {
			return
		}
	}
	s.state.Played = append(s.state.Played, rec)
	sort.SliceStable(s.state.Played, func(i, j int) bool {
		a, _ := time.Parse(time.RFC3339Nano, s.state.Played[i].StartedAt)
		b, _ := time.Parse(time.RFC3339Nano, s.state.Played[j].StartedAt)
		return a.Before(b)
	})
	if len(s.state.Played) > playedLimit {
		s.state.Played = s.state.Played[len(s.state.Played)-playedLimit:]
	}
}
func (s *Store) applyPlaybackEvent(ev Event, lookup map[string]Track) bool {
	if ev.Channel != "programa" || ev.TrackID == "" || ev.TrackID == "@PAUSA" {
		return false
	}
	id := ev.EntryID
	if ev.Action == "inicio" {
		if id == "" {
			id = "legacy-" + ev.TrackID + "-" + ev.Time + "-" + uid()
		}
		if _, exists := s.state.ActivePlaybacks[id]; exists {
			return false
		}
		for _, r := range s.state.Played {
			if r.EntryID == id {
				return false
			}
		}
		t := lookup[ev.TrackID]
		if t.ID == "" && isCommand(ev.TrackID) {
			t = virtualTrack(ev.TrackID)
		}
		if ev.Title != "" {
			t.Title = ev.Title
		}
		if ev.Artist != "" {
			t.Artist = ev.Artist
		}
		if ev.Code != "" {
			t.Code = ev.Code
		}
		if ev.Kind != "" {
			t.Kind = ev.Kind
		}
		if ev.Duration > 0 && finite(ev.Duration) {
			t.Duration = ev.Duration
		}
		source := ev.Source
		if source == "" {
			source = ev.Detail
		}
		s.state.ActivePlaybacks[id] = PlaybackRecord{EntryID: id, TrackID: ev.TrackID, Code: t.Code, Title: t.Title, Artist: t.Artist, Kind: t.Kind, Source: source, BlockID: ev.BlockID, BlockName: ev.BlockName, BlockKind: ev.BlockKind, StartedAt: ev.Time, Duration: t.Duration, Status: "tocando"}
		return true
	}
	switch ev.Action {
	case "fim", "transicao", "interrompido", "erro":
	default:
		return false
	}
	if id == "" {
		for key, r := range s.state.ActivePlaybacks {
			if r.TrackID == ev.TrackID && (id == "" || r.StartedAt < s.state.ActivePlaybacks[id].StartedAt) {
				id = key
			}
		}
	}
	rec, ok := s.state.ActivePlaybacks[id]
	if !ok {
		return false
	}
	delete(s.state.ActivePlaybacks, id)
	rec.FinishedAt = ev.Time
	rec.Status = ev.Action
	rec.PlayedSeconds = ev.PlayedSeconds
	if ev.Duration > 0 && finite(ev.Duration) {
		rec.Duration = ev.Duration
	}
	s.appendPlayed(rec)
	return true
}
func (s *Store) recordPlaybackLocked(ev Event) error {
	if ev.Channel != "programa" || ev.TrackID == "@PAUSA" {
		return nil
	}
	switch ev.Action {
	case "inicio", "fim", "transicao", "interrompido", "erro":
	default:
		return nil
	}

	before, _ := json.Marshal(s.state)
	lookup := map[string]Track{}
	if t, ok := s.trackLocked(ev.TrackID); ok {
		lookup[t.ID] = t
	}
	if !s.applyPlaybackEvent(ev, lookup) {
		return nil
	}
	if s.state.SmartAuto.Enabled && (ev.Action == "fim" || ev.Action == "transicao") && !s.state.SmartAuto.Pending && ev.EntryID != s.state.SmartAuto.LastEntryID {
		for _, played := range s.state.Played {
			if played.EntryID == ev.EntryID && played.Kind == "music" {
				s.state.SmartAuto.LastEntryID = ev.EntryID
				s.state.SmartAuto.SinceLast++
				if s.state.SmartAuto.SinceLast >= s.state.SmartAuto.Interval {
					s.state.SmartAuto.Pending = true
				}
				break
			}
		}
	}
	if e := s.saveLocked(); e != nil {
		_ = json.Unmarshal(before, &s.state)
		return e
	}
	return nil
}
func (s *Store) recoverPlayback(events []Event) bool {
	changed := false
	if len(s.state.Played) == 0 && len(s.state.ActivePlaybacks) == 0 && len(events) > 0 {
		lookup := map[string]Track{}
		for _, t := range s.state.Tracks {
			lookup[t.ID] = t
		}
		for _, ev := range events {
			if s.applyPlaybackEvent(ev, lookup) {
				changed = true
			}
		}
	}
	if len(s.state.ActivePlaybacks) > 0 {
		list := []PlaybackRecord{}
		for _, r := range s.state.ActivePlaybacks {
			r.Status = "sem-fim"
			r.FinishedAt = ""
			list = append(list, r)
		}
		sort.SliceStable(list, func(i, j int) bool { return list[i].StartedAt < list[j].StartedAt })
		for _, r := range list {
			s.appendPlayed(r)
		}
		s.state.ActivePlaybacks = map[string]PlaybackRecord{}
		changed = true
	}
	return changed
}
func (a *App) resumeProgramming(w http.ResponseWriter, r *http.Request) {
	if !a.requireLease(w, r) {
		return
	}
	done(w, a.store.update(func(st *State) error { st.PauseHold = false; st.HoldEntry = nil; return nil }))
}

// Quick-cart handoff differs intentionally from the operator's normal PLAY:
// the finished cart IS the opening jingle, so do not hold on a PAUSA or play
// another queued opening jingle. Manual PLAY retains its existing semantics.
func (a *App) resumeFromCart(w http.ResponseWriter, r *http.Request) {
	if !a.requireLease(w, r) {
		return
	}
	skipped := 0
	err := a.store.update(func(st *State) error {
		if st.PauseHold && st.HoldEntry != nil && strings.HasPrefix(st.HoldEntry.TrackID, readingPrefix) {
			return errors.New("conclua a leitura ao vivo antes de retornar pela vinheta")
		}
		st.PauseHold = false
		st.HoldEntry = nil
		for len(st.Queue) > 0 && skipped < 30 {
			entry := st.Queue[0]
			if entry.TrackID != "@PAUSA" && !cartOpeningJingle(st, entry) {
				break
			}
			st.Queue = st.Queue[1:]
			skipped++
		}
		return nil
	})
	if err != nil {
		fail(w, err, 409)
		return
	}
	send(w, map[string]any{"resumed": true, "skipped": skipped})
}

func cartOpeningJingle(st *State, e Entry) bool {
	if e.TrackID == "@VINHETA" || e.TrackID == "@REFRAO" {
		return true
	}
	for _, id := range []string{e.SelectedTrackID, e.TrackID} {
		for _, t := range st.Tracks {
			if t.ID == id && t.Kind == "jingle" {
				return true
			}
		}
		if strings.HasPrefix(id, folderPrefix) {
			for _, f := range st.AudioFolders {
				if folderPrefix+f.ID == id && f.Kind == "jingle" {
					return true
				}
			}
		}
	}
	return false
}
func (a *App) durations(w http.ResponseWriter, r *http.Request) {
	var q struct {
		Items []struct {
			ID       string  `json:"id"`
			Duration float64 `json:"duration"`
		} `json:"items"`
	}
	if !decode(w, r, &q) {
		return
	}
	if len(q.Items) > 100 {
		fail(w, errors.New("máximo de 100 durações por lote"), 400)
		return
	}
	var settings Settings
	changed := false
	err := a.store.update(func(st *State) error {
		for _, item := range q.Items {
			if !finite(item.Duration) || item.Duration <= 0 || item.Duration > 7*24*3600 {
				return errors.New("duração inválida")
			}
			for i := range st.Tracks {
				if st.Tracks[i].ID == item.ID {
					if st.Tracks[i].Duration != item.Duration {
						changed = true
					}
					st.Tracks[i].Duration = item.Duration
					break
				}
			}
		}
		settings = st.Settings
		return nil
	})
	if err == nil && changed && (settings.GradeBlockMinutes > 0 || settings.MapBlockMinutes > 0) {
		// The browser learned real file lengths. Recalculate only complete,
		// unplayed TXT blocks; never interrupt the on-air recording.
		a.store.planWriteMu.Lock()
		_, err = a.store.reconcileTXTQueue(time.Now(), settings, true)
		a.store.planWriteMu.Unlock()
	}
	done(w, err)
}
