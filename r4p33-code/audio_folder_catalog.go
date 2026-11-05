package main

import (
	"log"
	"strings"
	"time"
)

func queuedAudioNeedsChoice(ref string) bool {
	return strings.HasPrefix(ref, folderPrefix) || strings.HasPrefix(ref, commercialGroupPrefix) || ref == "@MUSICA" || ref == "@VINHETA"
}

func unpreparedQueueAudio(ref string) Track {
	return Track{ID: ref, Title: "GRADE: áudio ainda não definido ou indisponível", Kind: "missing"}
}

// Choose the exact audio when the entry enters the queue. The listener then
// sees the real title/duration before PLAY, and the playback handover only
// needs to open a known audio file. Existing selections are never replaced.
func preselectQueuedAudio(st *State, now time.Time) bool {
	changed := false
	cache := map[string][]Track{}
	day := now.Format("2006-01-02")
	reserved := map[string]map[string]bool{}
	lastGroup := map[string]string{}
	for _, entry := range st.Queue {
		if strings.HasPrefix(entry.TrackID, commercialGroupPrefix) && entry.SelectedTrackID != "" {
			lastGroup[entry.TrackID] = entry.SelectedTrackID
		}
		if entry.SelectedTrackID != "" && strings.HasPrefix(entry.TrackID, folderPrefix) {
			if reserved[entry.TrackID] == nil {
				reserved[entry.TrackID] = map[string]bool{}
			}
			reserved[entry.TrackID][entry.SelectedTrackID] = true
		}
	}
	for i := range st.Queue {
		e := &st.Queue[i]
		if e.SelectedTrackID != "" || !queuedAudioNeedsChoice(e.TrackID) {
			continue
		}
		seed := e.BlockID
		if seed == "" {
			seed = e.ID
		} else {
			seed = strings.TrimSuffix(seed, "/"+day)
		}
		position := 0
		length := 1
		if e.PlanLength > 0 && e.PlanIndex >= 0 && e.PlanIndex < e.PlanLength && e.PlanLength <= 5000 {
			position, length = e.PlanIndex, e.PlanLength
		}
		refs := make([]string, length)
		refs[position] = e.TrackID
		selected := chosenTXTTracksCached(st, refs, seed, day, cache)[position]
		if strings.HasPrefix(e.TrackID, commercialGroupPrefix) && selected != "" && lastGroup[e.TrackID] != "" {
			pool := commercialGroupChoices(st, e.TrackID, day)
			for j, candidate := range pool {
				if candidate == lastGroup[e.TrackID] {
					selected = pool[(j+1)%len(pool)]
					break
				}
			}
		}
		if selected != "" && e.BlockID == "" && strings.HasPrefix(e.TrackID, folderPrefix) {
			// Manual folder insertion keeps the station's no-repeat cycle.
			if index := folderIndex(st, e.TrackID); index >= 0 {
				folder := st.AudioFolders[index]
				used := map[string]bool{}
				for _, id := range folder.Used {
					used[id] = true
				}
				pool := cache[e.TrackID]
				if len(used) >= len(pool) {
					used = map[string]bool{}
				}
				start := 0
				for j, tr := range pool {
					if tr.ID == selected {
						start = j
						break
					}
				}
				try := func(avoidReserved, avoidLast bool) string {
					for j := 0; j < len(pool); j++ {
						id := pool[(start+j)%len(pool)].ID
						if used[id] || (avoidReserved && reserved[e.TrackID][id]) || (avoidLast && len(pool) > 1 && id == folder.LastID) {
							continue
						}
						return id
					}
					return ""
				}
				choice := try(true, len(folder.Used) >= len(pool))
				if choice == "" {
					choice = try(false, len(folder.Used) >= len(pool))
				}
				if choice == "" {
					choice = try(false, false)
				}
				if choice != "" {
					selected = choice
				}
			}
		}
		if selected != "" {
			e.SelectedTrackID = selected
			if strings.HasPrefix(e.TrackID, commercialGroupPrefix) {
				lastGroup[e.TrackID] = selected
			}
			if strings.HasPrefix(e.TrackID, folderPrefix) {
				if reserved[e.TrackID] == nil {
					reserved[e.TrackID] = map[string]bool{}
				}
				reserved[e.TrackID][selected] = true
			}
			changed = true
		}
	}
	return changed
}

func rememberPreselectedFolderTrack(st *State, ref string, picked Track) {
	index := folderIndex(st, ref)
	if index < 0 {
		return
	}
	folder := &st.AudioFolders[index]
	count := 0
	for _, tr := range st.Tracks {
		if tr.Kind == folder.Kind && folderContains(*folder, tr.Path) {
			count++
		}
	}
	if count > 0 && len(folder.Used) >= count {
		folder.Used = nil
	}
	for _, id := range folder.Used {
		if id == picked.ID {
			folder.LastID = picked.ID
			return
		}
	}
	folder.Used = append(folder.Used, picked.ID)
	folder.LastID = picked.ID
}

// When a new TXT block first refers to a folder whose files have not yet
// entered the catalog, resolve it in a background pass. Never scan a folder
// from /api/take: slow LAN disks must not delay the physical audio handover.
func (s *Store) refreshUnresolvedQueuedFolders(now time.Time) {
	s.mu.Lock()
	unresolved := map[string]AudioFolder{}
	missingGlobal := false
	for _, entry := range s.state.Queue {
		if entry.SelectedTrackID != "" {
			continue
		}
		if strings.HasPrefix(entry.TrackID, folderPrefix) {
			if idx := folderIndex(&s.state, entry.TrackID); idx >= 0 {
				folder := s.state.AudioFolders[idx]
				unresolved[folder.ID] = folder
			}
		} else if entry.TrackID == "@MUSICA" || entry.TrackID == "@VINHETA" {
			missingGlobal = true
		}
	}
	s.mu.Unlock()
	if len(unresolved) == 0 && !missingGlobal {
		return
	}
	if missingGlobal {
		// The existing catalog worker covers all registered audio roots.
		// It also preselects every unresolved entry once the scan is complete.
		s.refreshAudioFolderCatalog(now)
		return
	}
	if !s.folderMu.TryLock() {
		return // Another catalog refresh is already resolving the same paths.
	}
	defer s.folderMu.Unlock()
	type folderScan struct {
		folder AudioFolder
		paths  []string
	}
	results := make([]folderScan, 0, len(unresolved))
	for _, folder := range unresolved {
		paths, err := folderFiles(folder)
		if err != nil {
			log.Printf("catálogo GRADE: pasta indisponível %s: %v", folder.Name, err)
			continue
		}
		results = append(results, folderScan{folder: folder, paths: paths})
	}
	if len(results) == 0 {
		return
	}
	if err := s.update(func(st *State) error {
		for _, result := range results {
			idx := folderIndex(st, result.folder.ID)
			if idx < 0 || pathKey(st.AudioFolders[idx].Path) != pathKey(result.folder.Path) || st.AudioFolders[idx].Kind != result.folder.Kind || st.AudioFolders[idx].Recursive != result.folder.Recursive {
				continue
			}
			mergeFolderFiles(st, result.folder, result.paths)
			st.AudioFolders[idx].Count = len(result.paths)
		}
		preselectQueuedAudio(st, now)
		return nil
	}); err != nil {
		log.Printf("catálogo GRADE: pré-escolha adiada: %v", err)
	}
}

// Folder scans run during startup and in a background worker, not in /api/take.
// Missing removable/network folders are logged but never stop the studio.
func (s *Store) refreshAudioFolderCatalog(now time.Time) {
	s.folderMu.Lock()
	defer s.folderMu.Unlock()
	s.mu.Lock()
	folders := append([]AudioFolder(nil), s.state.AudioFolders...)
	roots := append([]FolderRoot(nil), s.state.Roots...)
	s.mu.Unlock()
	type scan struct {
		folder AudioFolder
		paths  []string
	}
	results := make([]scan, 0, len(folders))
	// Watch all registered audio shortcuts (including voice, news and beds).
	// Commercials retain their own C000–C999 filename convention.
	rootResults := make([]scan, 0, len(roots))
	rootSeen := map[string]bool{}
	for _, folder := range folders {
		rootSeen[pathKey(folder.Path)] = true
	}
	for _, root := range roots {
		if !validKind(root.Kind) {
			continue
		}
		if rootSeen[pathKey(root.Path)] {
			continue
		}
		rootSeen[pathKey(root.Path)] = true
		paths, err := folderFiles(AudioFolder{Path: root.Path})
		if err != nil {
			continue
		}
		rootResults = append(rootResults, scan{folder: AudioFolder{Path: root.Path, Name: root.Name, Kind: root.Kind}, paths: paths})
	}
	for _, folder := range folders {
		paths, err := folderFiles(folder)
		if err != nil {
			log.Printf("catálogo: não foi possível ler pasta %s: %v", folder.Name, err)
			continue
		}
		results = append(results, scan{folder: folder, paths: paths})
	}
	// Avoid rewriting cadastro.json if the folders and queue have not changed.
	s.mu.Lock()
	known := make(map[string]bool, len(s.state.Tracks))
	for _, tr := range s.state.Tracks {
		known[pathKey(tr.Path)] = true
	}
	needsUpdate := false
	for _, result := range results {
		if idx := folderIndex(&s.state, result.folder.ID); idx >= 0 && s.state.AudioFolders[idx].Count != len(result.paths) {
			needsUpdate = true
		}
		for _, path := range result.paths {
			if !known[pathKey(path)] {
				needsUpdate = true
				break
			}
		}
	}
	for _, result := range rootResults {
		for _, path := range result.paths {
			if !known[pathKey(path)] {
				needsUpdate = true
				break
			}
		}
	}
	if !needsUpdate {
		for _, en := range s.state.Queue {
			if en.SelectedTrackID == "" && (strings.HasPrefix(en.TrackID, folderPrefix) || en.TrackID == "@MUSICA" || en.TrackID == "@VINHETA") {
				needsUpdate = true
				break
			}
		}
	}
	s.mu.Unlock()
	if !needsUpdate {
		return
	}
	if err := s.update(func(st *State) error {
		for _, result := range rootResults {
			mergeFolderFiles(st, result.folder, result.paths)
		}
		for _, result := range results {
			idx := folderIndex(st, result.folder.ID)
			if idx < 0 || pathKey(st.AudioFolders[idx].Path) != pathKey(result.folder.Path) || st.AudioFolders[idx].Kind != result.folder.Kind || st.AudioFolders[idx].Recursive != result.folder.Recursive {
				continue
			}
			mergeFolderFiles(st, result.folder, result.paths)
			st.AudioFolders[idx].Count = len(result.paths)
		}
		preselectQueuedAudio(st, now)
		return nil
	}); err != nil {
		log.Printf("catálogo: atualização adiada: %v", err)
	}
}

func (s *Store) maintainAudioFolderCatalog(done <-chan struct{}) {
	ticker := time.NewTicker(60 * time.Second)
	defer ticker.Stop()
	for {
		select {
		case <-done:
			return
		case now := <-ticker.C:
			s.refreshAudioFolderCatalog(now)
		}
	}
}
