package main

import (
	"crypto/sha256"
	"encoding/hex"
	"fmt"
	"os"
	"path/filepath"
	"regexp"
	"sort"
	"strings"
	"time"
)

// Portable folders sit beside Catarina-Automacao.exe. If installation is
// protected, the reading folder already points to a writable data fallback.
func studioMediaFolder(s *Store, name string) string {
	// Textos can be selected inside the media root; that must not move
	// the separate, pre-existing recorded-locution files.
	return filepath.Join(s.dir, name)
}

var locutionFilename = regexp.MustCompile(`^([0-9]{2})([0-9]{2})([0-9]{2})([0-9]{2})([AaBb]?)$`)

func scheduledLocutionName(name string, when time.Time) (string, bool) {
	stem := strings.TrimSuffix(name, filepath.Ext(name))
	match := locutionFilename.FindStringSubmatch(stem)
	if match == nil {
		return "", false
	}
	if stem[:8] != when.Format("02011504") {
		return "", false
	}
	return strings.ToUpper(match[5]), true
}

func supportedSound(name string) bool {
	switch strings.ToLower(filepath.Ext(name)) {
	case ".mp3", ".wav", ".ogg", ".m4a", ".flac":
		return true
	default:
		return false
	}
}

func autoloadMediaSpecs(s *Store) ([]Track, error) {
	result := []Track{}
	for _, category := range []struct{ folder, mediaSubfolder, oldMediaSubfolder, kind, prefix string }{
		{"CARIMBOS", "CARIMBOS", "Audios/Carimbos", "jingle", "CAR"},
		{"LOCUCOES", "LOCUCOES_GRAVADAS", "Audios/Locucoes/Gravadas", "voice", "LOC"},
		{"TRILHAS_LOCUCAO", "TRILHAS_LOCUCAO", "Audios/Trilhas/Locucao", "bed", "TRI"},
	} {
		folders := []string{studioMediaFolder(s, category.folder)}
		if root := s.state.Settings.MediaRoot; root != "" {
			folders = append(folders, catalogDir(root, category.mediaSubfolder), catalogDir(root, category.oldMediaSubfolder))
		}
		for _, folder := range folders {
			items, err := os.ReadDir(folder)
			if err != nil {
				if os.IsNotExist(err) {
					continue
				}
				return nil, err
			}
			for _, item := range items {
				if item.IsDir() || !supportedSound(item.Name()) {
					continue
				}
				stem := strings.TrimSuffix(item.Name(), filepath.Ext(item.Name()))
				if category.folder == "LOCUCOES" && locutionFilename.FindStringSubmatch(stem) == nil {
					continue
				}
				path := filepath.Join(folder, item.Name())
				sum := sha256.Sum256([]byte(strings.ToLower(path)))
				code := category.prefix + strings.ToUpper(hex.EncodeToString(sum[:6]))
				title := stem
				if category.folder == "LOCUCOES" {
					title = "Locução automática · " + stem[:2] + "/" + stem[2:4] + " · " + stem[4:6] + ":" + stem[6:8] + strings.ToUpper(stem[8:])
				}
				artist := category.folder
				if category.folder == "CARIMBOS" {
					if parts := strings.SplitN(stem, " - ", 2); len(parts) == 2 {
						artist = strings.TrimSpace(parts[0])
					}
				}
				result = append(result, Track{ID: "automatic-" + strings.ToLower(code), Code: code, Path: path, Title: title, Artist: artist, Kind: category.kind, AddedAt: time.Now().Format(time.RFC3339)})
			}
		}
	}
	sort.Slice(result, func(i, j int) bool { return result[i].Path < result[j].Path })
	return result, nil
}

// Synchronize assets from the Notepad/Explorer folders without importing an
// audio repeatedly, changing user volume edits, or mutating the source MP3.
func (s *Store) syncAutoMedia(now time.Time, force bool) (bool, error) {
	s.mu.Lock()
	if !force && !s.lastAutoMediaScan.IsZero() && now.Sub(s.lastAutoMediaScan) < 5*time.Second {
		s.mu.Unlock()
		return false, nil
	}
	s.lastAutoMediaScan = now
	s.mu.Unlock()
	specs, err := autoloadMediaSpecs(s)
	if err != nil {
		return false, err
	}
	s.mu.Lock()
	known := map[string]bool{}
	for _, t := range s.state.Tracks {
		known[t.ID] = true
	}
	needed := false
	for _, item := range specs {
		if !known[item.ID] {
			needed = true
			break
		}
	}
	s.mu.Unlock()
	if !needed {
		return false, nil
	}
	err = s.update(func(st *State) error {
		known := map[string]bool{}
		for _, t := range st.Tracks {
			known[t.ID] = true
		}
		for _, t := range specs {
			if !known[t.ID] {
				st.Tracks = append(st.Tracks, t)
				known[t.ID] = true
			}
		}
		return nil
	})
	return err == nil, err
}

func autoLocutionEntries(st *State, when time.Time, entries []Entry) []Entry {
	if len(entries) == 0 || entries[0].BlockKind != "musical" {
		return entries
	}
	hasMusic := false
	for _, en := range entries {
		if en.TrackID == "@MUSICA" {
			hasMusic = true
			break
		}
		if strings.HasPrefix(en.TrackID, "@PASTA:") {
			for _, folder := range st.AudioFolders {
				if folder.ID == strings.TrimPrefix(en.TrackID, "@PASTA:") && folder.Kind == "music" {
					hasMusic = true
					break
				}
			}
		}
		for _, t := range st.Tracks {
			if t.ID == en.TrackID && t.Kind == "music" {
				hasMusic = true
				break
			}
		}
	}
	if !hasMusic {
		return entries
	}
	byPosition := map[string]Track{}
	for _, t := range st.Tracks {
		if t.Kind != "voice" || t.Artist != "LOCUCOES" {
			continue
		}
		if _, err := os.Stat(t.Path); err != nil {
			continue
		}
		if suffix, ok := scheduledLocutionName(filepath.Base(t.Path), when); ok {
			byPosition[suffix] = t
		}
	}
	if len(byPosition) == 0 {
		return entries
	}
	// The A/B pair takes priority over an unsuffixed file, as requested.
	positions := []string{}
	if _, ok := byPosition["A"]; ok {
		positions = append(positions, "A")
	}
	if _, ok := byPosition["B"]; ok {
		positions = append(positions, "B")
	}
	if len(positions) == 0 {
		if _, ok := byPosition[""]; ok {
			positions = append(positions, "")
		}
	}
	makeEntry := func(t Track) Entry {
		base := entries[0]
		return Entry{ID: uid(), TrackID: t.ID, Source: "Locução automática · " + filepath.Base(t.Path), BlockID: base.BlockID, BlockName: base.BlockName, ProgramName: base.ProgramName, BlockKind: "musical", ScheduledAt: base.ScheduledAt}
	}
	result := make([]Entry, 0, len(entries)+len(positions))
	if t, ok := byPosition["A"]; ok {
		result = append(result, makeEntry(t))
	}
	if t, ok := byPosition[""]; ok && len(positions) == 1 && positions[0] == "" {
		index := len(entries) / 2
		if index < 1 {
			index = 1
		}
		result = append(result, entries[:index]...)
		result = append(result, makeEntry(t))
		result = append(result, entries[index:]...)
	} else {
		result = append(result, entries...)
	}
	if t, ok := byPosition["B"]; ok {
		result = append(result, makeEntry(t))
	}
	return result
}

func (s *Store) ensureAutoFolders() error {
	for _, name := range []string{"CARIMBOS", "LOCUCOES", "TRILHAS_LOCUCAO"} {
		if err := os.MkdirAll(studioMediaFolder(s, name), 0700); err != nil {
			return fmt.Errorf("criar pasta %s: %w", name, err)
		}
	}
	return nil
}
