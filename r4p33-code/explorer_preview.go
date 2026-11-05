package main

import (
	"errors"
	"net/http"
	"os"
	"path/filepath"
	"strings"
)

// Let the signed-in local browser decode the exact length of an audio file
// without importing it into the catalogue. Supports HTTP range requests.
func (a *App) previewExplorerAudio(w http.ResponseWriter, r *http.Request) {
	path := r.URL.Query().Get("path")
	if path == "" || len(path) > 4096 || strings.ContainsRune(path, 0) || !supported(path) {
		fail(w, errors.New("arquivo de áudio inválido"), http.StatusBadRequest)
		return
	}
	abs, err := filepath.Abs(path)
	if err != nil {
		fail(w, errors.New("caminho de áudio inválido"), http.StatusBadRequest)
		return
	}
	f, err := os.Open(abs)
	if err != nil {
		http.NotFound(w, r)
		return
	}
	defer f.Close()
	info, err := f.Stat()
	if err != nil || !info.Mode().IsRegular() {
		http.NotFound(w, r)
		return
	}
	w.Header().Set("Content-Disposition", "inline")
	http.ServeContent(w, r, filepath.Base(abs), info.ModTime(), f)
}
