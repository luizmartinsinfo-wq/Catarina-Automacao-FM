package main

import (
	"errors"
	"net/http"
	"os"
	"path/filepath"
	"strings"
)

// Select an existing media root. This route deliberately never creates or
// scans folders, registers files or assigns a TXT code.
func (a *App) manualMediaRoot(w http.ResponseWriter, r *http.Request) {
	var q struct {
		Path string `json:"path"`
	}
	if !decode(w, r, &q) {
		return
	}
	path := strings.TrimSpace(q.Path)
	if path == "" {
		fail(w, errors.New("escolha uma pasta raiz existente"), 400)
		return
	}
	absolute, err := filepath.Abs(path)
	if err != nil {
		fail(w, err, 400)
		return
	}
	info, err := os.Stat(absolute)
	if err != nil || !info.IsDir() {
		fail(w, errors.New("a pasta raiz precisa existir no computador; nenhuma pasta será criada"), 400)
		return
	}
	// Preserve readings from the previously chosen root before switching. A
	// missing Textos directory is never created merely by selecting a root.
	a.store.mu.Lock()
	previousReadings := readingDir(a.store)
	a.store.mu.Unlock()
	if pathKey(previousReadings) != pathKey(a.store.readingRoot) {
		if err := migrateLegacyReadings(previousReadings, a.store.readingRoot); err != nil {
			fail(w, err, 500)
			return
		}
	}
	if info, err := os.Stat(filepath.Join(absolute, "Textos")); err == nil && info.IsDir() {
		if err := migrateLegacyReadings(a.store.readingRoot, filepath.Join(absolute, "Textos")); err != nil {
			fail(w, err, 500)
			return
		}
	}
	if err := a.store.update(func(st *State) error {
		st.Settings.MediaRoot = absolute
		return nil
	}); err != nil {
		fail(w, err, 409)
		return
	}
	send(w, map[string]string{"path": absolute})
}
