package main

import (
	"crypto/rand"
	"errors"
	"fmt"
	"net/http"
	"os"
	"path/filepath"
	"strings"
	"time"
)

const folderPrefix = "@PASTA:"

type AudioFolder struct {
	ID           string   `json:"id"`
	Code         string   `json:"code"`
	Name         string   `json:"name"`
	Path         string   `json:"path"`
	Kind         string   `json:"kind"`
	Recursive    bool     `json:"recursive"`
	ShowInStudio *bool    `json:"showInStudio,omitempty"`
	Used         []string `json:"used"`
	LastID       string   `json:"lastId"`
	Count        int      `json:"count"`
}

func folderIndex(st *State, id string) int {
	for i, p := range st.AudioFolders {
		if p.ID == strings.TrimPrefix(id, folderPrefix) {
			return i
		}
	}
	return -1
}
func entryExists(st *State, id string) bool {
	if strings.HasPrefix(id, commercialGroupPrefix) {
		return commercialGroupIndex(st, id) >= 0
	}
	if strings.HasPrefix(id, readingPrefix) {
		return codePattern.MatchString(readingCode(id))
	}
	if isTXTPlaceholder(id) {
		return true
	}
	if strings.HasPrefix(id, smartPrefix) {
		_, found := findSmartScript(st, strings.TrimPrefix(id, smartPrefix))
		return found
	}
	if strings.HasPrefix(id, speechPrefix) {
		return speechIndex(st, id) >= 0
	}
	if strings.HasPrefix(id, folderPrefix) {
		return folderIndex(st, id) >= 0
	}
	if isCommand(id) {
		return true
	}
	for _, t := range st.Tracks {
		if t.ID == id {
			return true
		}
	}
	return false
}
func folderContains(p AudioFolder, path string) bool {
	rel, e := filepath.Rel(pathKey(p.Path), pathKey(path))
	if e != nil || rel == "." || rel == ".." || strings.HasPrefix(rel, ".."+string(filepath.Separator)) {
		return false
	}
	return p.Recursive || filepath.Dir(rel) == "."
}
func folderInsideRoot(root, path string) bool {
	if strings.TrimSpace(root) == "" {
		return false
	}
	rel, err := filepath.Rel(pathKey(root), pathKey(path))
	return err == nil && rel != ".." && !strings.HasPrefix(rel, ".."+string(filepath.Separator))
}
func planTracks(st *State) []Track {
	out := append([]Track{}, st.Tracks...)
	for _, group := range st.CommercialGroups {
		out = append(out, commercialGroupTrack(group))
	}
	for _, reading := range st.Readings {
		out = append(out, Track{ID: readingPrefix + reading.Code, Code: reading.Code, Title: "LEITURA AO VIVO · " + reading.Title, Kind: "reading"})
	}
	for _, c := range st.SpeechCommands {
		out = append(out, speechTrack(c))
	}
	for _, script := range st.SmartScripts {
		out = append(out, smartCommandTrack(script))
	}
	for _, p := range st.AudioFolders {
		out = append(out, Track{ID: folderPrefix + p.ID, Code: p.Code, Title: "Pasta · " + p.Name, Kind: p.Kind})
	}
	return out
}
func folderFiles(p AudioFolder) ([]string, error) {
	if p.Recursive {
		return collectAudio(p.Path)
	}
	entries, e := os.ReadDir(p.Path)
	if e != nil {
		return nil, e
	}
	files := []string{}
	for _, f := range entries {
		if !f.IsDir() && f.Type()&os.ModeSymlink == 0 && supported(f.Name()) {
			files = append(files, filepath.Join(p.Path, f.Name()))
		}
	}
	if len(files) > 50000 {
		return nil, errors.New("limite de 50.000 áudios por pasta")
	}
	return files, nil
}
func mergeFolderFiles(st *State, p AudioFolder, paths []string) int {
	known := map[string]bool{}
	for _, t := range st.Tracks {
		known[pathKey(t.Path)] = true
	}
	added := 0
	for _, path := range paths {
		if !known[pathKey(path)] {
			st.Tracks = append(st.Tracks, trackFromPath(path, p.Kind))
			known[pathKey(path)] = true
			added++
		}
	}
	return added
}
func (a *App) audioFolder(w http.ResponseWriter, r *http.Request) {
	var q struct {
		Folder         AudioFolder `json:"folder"`
		Remove         bool        `json:"remove"`
		Sync           bool        `json:"sync"`
		VisibilityOnly bool        `json:"visibilityOnly"`
		Reclassify     bool        `json:"reclassify"`
	}
	if !decode(w, r, &q) {
		return
	}
	if q.Sync {
		n, e := a.store.syncAudioFolder(q.Folder.ID, true)
		if e != nil {
			fail(w, e, 400)
			return
		}
		send(w, map[string]int{"added": n})
		return
	}
	if q.VisibilityOnly {
		if q.Folder.ShowInStudio == nil {
			fail(w, errors.New("informe se a pasta deve aparecer no estúdio"), 400)
			return
		}
		if err := a.store.update(func(st *State) error {
			i := folderIndex(st, q.Folder.ID)
			if i < 0 {
				return errors.New("pasta não encontrada")
			}
			st.AudioFolders[i].ShowInStudio = q.Folder.ShowInStudio
			return nil
		}); err != nil {
			fail(w, err, 400)
			return
		}
		send(w, map[string]any{"visible": *q.Folder.ShowInStudio})
		return
	}
	p := q.Folder
	p.Code = normalizedCode(p.Code)
	p.Name = strings.TrimSpace(p.Name)
	var paths []string
	var e error
	if !q.Remove {
		if strings.TrimSpace(p.Path) == "" || !validKind(p.Kind) || len(p.Name) > 160 {
			fail(w, errors.New("informe a pasta, nome e categoria"), 400)
			return
		}
		p.Path, e = filepath.Abs(p.Path)
		if e == nil {
			paths, e = folderFiles(p)
		}
		if e != nil {
			fail(w, e, 400)
			return
		}
		if p.Name == "" {
			p.Name = filepath.Base(p.Path)
		}
	}
	added := 0
	e = a.store.update(func(st *State) error {
		if !q.Remove && st.ManualCodesOnly && !folderInsideRoot(st.Settings.MediaRoot, p.Path) {
			return errors.New("selecione a raiz e escolha uma pasta dentro dela antes de cadastrar")
		}
		i := -1
		if p.ID != "" {
			i = folderIndex(st, p.ID)
			if i < 0 {
				return errors.New("código de pasta não encontrado")
			}
		}
		if q.Remove {
			if i < 0 {
				return errors.New("selecione uma pasta")
			}
			ref := folderPrefix + p.ID
			if name := templateReference(st, ref); name != "" {
				return errors.New("esta pasta é usada no roteiro " + name + "; edite o roteiro primeiro")
			}
			for _, en := range st.Queue {
				if en.TrackID == ref {
					return errors.New("remova este código da fila antes de excluir")
				}
			}
			for _, sc := range st.Schedules {
				for _, id := range sc.TrackIDs {
					if id == ref {
						return errors.New("esta pasta é usada em um bloco; edite o bloco primeiro")
					}
				}
			}
			st.AudioFolders = append(st.AudioFolders[:i], st.AudioFolders[i+1:]...)
			return nil
		}
		if i < 0 {
			if len(st.AudioFolders) >= 500 {
				return errors.New("limite de 500 pastas cadastradas")
			}
			if p.Code == "" {
				p.Code = nextAvailableCode(st, "P")
			}
			for _, other := range st.AudioFolders {
				if pathKey(other.Path) == pathKey(p.Path) {
					return errors.New("esta pasta já está cadastrada; edite o registro existente")
				}
			}
			p.ID = uid()
			p.Used = []string{}
		} else {
			if p.Code == "" {
				p.Code = st.AudioFolders[i].Code
			}
			for j, other := range st.AudioFolders {
				if j != i && pathKey(other.Path) == pathKey(p.Path) {
					return errors.New("este caminho já pertence a outra pasta cadastrada")
				}
			}
			old := st.AudioFolders[i]
			if pathKey(old.Path) == pathKey(p.Path) && old.Kind == p.Kind {
				p.Used = old.Used
				p.LastID = old.LastID
			} else {
				p.Used = []string{}
			}
		}
		if q.Reclassify {
			members := map[string]bool{}
			for _, path := range paths {
				members[pathKey(path)] = true
			}
			for i, t := range st.Tracks {
				if !members[pathKey(t.Path)] || t.Kind == p.Kind {
					continue
				}
				if p.Kind != "commercial" {
					for _, c := range st.Campaigns {
						if c.TrackID == t.ID {
							return errors.New("esta pasta contém um comercial programado; mantenha sua categoria ou desmarque a aplicação aos áudios já cadastrados")
						}
					}
				}
				if p.Kind != "jingle" && stampReference(st, t.ID) {
					return errors.New("esta pasta contém uma vinheta usada como carimbo; preserve sua categoria")
				}
				if p.Kind != "bed" {
					for _, c := range st.SpeechCommands {
						if c.BedID == t.ID {
							return errors.New("trilha usada em comando TTS; mantenha a categoria Trilha ou altere o comando")
						}
					}
					if st.Settings.VoiceBedID == t.ID {
						return errors.New("esta pasta contém a trilha padrão; preserve a categoria dos áudios já cadastrados")
					}
					for _, clip := range st.Tracks {
						if clip.BedID == t.ID {
							return errors.New("esta pasta contém uma trilha vinculada; preserve a categoria dos áudios já cadastrados")
						}
					}
				}
				st.Tracks[i].Kind = p.Kind
			}
		}
		added = mergeFolderFiles(st, p, paths)
		p.Count = 0
		for _, t := range st.Tracks {
			if t.Kind == p.Kind && folderContains(p, t.Path) {
				if info, e := os.Stat(t.Path); e == nil && info.Mode().IsRegular() {
					p.Count++
				}
			}
		}
		if i < 0 {
			st.AudioFolders = append(st.AudioFolders, p)
		} else {
			st.AudioFolders[i] = p
		}
		preselectQueuedAudio(st, time.Now())
		return nil
	})
	if e != nil {
		fail(w, e, 400)
		return
	}
	a.store.mu.Lock()
	if a.store.folderScans == nil {
		a.store.folderScans = map[string]time.Time{}
	}
	a.store.folderScans[p.ID] = time.Now()
	a.store.mu.Unlock()
	send(w, map[string]any{"folder": p, "added": added})
}
func (s *Store) syncAudioFolder(id string, force bool) (int, error) {
	s.folderMu.Lock()
	defer s.folderMu.Unlock()
	s.mu.Lock()
	i := folderIndex(&s.state, id)
	if i < 0 {
		s.mu.Unlock()
		return 0, errors.New("pasta não encontrada")
	}
	p := s.state.AudioFolders[i]
	last := s.folderScans[p.ID]
	s.mu.Unlock()
	if !force && time.Since(last) < time.Minute {
		return 0, nil
	}
	paths, e := folderFiles(p)
	if e != nil {
		return 0, fmt.Errorf("pasta %s indisponível: %w", p.Code, e)
	}
	added := 0
	e = s.update(func(st *State) error {
		i := folderIndex(st, p.ID)
		if i < 0 || pathKey(st.AudioFolders[i].Path) != pathKey(p.Path) || st.AudioFolders[i].Kind != p.Kind || st.AudioFolders[i].Recursive != p.Recursive {
			return errors.New("a pasta mudou durante a atualização; tente novamente")
		}
		added = mergeFolderFiles(st, p, paths)
		count := 0
		for _, t := range st.Tracks {
			if t.Kind == p.Kind && folderContains(p, t.Path) {
				if f, e := os.Stat(t.Path); e == nil && f.Mode().IsRegular() {
					count++
				}
			}
		}
		st.AudioFolders[i].Count = count
		preselectQueuedAudio(st, time.Now())
		return nil
	})
	if e == nil {
		s.mu.Lock()
		if s.folderScans == nil {
			s.folderScans = map[string]time.Time{}
		}
		s.folderScans[p.ID] = time.Now()
		s.mu.Unlock()
	}
	return added, e
}
func (s *Store) selectFolder(st *State, id string, onlyMusic bool, now time.Time) (Track, error) {
	i := folderIndex(st, id)
	if i < 0 {
		return Track{}, errors.New("código de pasta não encontrado")
	}
	p := &st.AudioFolders[i]
	if onlyMusic && p.Kind != "music" {
		return Track{}, errors.New("este código de pasta aguarda o fim do áudio atual")
	}
	pool := []Track{}
	for _, t := range st.Tracks {
		if t.Kind == p.Kind && folderContains(*p, t.Path) {
			if f, e := os.Lstat(t.Path); e == nil && f.Mode().IsRegular() {
				pool = append(pool, t)
			}
		}
	}
	if len(pool) == 0 {
		return Track{}, fmt.Errorf("pasta %s sem áudios disponíveis da categoria escolhida", p.Code)
	}
	used := map[string]bool{}
	for _, id := range p.Used {
		used[id] = true
	}
	exhausted := true
	for _, t := range pool {
		if !used[t.ID] {
			exhausted = false
			break
		}
	}
	if exhausted {
		used = map[string]bool{}
		p.Used = []string{}
	}
	window := time.Duration(st.Settings.RepeatMinutes) * time.Minute
	artists := map[string]bool{}
	if p.Kind == "music" && window > 0 {
		for _, t := range st.Tracks {
			if t.Kind == "music" && t.Artist != "" && now.Sub(s.recent[t.ID]) < window {
				artists[strings.ToLower(t.Artist)] = true
			}
		}
	}
	eligible := []Track{}
	for _, t := range pool {
		if used[t.ID] || (exhausted && len(pool) > 1 && t.ID == p.LastID) {
			continue
		}
		if p.Kind == "music" && window > 0 && (now.Sub(s.recent[t.ID]) < window || artists[strings.ToLower(t.Artist)]) {
			continue
		}
		eligible = append(eligible, t)
	}
	if len(eligible) == 0 {
		return Track{}, fmt.Errorf("pasta %s sem opção elegível; confira o intervalo de repetição de música/artista", p.Code)
	}
	var b [4]byte
	_, _ = rand.Read(b[:])
	n := uint32(b[0])<<24 | uint32(b[1])<<16 | uint32(b[2])<<8 | uint32(b[3])
	t := eligible[n%uint32(len(eligible))]
	p.Used = append(p.Used, t.ID)
	p.LastID = t.ID
	rememberSelection(st, t)
	return t, nil
}
