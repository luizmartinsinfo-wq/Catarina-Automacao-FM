package main

import (
	"math"
)

// A detached reservation is not evidence of broadcast. Only the PCM mixer's
// current-entry token can start an audit record; the previous token closing
// is observed separately. All transitions remain laboratory-only.
type detachedPlaybackHistory struct {
	session     string
	registered  map[string]nativeProgramPlayback
	order       []string
	active      string
	lastElapsed float64
}

func (h *detachedPlaybackHistory) remember(session string, entry Entry, track Track) {
	if session == "" || entry.ID == "" || track.ID == "" {
		return
	}
	if session != h.session {
		*h = detachedPlaybackHistory{session: session, registered: make(map[string]nativeProgramPlayback)}
	}
	if _, exists := h.registered[entry.ID]; !exists {
		h.order = append(h.order, entry.ID)
	}
	h.registered[entry.ID] = nativeProgramPlayback{Entry: entry, Track: track}
	// Bound process-local records across long-running studio sessions.
	for len(h.order) > 32 {
		old := h.order[0]
		h.order = h.order[1:]
		if old == h.active {
			h.order = append(h.order, old)
		} else {
			delete(h.registered, old)
		}
	}
}

func (h *detachedPlaybackHistory) observe(session string, progress nativeProgramProgress) []Event {
	if session == "" || session != h.session {
		var interrupted []Event
		if h.active != "" {
			event := detachedPlaybackEvent(h.registered[h.active], "interrompido")
			event.PlayedSeconds = math.Max(0, h.lastElapsed)
			interrupted = append(interrupted, event)
		}
		*h = detachedPlaybackHistory{}
		return interrupted
	}
	if h.active == progress.CurrentEntry {
		if finite(progress.ElapsedSec) && progress.ElapsedSec >= 0 {
			h.lastElapsed = progress.ElapsedSec
		}
		return nil
	}
	events := make([]Event, 0, 2)
	if h.active != "" {
		old := h.registered[h.active]
		action := "transicao"
		if progress.CurrentEntry == "" {
			action = "interrompido" // Physical completion is not provable here.
		}
		end := detachedPlaybackEvent(old, action)
		end.PlayedSeconds = math.Max(0, h.lastElapsed)
		events = append(events, end)
		delete(h.registered, h.active)
		h.active = ""
		h.lastElapsed = 0
	}
	if item, ok := h.registered[progress.CurrentEntry]; ok && progress.CurrentEntry != "" {
		h.active = progress.CurrentEntry
		if finite(progress.ElapsedSec) && progress.ElapsedSec >= 0 {
			h.lastElapsed = progress.ElapsedSec
		}
		events = append(events, detachedPlaybackEvent(item, "inicio"))
	}
	return events
}

func detachedPlaybackEvent(item nativeProgramPlayback, action string) Event {
	return Event{Action: action, Channel: "programa", EntryID: item.Entry.ID,
		TrackID: item.Track.ID, Code: item.Track.Code, Title: item.Track.Title,
		Artist: item.Track.Artist, Kind: item.Track.Kind, Duration: item.Track.Duration,
		Source: "motor-go-desanexado", BlockID: item.Entry.BlockID,
		BlockName: item.Entry.BlockName, BlockKind: item.Entry.BlockKind}
}

// The operator may return between the mixer's snapshot and disk logging.
// Re-check event identity under the Store lock so we never create a second
// active playback or a second completion for the same queue entry.
func (a *App) applyDetachedPlaybackAudit(events []Event) error {
	a.store.mu.Lock()
	defer a.store.mu.Unlock()
	for _, ev := range events {
		_, active := a.store.state.ActivePlaybacks[ev.EntryID]
		played := false
		for _, record := range a.store.state.Played {
			if record.EntryID == ev.EntryID {
				played = true
				break
			}
		}
		if played || (ev.Action == "inicio" && active) || (ev.Action != "inicio" && !active) {
			continue
		}
		if err := a.store.eventLocked(ev); err != nil {
			return err
		}
	}
	return nil
}
