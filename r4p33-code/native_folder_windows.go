//go:build windows

package main

import (
	"encoding/json"
	"errors"
	"io/fs"
	"net/http"
	"os"
	"path/filepath"
	"sort"
	"strings"
)

type nativeFolderFile struct {
	Index int    `json:"index"`
	Name  string `json:"name"`
	path  string
}

type nativeFolderList struct {
	Index int                `json:"index"`
	Name  string             `json:"name"`
	Source string            `json:"source"`
	Files []nativeFolderFile `json:"files"`
}

// Only directories already explicitly configured by the operator are scanned.
// No request can supply a new path; this is intentionally read-only.
func (a *App) nativeConfiguredFolders() []nativeFolderList {
	a.store.mu.Lock()
	folders := append([]AudioFolder(nil), a.store.state.AudioFolders...)
	roots := append([]FolderRoot(nil), a.store.state.Roots...)
	a.store.mu.Unlock()
	type spec struct{ name, path, source string; recursive bool }
	specs := []spec{}
	seen := map[string]bool{}
	add := func(name, path, source string, recursive bool) {
		path = filepath.Clean(strings.TrimSpace(path))
		key := strings.ToLower(path)
		if path == "." || path == "" || seen[key] || len(specs) >= 50 {
			return
		}
		seen[key] = true
		specs = append(specs, spec{name: name, path: path, source: source, recursive: recursive})
	}
	for _, f := range folders { add(f.Name, f.Path, "Este teste", f.Recursive) }
	for _, f := range roots { add(f.Name, f.Path, "Este teste", true) }
	// Other test versions deliberately use isolated databases. Read their folder
	// registrations without importing their state or writing to their files.
	base, err := os.UserConfigDir()
	if err == nil {
		profiles := []string{"CatarinaAutomacao", "CatarinaAutomacaoTeste073", "CatarinaAutomacaoTeste072", "CatarinaAutomacaoTeste071", "CatarinaAutomacaoTeste070", "CatarinaAutomacaoTeste069", "CatarinaAutomacaoTeste068", "CatarinaAutomacaoTeste067", "CatarinaAutomacaoTeste066", "CatarinaAutomacaoTeste065", "CatarinaAutomacaoTeste064"}
		for _, profile := range profiles {
			data, readErr := os.ReadFile(filepath.Join(base, profile, "cadastro.json"))
			if readErr != nil { continue }
			var saved struct {
				AudioFolders []AudioFolder `json:"audioFolders"`
				Roots []FolderRoot `json:"roots"`
			}
			if json.Unmarshal(data, &saved) != nil { continue }
			for _, f := range saved.AudioFolders { add(f.Name, f.Path, profile, f.Recursive) }
			for _, f := range saved.Roots { add(f.Name, f.Path, profile, true) }
		}
	}
	result := make([]nativeFolderList, 0, len(specs))
	for i, folder := range specs {
		entry := nativeFolderList{Index: i, Name: folder.name, Source: folder.source, Files: []nativeFolderFile{}}
		if entry.Name == "" { entry.Name = filepath.Base(folder.path) }
		collected := []nativeFolderFile{}
		_ = filepath.WalkDir(folder.path, func(path string, d fs.DirEntry, err error) error {
			if err != nil { return nil }
			if d.IsDir() {
				if path != folder.path && !folder.recursive { return filepath.SkipDir }
				return nil
			}
			if d.Type()&os.ModeSymlink != 0 || !strings.EqualFold(filepath.Ext(d.Name()), ".mp3") { return nil }
			rel, e := filepath.Rel(folder.path, path)
			if e != nil || strings.HasPrefix(rel, "..") { return nil }
			collected = append(collected, nativeFolderFile{Name: rel, path: path})
			if len(collected) >= 200 { return filepath.SkipAll }
			return nil
		})
		sort.Slice(collected, func(i, j int) bool { return strings.ToLower(collected[i].Name) < strings.ToLower(collected[j].Name) })
		if len(collected) > 200 { collected = collected[:200] }
		for j := range collected { collected[j].Index = j }
		entry.Files = collected
		result = append(result, entry)
	}
	return result
}

func (a *App) nativeFolderFile(folderIndex, fileIndex int, expectedName string) (string, error) {
	folders := a.nativeConfiguredFolders()
	if folderIndex < 0 || folderIndex >= len(folders) { return "", errors.New("pasta não cadastrada") }
	files := folders[folderIndex].Files
	if fileIndex < 0 || fileIndex >= len(files) { return "", errors.New("MP3 não encontrado na pasta") }
	if files[fileIndex].Name != expectedName { return "", errors.New("a pasta mudou: atualize a lista de MP3") }
	return files[fileIndex].path, nil
}

func (a *App) nativeFolderHandler(w http.ResponseWriter, r *http.Request) {
	send(w, map[string]any{"folders": a.nativeConfiguredFolders()})
}
