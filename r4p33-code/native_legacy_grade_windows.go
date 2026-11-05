//go:build windows

package main

import (
	"encoding/json"
	"errors"
	"net/http"
	"os"
	"path/filepath"
	"sort"
	"strings"
)

// The source database is read-only: none of the official queue's entries are
// advanced, modified, stamped, or otherwise consumed by this rehearsal.
type legacyGradeItem struct {
	Index       int    `json:"index"`
	Title       string `json:"title"`
	Kind        string `json:"kind"`
	Command     string `json:"command"`
	BlockID     string `json:"blockId"`
	BlockKind   string `json:"blockKind"`
	BlockName   string `json:"blockName"`
	ScheduledAt string `json:"scheduledAt"`
	Playable    bool   `json:"playable"`
	Fallback    bool   `json:"fallback"`
	path        string
}

func (a *App) legacyGradeSnapshot() (string, []legacyGradeItem) {
	base, err := os.UserConfigDir()
	if err != nil {
		return "", nil
	}
	profiles := []string{"CatarinaAutomacao", "CatarinaAutomacaoTeste073", "CatarinaAutomacaoTeste072", "CatarinaAutomacaoTeste071"}
	for _, profile := range profiles {
		data, err := os.ReadFile(filepath.Join(base, profile, "cadastro.json"))
		if err != nil {
			continue
		}
		var snapshot struct {
			Tracks       []Track       `json:"tracks"`
			Queue        []Entry       `json:"queue"`
			AudioFolders []AudioFolder `json:"audioFolders"`
		}
		if json.Unmarshal(data, &snapshot) != nil || len(snapshot.Queue) == 0 {
			continue
		}
		byID := make(map[string]Track, len(snapshot.Tracks))
		for _, track := range snapshot.Tracks {
			byID[track.ID] = track
		}
		fileCache := map[string][]string{}
		scan := func(folder AudioFolder) []string {
			if files, seen := fileCache[folder.ID]; seen {
				return files
			}
			paths, _ := folderFiles(folder)
			files := []string{}
			for _, path := range paths {
				if strings.EqualFold(filepath.Ext(path), ".mp3") {
					files = append(files, path)
				}
			}
			sort.Slice(files, func(i, j int) bool { return strings.ToLower(files[i]) < strings.ToLower(files[j]) })
			fileCache[folder.ID] = files
			return files
		}
		result := make([]legacyGradeItem, 0, len(snapshot.Queue))
		for i, entry := range snapshot.Queue {
			track, ok := byID[entry.SelectedTrackID]
			if !ok {
				track, ok = byID[entry.TrackID]
			}
			path := filepath.Clean(track.Path)
			// Virtual folder entries often keep an @PASTA trackId while their chosen
			// real MP3 is stored in selectedTrackId. Check the resolved file, not the
			// placeholder command ID, before declaring the item unavailable.
			kind := strings.ToLower(track.Kind)
			name := track.Title
			if name == "" {
				name = entry.TrackID
			}
			info, statErr := os.Stat(path)
			playable := ok && filepath.IsAbs(path) && strings.EqualFold(filepath.Ext(path), ".mp3") && track.Edit == nil && kind != "reading" && kind != "pause" && kind != "missing" && statErr == nil && info.Mode().IsRegular()
			fallback := false
			if !playable && (strings.HasPrefix(entry.TrackID, folderPrefix) || entry.TrackID == "@MUSICA") {
				candidates := []string{}
				sampleKind := "music"
				for _, folder := range snapshot.AudioFolders {
					if strings.HasPrefix(entry.TrackID, folderPrefix) && folder.ID != strings.TrimPrefix(entry.TrackID, folderPrefix) {
						continue
					}
					if entry.TrackID == "@MUSICA" && folder.Kind != "music" {
						continue
					}
					candidates = append(candidates, scan(folder)...)
					sampleKind = folder.Kind
				}
				if len(candidates) > 0 {
					path = candidates[i%len(candidates)]
					name = strings.TrimSuffix(filepath.Base(path), filepath.Ext(path))
					kind = sampleKind
					playable = true
					fallback = true
				}
			}
			result = append(result, legacyGradeItem{Index: i, Title: name, Kind: kind, Command: entry.TrackID, BlockID: entry.BlockID, BlockKind: entry.BlockKind, BlockName: entry.BlockName, ScheduledAt: entry.ScheduledAt, Playable: playable, Fallback: fallback, path: path})
			if len(result) >= 200 {
				break
			}
		}
		return profile, result
	}
	return "", nil
}

func (a *App) legacyGradeFile(index int, expectedTitle string) (string, error) {
	_, entries := a.legacyGradeSnapshot()
	if index < 0 || index >= len(entries) || entries[index].Title != expectedTitle || !entries[index].Playable {
		return "", errors.New("item da grade indisponível ou alterado: releia a programação")
	}
	return entries[index].path, nil
}

func (a *App) nativeLegacyGradeHandler(w http.ResponseWriter, r *http.Request) {
	source, items := a.legacyGradeSnapshot()
	if items == nil {
		items = []legacyGradeItem{}
	}
	send(w, map[string]any{"source": source, "items": items})
}

// For the transition rehearsal, only a short excerpt is retained per decoded
// song. This reduces memory pressure when several blocks are queued in advance.
func shortNativeRehearsalTrack(track *mediaTrack, music bool) *mediaTrack {
	if track == nil {
		return nil
	}
	// Musical excerpts accelerate testing; short spots and jingles must play
	// to completion whenever possible, otherwise their ending is cut abruptly.
	seconds := 45
	if music {
		seconds = 20
	}
	maxSamples := seconds * track.sampleRate * 2
	if track.frames()*2 <= maxSamples {
		return track
	}
	if len(track.pcm16) > 0 {
		return &mediaTrack{name: track.name, sampleRate: track.sampleRate, pcm16: track.pcm16[:maxSamples:maxSamples]}
	}
	return &mediaTrack{name: track.name, sampleRate: track.sampleRate, samples: track.samples[:maxSamples:maxSamples]}
}
