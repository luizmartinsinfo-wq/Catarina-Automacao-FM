package main

import (
	"context"
	"errors"
	"io/fs"
	"net/http"
	"os"
	"path/filepath"
	"sort"
	"strings"
	"time"
)

// Search is restricted to folders explicitly registered with the station.
// Individual tracks do not silently add unrelated folders to the search.
// A search started inside a registered folder stays in that folder's tree.
func explorerSearchRoots(st *State) []string {
	paths := []string{}
	for _, f := range st.AudioFolders {
		if f.ShowInStudio != nil && *f.ShowInStudio { paths = append(paths, f.Path) }
	}
	for _, f := range st.Roots {
		if f.ShowInStudio != nil && *f.ShowInStudio { paths = append(paths, f.Path) }
	}
	return distinctSearchRoots(paths)
}

func explorerPathInsideRoots(folder string, roots []string) bool {
	// Resolve any junction/symlink before comparing with configured roots.
	realFolder, err := filepath.EvalSymlinks(folder)
	if err != nil {
		return false
	}
	for _, root := range roots {
		realRoot, err := filepath.EvalSymlinks(root)
		if err != nil {
			continue
		}
		rel, err := filepath.Rel(realRoot, realFolder)
		if err == nil && rel != ".." && !strings.HasPrefix(rel, ".."+string(filepath.Separator)) {
			return true
		}
	}
	return false
}

func distinctSearchRoots(paths []string) []string {
	candidates := []string{}
	seen := map[string]bool{}
	for _, p := range paths {
		if strings.TrimSpace(p) == "" {
			continue
		}
		abs, err := filepath.Abs(p)
		if err != nil {
			continue
		}
		key := pathKey(abs)
		if seen[key] {
			continue
		}
		if stat, err := os.Stat(abs); err != nil || !stat.IsDir() {
			continue
		}
		seen[key] = true
		candidates = append(candidates, abs)
	}
	sort.Slice(candidates, func(i, j int) bool { return len(candidates[i]) < len(candidates[j]) })
	result := []string{}
	for _, path := range candidates {
		contained := false
		for _, root := range result {
			rel, err := filepath.Rel(root, path)
			if err == nil && rel != ".." && !strings.HasPrefix(rel, ".."+string(filepath.Separator)) {
				contained = true
				break
			}
		}
		if !contained {
			result = append(result, path)
		}
	}
	return result
}

var errExplorerSearchLimit = errors.New("limite seguro da pesquisa")

// A bounded WalkDir keeps a large or offline network library from blocking
// the on-air interface. Directory symlinks are never followed.
func searchAudioFolders(ctx context.Context, roots []string, term string, known map[string]Track) ([]FileItem, bool, int, error) {
	term = strings.ToLower(strings.TrimSpace(term))
	items := []FileItem{}
	if term == "" {
		return items, false, 0, nil
	}
	const maxResults = 3000
	const maxDirectories = 50000
	deadline := time.Now().Add(10 * time.Second)
	seen := map[string]bool{}
	directories := 0
	partial := false
	for _, root := range roots {
		err := filepath.WalkDir(root, func(path string, d fs.DirEntry, walkErr error) error {
			if err := ctx.Err(); err != nil {
				return err
			}
			if time.Now().After(deadline) || directories >= maxDirectories || len(items) >= maxResults {
				return errExplorerSearchLimit
			}
			if walkErr != nil {
				return nil
			} // Inaccessible files do not abort a broadcast search.
			if d.Type()&os.ModeSymlink != 0 {
				return nil
			}
			if d.IsDir() {
				directories++
			} else if !supported(d.Name()) {
				return nil
			}
			if seen[pathKey(path)] {
				return nil
			}
			matching := strings.Contains(strings.ToLower(d.Name()), term)
			track := known[pathKey(path)]
			if !matching && !d.IsDir() {
				matching = strings.Contains(strings.ToLower(track.Title+" "+track.Artist+" "+track.Code), term)
			}
			if !matching {
				return nil
			}
			info, err := d.Info()
			if err != nil {
				return nil
			}
			seen[pathKey(path)] = true
			items = append(items, FileItem{Name: d.Name(), Path: path, Directory: d.IsDir(), Bytes: info.Size(), Modified: info.ModTime().Format(time.RFC3339), TrackID: track.ID})
			return nil
		})
		if errors.Is(err, errExplorerSearchLimit) {
			partial = true
			break
		}
		if err != nil {
			return nil, false, directories, err
		}
	}
	sort.SliceStable(items, func(i, j int) bool {
		if items[i].Directory != items[j].Directory {
			return items[i].Directory
		}
		a, b := strings.ToLower(items[i].Name), strings.ToLower(items[j].Name)
		if a != b {
			return a < b
		}
		return strings.ToLower(items[i].Path) < strings.ToLower(items[j].Path)
	})
	return items, partial, directories, nil
}

func (a *App) searchExplorerFiles(w http.ResponseWriter, r *http.Request) {
	var q struct {
		Path string `json:"path"`
		Term string `json:"term"`
	}
	if !decode(w, r, &q) {
		return
	}
	q.Term = strings.TrimSpace(q.Term)
	if q.Term == "" || len([]rune(q.Term)) > 160 {
		fail(w, errors.New("digite até 160 caracteres para pesquisar"), 400)
		return
	}
	if len(q.Path) > 4096 {
		fail(w, errors.New("caminho de pesquisa inválido"), 400)
		return
	}
	a.store.mu.Lock()
	known := make(map[string]Track, len(a.store.state.Tracks))
	for _, t := range a.store.state.Tracks {
		known[pathKey(t.Path)] = t
	}
	roots := explorerSearchRoots(&a.store.state)
	a.store.mu.Unlock()
	if q.Path != "" {
		folder, err := filepath.Abs(q.Path)
		if err != nil {
			fail(w, err, 400)
			return
		}
		if info, err := os.Stat(folder); err != nil || !info.IsDir() {
			fail(w, errors.New("pasta de pesquisa não encontrada"), 400)
			return
		}
		if !explorerPathInsideRoots(folder, roots) {
			fail(w, errors.New("a pesquisa está limitada às pastas cadastradas na rádio"), 400)
			return
		}
		roots = []string{folder}
	}
	items, partial, scanned, err := searchAudioFolders(r.Context(), roots, q.Term, known)
	if err != nil {
		if r.Context().Err() != nil {
			return
		}
		fail(w, err, 400)
		return
	}
	send(w, map[string]any{"items": items, "partial": partial, "scannedFolders": scanned, "searchedRoots": len(roots), "scope": q.Path})
}
