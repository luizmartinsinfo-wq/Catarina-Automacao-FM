package main

import (
	"path/filepath"
	"strings"
	"time"
)

const passageJingleSource = "Vinheta automática · passagem musical"

// CARIMBOS are voice overlays applied on top of a song, not the station
// jingles that belong BETWEEN two songs. Keep these two libraries separate.
func isPassageJingle(t Track) bool {
	if t.Kind != "jingle" || strings.HasPrefix(t.ID, "automatic-car") {
		return false
	}
	return !strings.EqualFold(filepath.Base(filepath.Dir(t.Path)), "CARIMBOS")
}

// A folder command from the GRADE can represent a music even before the
// concrete file is selected. Respect its registered kind and saved pick.
func isQueuedMusic(st *State, entry Entry) bool {
	if entry.TrackID == "@MUSICA" {
		return true
	}
	if strings.HasPrefix(entry.TrackID, folderPrefix) {
		index := folderIndex(st, entry.TrackID)
		return index >= 0 && st.AudioFolders[index].Kind == "music"
	}
	id := entry.TrackID
	if entry.SelectedTrackID != "" {
		id = entry.SelectedTrackID
	}
	for _, t := range st.Tracks {
		if t.ID == id {
			return t.Kind == "music"
		}
	}
	return false
}

// Called only after a music has been successfully taken for playback. A
// selected, named jingle is queued before the next song in that same musical
// block. The original TXT and its positions are not changed. Pre-existing
// jingles, locutions, PAUSA and commercial boundaries are all left untouched.
// If no passage jingle is available, music proceeds uninterrupted on air.
func (s *Store) queuePassageJingle(st *State, played Entry, current Track, now time.Time) bool {
	if !st.Settings.MusicJingles || played.BlockID == "" || played.BlockKind != "musical" || current.Kind != "music" || len(st.Queue) == 0 {
		return false
	}
	next := st.Queue[0]
	if next.BlockID != played.BlockID || next.BlockKind != "musical" || !isQueuedMusic(st, next) {
		return false
	}
	chosen, err := s.selectAutomaticFiltered(st, "jingle", now, isPassageJingle)
	if err != nil { // A missing jingle must not prevent the next music from playing.
		return false
	}
	between := Entry{
		ID: uid(), TrackID: chosen.ID, Source: passageJingleSource,
		BlockID: played.BlockID, BlockName: played.BlockName,
		BlockKind: "musical", ProgramName: played.ProgramName, ScheduledAt: played.ScheduledAt,
	}
	st.Queue = append([]Entry{between}, st.Queue...)
	return true
}
