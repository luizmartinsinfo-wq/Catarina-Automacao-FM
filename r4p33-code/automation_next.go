package main

import "strings"

// nextAudioCandidate is a read-only decision. It must never consume the queue:
// /api/take still owns atomic resolution of folders, TTS, PAUSA and scheduling.
type nextAudioCandidate struct {
	EntryID string `json:"entryId,omitempty"`
	TrackID string `json:"trackId,omitempty"`
	Status  string `json:"status"`
}

func classifyNextAudioCandidate(entry Entry, track Track, exists bool, pauseHold bool) nextAudioCandidate {
	result := nextAudioCandidate{EntryID: entry.ID, TrackID: entry.TrackID, Status: "sem_entrada"}
	if pauseHold {
		result.Status = "grade_em_pausa"
		return result
	}
	if entry.ID == "" {
		return result
	}
	if entry.TrackID == "@PAUSA" {
		result.Status = "comando_pausa"
		return result
	}
	if strings.HasPrefix(entry.TrackID, "@") {
		result.Status = "requer_resolucao_do_motor"
		return result
	}
	if entry.SelectedTrackID != "" && entry.SelectedTrackID != entry.TrackID {
		result.Status = "requer_resolucao_do_motor"
		return result
	}
	if !exists || track.Path == "" || track.ID != entry.TrackID {
		result.Status = "arquivo_nao_resolvido"
		return result
	}
	if track.Kind == "reading" {
		result.Status = "leitura_manual"
		return result
	}
	result.Status = "arquivo_direto"
	return result
}

func (a *App) nextAudioCandidate() nextAudioCandidate {
	a.store.mu.Lock()
	defer a.store.mu.Unlock()
	st := &a.store.state
	if len(st.Queue) == 0 {
		return classifyNextAudioCandidate(Entry{}, Track{}, false, st.PauseHold)
	}
	entry := st.Queue[0]
	track, exists := a.store.trackLocked(entry.TrackID)
	return classifyNextAudioCandidate(entry, track, exists, st.PauseHold)
}
