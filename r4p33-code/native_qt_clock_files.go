package main

import (
	"os"
	"time"
)

// Only the HHMM.mp3 bank can be addressed by an immutable filesystem path.
// Windows speech and cloud HC still need their own preparation/handoff step.
// Caller holds Store.mu; never synthesize a clock inside a WASAPI transition.
func qtFileClockTrack(st *State, at time.Time) (Track, bool) {
	if st.Settings.ClockSource != "files" || st.Settings.ClockFolder == "" {
		return Track{}, false
	}
	config := clockConfig(st.Settings)
	if validClockConfig(config) != nil {
		return Track{}, false
	}
	report, files, err := clockBankFiles(config.Folder, at)
	if err != nil {
		return Track{}, false
	}
	path := files[report.CurrentFile]
	if path == "" {
		return Track{}, false
	}
	file, err := os.Lstat(path)
	if err != nil || !file.Mode().IsRegular() || file.Size() == 0 || file.Size() > 25<<20 {
		return Track{}, false
	}
	if _, err := readClockAudio(path, "audio/mpeg"); err != nil {
		return Track{}, false
	}
	return Track{ID: "qt-hc-files-" + at.Format("20060102-1504"), Code: "HC",
		Title: "Hora certa · " + at.Format("15:04"), Artist: "Banco de hora certa · " + report.CurrentFile,
		Kind: "voice", Path: path}, true
}
