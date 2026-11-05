package main

// A browser window can be reloaded without stopping the official WASAPI
// renderer. Keep a small, process-local record of the tracks already taken
// from the queue so the new interface can identify the PCM still playing.
// The owner of this registry is nativeOfficialSystem.opMu on Windows.
type nativeProgramPlayback struct {
	Entry Entry `json:"entry"`
	Track Track `json:"track"`
}

type nativeProgramRecovery struct {
	session string
	items   map[string]nativeProgramPlayback
	order   []string
}

func (r *nativeProgramRecovery) reset(session string) {
	r.session = session
	r.items = make(map[string]nativeProgramPlayback)
	r.order = nil
}

func (r *nativeProgramRecovery) remember(session string, taken nativeTakenTrack) {
	if session == "" || taken.entry.ID == "" || taken.track.ID == "" {
		return
	}
	if r.session != session {
		r.reset(session)
	}
	if _, exists := r.items[taken.entry.ID]; !exists {
		r.order = append(r.order, taken.entry.ID)
	}
	r.items[taken.entry.ID] = nativeProgramPlayback{Entry: taken.entry, Track: taken.track}
	// Retain only a few recently played/prepared entries; the current and
	// reserved item remain recent even when a DJ skips several tracks.
	for len(r.order) > 16 {
		delete(r.items, r.order[0])
		r.order = r.order[1:]
	}
}

func (r *nativeProgramRecovery) lookup(session, entryID string) *nativeProgramPlayback {
	if entryID == "" || session == "" || session != r.session {
		return nil
	}
	p, ok := r.items[entryID]
	if !ok {
		return nil
	}
	return &p
}
