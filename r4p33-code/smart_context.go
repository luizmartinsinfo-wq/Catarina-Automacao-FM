package main

import (
	"crypto/sha256"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"os"
	"sort"
	"strings"
	"time"
)

// The same snapshot supplies both the on-air script and the cache signature.
// This prevents a prepared announcer from saying a song title after a grade
// reorder, while treating the just-finished on-air song as the same recording.
func smartMusicContext(st *State, entryID string) (string, Track, string) {
	last := []string{}
	activeMusic := []PlaybackRecord{}
	activeIDs := map[string]bool{}
	for _, rec := range st.ActivePlaybacks {
		if rec.Kind == "music" && rec.Status == "tocando" {
			activeMusic = append(activeMusic, rec)
			activeIDs[rec.EntryID] = true
		}
	}
	sort.Slice(activeMusic, func(i, j int) bool { return activeMusic[i].StartedAt > activeMusic[j].StartedAt })
	for _, rec := range activeMusic {
		if len(last) >= 3 {
			break
		}
		last = append(last, smartName(Track{Title: rec.Title, Artist: rec.Artist}))
	}
	for i := len(st.Played) - 1; i >= 0 && len(last) < 3; i-- {
		rec := st.Played[i]
		if rec.Kind != "music" || rec.Status == "erro" || activeIDs[rec.EntryID] {
			continue
		}
		last = append(last, smartName(Track{Title: rec.Title, Artist: rec.Artist}))
	}
	previous := strings.Join(last, ", ")
	if previous == "" {
		previous = "a nossa programação musical"
	}
	var next Track
	searching := entryID == ""
	tracks := make(map[string]Track, len(st.Tracks))
	for _, t := range st.Tracks {
		tracks[t.ID] = t
	}
	for _, en := range st.Queue {
		if !searching {
			if en.ID == entryID {
				searching = true
			}
			continue
		}
		// Um anuncio nao deve atravessar uma PAUSA ou leitura ao vivo.
		if en.TrackID == "@PAUSA" || strings.HasPrefix(en.TrackID, readingPrefix) {
			break
		}
		// A musical TXT block can reference an @PASTA code while storing the
		// actual, already-drawn song in SelectedTrackID. Announce that concrete
		// song, never the folder name or a random track from its pool.
		for _, id := range []string{en.SelectedTrackID, en.TrackID} {
			if t, ok := tracks[id]; ok && t.Kind == "music" {
				next = t
				break
			}
		}
		if next.ID != "" {
			break
		}
	}
	b, _ := json.Marshal(struct {
		Last                         []string
		NextID, NextName, NextArtist string
	}{last, next.ID, next.Title, next.Artist})
	hash := sha256.Sum256(b)
	return previous, next, hex.EncodeToString(hash[:])
}

// Reserva a mesma musica para o anuncio, o refrão e a faixa completa.
// So atua em comandos musicais dinamicos; um MP3 explicito nao e alterado.
func (a *App) bindNextMusicForAnnouncement(entryID string) error {
	return a.store.update(func(st *State) error {
		start := -1
		for i := range st.Queue {
			if st.Queue[i].ID == entryID {
				start = i
				break
			}
		}
		if start < 0 {
			return errors.New("o anuncio saiu da fila")
		}
		for i := start + 1; i < len(st.Queue) && i <= start+25; i++ {
			en := &st.Queue[i]
			if en.TrackID == "@PAUSA" || strings.HasPrefix(en.TrackID, readingPrefix) {
				return nil
			}
			kind := ""
			if en.TrackID == "@MUSICA" {
				kind = "automatic"
			}
			if strings.HasPrefix(en.TrackID, folderPrefix) {
				if n := folderIndex(st, en.TrackID); n >= 0 && st.AudioFolders[n].Kind == "music" {
					kind = "folder"
				}
			}
			if kind == "" {
				for _, t := range st.Tracks {
					if t.ID == en.TrackID && t.Kind == "music" {
						return nil
					}
				}
				continue
			}
			for _, t := range st.Tracks {
				if t.ID == en.SelectedTrackID && t.Kind == "music" {
					if stat, err := os.Stat(t.Path); err == nil && stat.Mode().IsRegular() {
						return nil
					}
				}
			}
			var chosen Track
			var err error
			if kind == "automatic" {
				chosen, err = a.store.selectAutomatic(st, "music", time.Now())
			} else {
				chosen, err = a.store.selectFolder(st, en.TrackID, true, time.Now())
			}
			if err != nil {
				return fmt.Errorf("proxima musica ainda nao selecionada: %w", err)
			}
			en.SelectedTrackID = chosen.ID
			return nil
		}
		return nil
	})
}
