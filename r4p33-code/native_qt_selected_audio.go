package main

import (
	"os"
	"strings"
	"time"
)

// Caller holds Store.mu. A folder code is eligible only when the same audio
// was already preselected by the normal TXT/folder rotation, and is still a
// real file inside the registered folder. Never sort another file here.
func (a *App) qtResolvedTrackLocked(entry Entry) (Track, bool) {
	return a.qtResolvedTrackAtLocked(entry, time.Now())
}

// TTS must have been produced by the existing speech pipeline. Never contact
// a voice provider, draw a new file or consume a command from this path.
func qtPreparedVoice(st *State, entry Entry, at time.Time) (Track, bool) {
	if entry.Speech == nil || entry.SelectedTrackID != "" ||
		(!strings.HasPrefix(entry.TrackID, speechPrefix) && !strings.HasPrefix(entry.TrackID, smartPrefix)) ||
		speechModeForState(st, entry.TrackID) == "text" {
		return Track{}, false
	}
	until, err := time.Parse(time.RFC3339Nano, entry.Speech.ValidUntil)
	if err != nil || !at.Before(until) || !time.Now().Before(until) {
		return Track{}, false
	}
	var track Track
	var ok bool
	if strings.HasPrefix(entry.TrackID, smartPrefix) {
		track, ok = smartPreparedTrack(st, entry, at)
	} else {
		track, ok = preparedSpeechTrack(st, entry, at, time.Now())
	}
	if !ok || entry.Speech.TrackID != track.ID || (track.Kind != "voice" && track.Kind != "news") ||
		(track.BedID != "" && track.BedID != "none") {
		return Track{}, false
	}
	file, err := os.Lstat(track.Path)
	return track, err == nil && file.Mode().IsRegular()
}

func qtProjectedPlayTime(now time.Time, remaining float64) time.Time {
	if remaining <= 0 || remaining > 120 {
		return now
	}
	return now.Add(time.Duration(remaining * float64(time.Second)))
}

func (a *App) qtResolvedTrackAtLocked(entry Entry, at time.Time) (Track, bool) {
	trackID := entry.TrackID
	var folder *AudioFolder
	if strings.HasPrefix(entry.TrackID, folderPrefix) {
		index := folderIndex(&a.store.state, entry.TrackID)
		if index < 0 || entry.SelectedTrackID == "" {
			return Track{}, false
		}
		folder = &a.store.state.AudioFolders[index]
		trackID = entry.SelectedTrackID
	} else if strings.HasPrefix(entry.TrackID, speechPrefix) || strings.HasPrefix(entry.TrackID, smartPrefix) {
		return qtPreparedVoice(&a.store.state, entry, at)
	} else if entry.TrackID == "@HC" && entry.SelectedTrackID == "" {
		return qtFileClockTrack(&a.store.state, at)
	} else if strings.HasPrefix(entry.TrackID, "@") ||
		(entry.SelectedTrackID != "" && entry.SelectedTrackID != entry.TrackID) {
		return Track{}, false
	}
	track, found := a.store.trackLocked(trackID)
	if !found || track.ID == "" || track.Path == "" || !validKind(track.Kind) {
		return Track{}, false
	}
	if folder != nil && (track.Kind != folder.Kind || !folderContains(*folder, track.Path)) {
		return Track{}, false
	}
	file, err := os.Lstat(track.Path)
	if err != nil || !file.Mode().IsRegular() {
		return Track{}, false
	}
	return track, true
}
