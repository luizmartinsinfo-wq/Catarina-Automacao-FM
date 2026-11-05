package main

import (
	"fmt"
	"strings"
)

func seedSpeechCommands(st *State) {
	used := map[string]bool{}
	for _, t := range st.Tracks {
		used[normalizedCode(t.Code)] = true
	}
	for _, p := range st.AudioFolders {
		used[p.Code] = true
	}
	st.SpeechCommands = defaultSpeechCommands()
	for i := range st.SpeechCommands {
		base := st.SpeechCommands[i].Code
		code := base
		for n := 2; used[code]; n++ {
			code = fmt.Sprintf("%s_%d", base, n)
		}
		st.SpeechCommands[i].Code = code
		used[code] = true
	}
}

// A commercial block may include its opening/closing jingle. The presence of
// any commercial makes the entire block commercial, never a musical auto pool.
func referenceBlockKind(st *State, ids []string) string {
	onlyVoice := len(ids) > 0
	for _, id := range ids {
		kind := ""
		if strings.HasPrefix(id, commercialGroupPrefix) {
			kind = "commercial"
		} else if i := folderIndex(st, id); strings.HasPrefix(id, folderPrefix) && i >= 0 {
			kind = st.AudioFolders[i].Kind
		} else if i := speechIndex(st, id); strings.HasPrefix(id, speechPrefix) && i >= 0 {
			kind = speechTrack(st.SpeechCommands[i]).Kind
		} else if strings.HasPrefix(id, smartPrefix) {
			if _, ok := findSmartScript(st, strings.TrimPrefix(id, smartPrefix)); ok {
				kind = "voice"
			}
		} else if strings.HasPrefix(id, readingPrefix) {
			kind = "reading"
		} else if isCommand(id) {
			kind = virtualTrack(id).Kind
		} else {
			for _, t := range st.Tracks {
				if t.ID == id {
					kind = t.Kind
					break
				}
			}
		}
		if kind == "commercial" {
			return "commercial"
		}
		if kind != "voice" && kind != "news" && kind != "reading" {
			onlyVoice = false
		}
	}
	if onlyVoice {
		return "speech"
	}
	return "musical"
}
func groupCommercialEntries(entries []Entry) []Entry {
	groups := map[string][]Entry{}
	for _, en := range entries {
		if en.BlockKind == "commercial" && en.BlockID != "" {
			groups[en.BlockID] = append(groups[en.BlockID], en)
		}
	}
	seen := map[string]bool{}
	out := make([]Entry, 0, len(entries))
	for _, en := range entries {
		if group, ok := groups[en.BlockID]; ok {
			if !seen[en.BlockID] {
				out = append(out, group...)
				seen[en.BlockID] = true
			}
		} else {
			out = append(out, en)
		}
	}
	return out
}
