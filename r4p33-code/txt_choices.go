package main

import (
	"crypto/sha256"
	"os"
	"slices"
	"sort"
	"strconv"
	"strings"
)

// Resolve a planned block without replacing an audio the operator already
// arranged. The pin is valid only for the exact sequence of TXT references
// saved for that date; an external edit invalidates it automatically.
func pinnedTXTChoices(st *State, ids []string, slotID, day string, cached map[string][]Track) []string {
	if pin, ok := st.PlanChoicePins[slotID+"/"+day]; ok && slices.Equal(pin.References, ids) && len(pin.Selected) == len(ids) {
		return append([]string{}, pin.Selected...)
	}
	return chosenTXTTracksCached(st, ids, slotID, day, cached)
}

// Preselect each TXT folder/automatic slot without changing rotation counters.
// The same day, block and position always point at the same track while the
// library is unchanged. Thus the studio preview matches what will air.
func chosenTXTTracks(st *State, ids []string, slotID, day string) []string {
	return chosenTXTTracksCached(st, ids, slotID, day, map[string][]Track{})
}

func chosenTXTTracksCached(st *State, ids []string, slotID, day string, cached map[string][]Track) []string {
	selected := make([]string, len(ids))
	used := map[string]bool{}
	usedArtists := map[string]bool{}
	for index, ref := range ids {
		if strings.HasPrefix(ref, commercialGroupPrefix) {
			pool := commercialGroupChoices(st, ref, day)
			if len(pool) != 0 {
				digest := sha256.Sum256([]byte(slotID + "/" + day + "/" + ref))
				start := int(digest[0]) % len(pool)
				for offset := range pool {
					candidate := pool[(start+index+offset)%len(pool)]
					if !used[candidate] || offset == len(pool)-1 {
						selected[index] = candidate
						used[candidate] = true
						break
					}
				}
			}
			continue
		}
		kind := ""
		var folder *AudioFolder
		switch {
		case strings.HasPrefix(ref, folderPrefix):
			if i := folderIndex(st, ref); i >= 0 {
				folder = &st.AudioFolders[i]
				kind = folder.Kind
			}
		case ref == "@MUSICA":
			kind = "music"
		case ref == "@VINHETA":
			kind = "jingle"
		}
		if kind == "" {
			continue
		}
		pool, loaded := cached[ref]
		if !loaded {
			pool = []Track{}
			for _, t := range st.Tracks {
				if t.Kind != kind || (folder != nil && !folderContains(*folder, t.Path)) {
					continue
				}
				if info, err := os.Stat(t.Path); err == nil && info.Mode().IsRegular() {
					pool = append(pool, t)
				}
			}
			sort.Slice(pool, func(i, j int) bool { return pool[i].ID < pool[j].ID })
			cached[ref] = pool
		}
		if len(pool) == 0 {
			continue
		}
		digest := sha256.Sum256([]byte(slotID + "/" + day + "/" + strconv.Itoa(index) + "/" + ref))
		start := (uint64(digest[0])<<24 | uint64(digest[1])<<16 | uint64(digest[2])<<8 | uint64(digest[3])) % uint64(len(pool))
		pick := func(avoidArtist bool, avoidTrack bool) string {
			for offset := range pool {
				t := pool[(int(start)+offset)%len(pool)]
				if avoidTrack && used[t.ID] {
					continue
				}
				if avoidArtist && t.Artist != "" && usedArtists[strings.ToLower(t.Artist)] {
					continue
				}
				return t.ID
			}
			return ""
		}
		choice := pick(true, true)
		if choice == "" {
			choice = pick(false, true)
		}
		if choice == "" {
			choice = pick(false, false)
		}
		selected[index] = choice
		used[choice] = true
		for _, t := range pool {
			if t.ID == choice && t.Artist != "" {
				usedArtists[strings.ToLower(t.Artist)] = true
				break
			}
		}
	}
	return selected
}
