package main

import (
	"errors"
	"net/http"
	"os"
	"path/filepath"
	"sort"
	"strings"
	"time"
)

type FileItem struct {
	Name      string `json:"name"`
	Path      string `json:"path"`
	Directory bool   `json:"directory"`
	Bytes     int64  `json:"bytes"`
	Modified  string `json:"modified"`
	TrackID   string `json:"trackId"`
}

func directoryListing(path string) (string, string, []FileItem, error) {
	items := []FileItem{}
	if path == "" {
		if isWindows() {
			for drive := 'C'; drive <= 'Z'; drive++ {
				p := string(drive) + ":\\"
				if st, e := os.Stat(p); e == nil && st.IsDir() {
					items = append(items, FileItem{Name: "Unidade " + string(drive) + ":", Path: p, Directory: true})
				}
			}
		} else {
			items = append(items, FileItem{Name: "Sistema de arquivos", Path: "/", Directory: true})
			if home, e := os.UserHomeDir(); e == nil {
				items = append(items, FileItem{Name: "Pasta pessoal", Path: home, Directory: true})
			}
		}
		return "", "", items, nil
	}
	path, e := filepath.Abs(path)
	if e != nil {
		return "", "", nil, e
	}
	entries, e := os.ReadDir(path)
	if e != nil {
		return "", "", nil, e
	}
	if len(entries) > 20000 {
		return "", "", nil, errors.New("esta pasta tem mais de 20.000 itens; abra uma subpasta pelo caminho")
	}
	for _, d := range entries {
		if d.Type()&os.ModeSymlink != 0 {
			continue
		}
		if !d.IsDir() && !supported(d.Name()) {
			continue
		}
		info, e := d.Info()
		if e != nil {
			continue
		}
		items = append(items, FileItem{Name: d.Name(), Path: filepath.Join(path, d.Name()), Directory: d.IsDir(), Bytes: info.Size(), Modified: info.ModTime().Format(time.RFC3339)})
	}
	sort.SliceStable(items, func(i, j int) bool {
		if items[i].Directory != items[j].Directory {
			return items[i].Directory
		}
		return strings.ToLower(items[i].Name) < strings.ToLower(items[j].Name)
	})
	parent := filepath.Dir(path)
	if parent == path {
		parent = ""
	}
	return path, parent, items, nil
}
func (a *App) browseFiles(w http.ResponseWriter, r *http.Request) {
	var q struct {
		Path string `json:"path"`
	}
	if !decode(w, r, &q) {
		return
	}
	path, parent, items, e := directoryListing(q.Path)
	if e != nil {
		fail(w, e, 400)
		return
	}
	a.store.mu.Lock()
	defer a.store.mu.Unlock()
	known := map[string]string{}
	for _, t := range a.store.state.Tracks {
		known[pathKey(t.Path)] = t.ID
	}
	for i := range items {
		items[i].TrackID = known[pathKey(items[i].Path)]
	}
	send(w, map[string]any{"path": path, "parent": parent, "items": items, "roots": a.store.state.Roots})
}
func (a *App) addExplorerFiles(w http.ResponseWriter, r *http.Request) {
	var q struct {
		Paths   []string `json:"paths"`
		Kind    string   `json:"kind"`
		Enqueue bool     `json:"enqueue"`
	}
	if !decode(w, r, &q) {
		return
	}
	if len(q.Paths) == 0 || len(q.Paths) > 5000 {
		fail(w, errors.New("selecione de 1 a 5.000 arquivos de áudio"), 400)
		return
	}
	for _, p := range q.Paths {
		st, e := os.Stat(p)
		if e != nil || !st.Mode().IsRegular() || !supported(p) {
			fail(w, errors.New("um arquivo está ausente ou não é áudio; atualize a pasta"), 400)
			return
		}
	}
	n, e := a.store.addFiles(q.Paths, q.Kind, q.Enqueue)
	if e != nil {
		fail(w, e, 400)
		return
	}
	a.store.mu.Lock()
	defer a.store.mu.Unlock()
	known := map[string]string{}
	for _, t := range a.store.state.Tracks {
		known[pathKey(t.Path)] = t.ID
	}
	ids := []string{}
	for _, p := range q.Paths {
		abs, _ := filepath.Abs(p)
		ids = append(ids, known[pathKey(abs)])
	}
	send(w, map[string]any{"added": n, "trackIds": ids})
}
func (a *App) folderRoot(w http.ResponseWriter, r *http.Request) {
	var q struct {
		Path         string `json:"path"`
		Kind         string `json:"kind"`
		Group        string `json:"group"`
		Name         string `json:"name"`
		ShowInStudio *bool  `json:"showInStudio"`
		Remove       bool   `json:"remove"`
	}
	if !decode(w, r, &q) {
		return
	}
	path, e := filepath.Abs(q.Path)
	if e != nil {
		fail(w, e, 400)
		return
	}
	if !q.Remove {
		st, e := os.Stat(path)
		if e != nil || !st.IsDir() || !validKind(q.Kind) || len([]rune(q.Name)) > 160 || !validShortcutGroup(q.Group) {
			fail(w, errors.New("selecione uma pasta e uma categoria válida"), 400)
			return
		}
	}
	done(w, a.store.update(func(st *State) error {
		for i, root := range st.Roots {
			if pathKey(root.Path) != pathKey(path) {
				continue
			}
			if q.Remove {
				st.Roots = append(st.Roots[:i], st.Roots[i+1:]...)
			} else {
				st.Roots[i].Kind = q.Kind
				st.Roots[i].Group = q.Group
				if strings.TrimSpace(q.Name) != "" {
					st.Roots[i].Name = strings.TrimSpace(q.Name)
				}
				if q.ShowInStudio != nil {
					st.Roots[i].ShowInStudio = q.ShowInStudio
				}
			}
			return nil
		}
		if !q.Remove {
			name := filepath.Base(path)
			if name == "." || name == string(filepath.Separator) {
				name = path
			}
			if strings.TrimSpace(q.Name) != "" {
				name = strings.TrimSpace(q.Name)
			}
			st.Roots = append(st.Roots, FolderRoot{Path: path, Name: name, Kind: q.Kind, Group: q.Group, ShowInStudio: q.ShowInStudio})
		}
		return nil
	}))
}

func validShortcutGroup(group string) bool {
	switch group {
	case "", "general", "jingles", "voice", "beds", "music":
		return true
	}
	return false
}

// Folder icons are presentation metadata. They never change source audio,
// filenames, folders, or the registered playback category.
var validFolderIconNames = func() map[string]bool {
	// IDs must match the operator's catalog in web/folder-icons.js.
	const names = `
folder folderOpen archive star heart bookmark pin key lock unlock settings tools check warning info flag location home globe link paperclip printer books calendar folderBox trash
microphone micHand micStand headphones earbuds speaker sound mute music musicNotes vinyl disc radio antenna bed guitar drums saxophone trumpet violin notes equalizer mixer karaoke dj playlist flashback sertanejo rock international
arrowLeft arrowRight arrowUp arrowDown arrowUpLeft arrowUpRight arrowDownLeft arrowDownRight leftCurve rightCurve back forward rewind fastForward play pause next previous stop repeat shuffle target upTop downBottom
commercial news podcast sports soccer basketball volleyball trophy clock timer bell phone mobile message mail camera video live sun moon sunrise rain cloud car tractor coffee school hospital police
santa mrsClaus christmasTree present snowflake snowman christmasBell fireworks party balloons confetti birthday pumpkin ghost easter egg flower rose beach summer carnival wedding mother father`
	allowed := make(map[string]bool)
	for _, id := range strings.Fields(names) {
		allowed[id] = true
	}
	return allowed
}()

func (a *App) folderIcon(w http.ResponseWriter, r *http.Request) {
	var q struct {
		Path string `json:"path"`
		Icon string `json:"icon"`
	}
	if !decode(w, r, &q) {
		return
	}
	if (q.Icon != "" && !validFolderIconNames[q.Icon]) || strings.TrimSpace(q.Path) == "" {
		fail(w, errors.New("escolha uma pasta e um ícone válido"), 400)
		return
	}
	path, err := filepath.Abs(q.Path)
	if err != nil {
		fail(w, err, 400)
		return
	}
	info, err := os.Stat(path)
	if err != nil || !info.IsDir() {
		fail(w, errors.New("a pasta precisa existir no computador"), 400)
		return
	}
	done(w, a.store.update(func(st *State) error {
		if st.FolderIcons == nil {
			st.FolderIcons = make(map[string]string)
		}
		key := pathKey(path)
		if q.Icon == "" {
			delete(st.FolderIcons, key)
		} else {
			st.FolderIcons[key] = q.Icon
		}
		return nil
	}))
}
