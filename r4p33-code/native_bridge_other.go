//go:build !windows

package main

import (
	"errors"
	"net/http"
)

func (a *App) nativeAudioHandler(w http.ResponseWriter, r *http.Request) {
	fail(w, errors.New("pré-escuta WASAPI disponível apenas no Windows"), http.StatusNotImplemented)
}

func (a *App) nativeFolderHandler(w http.ResponseWriter, r *http.Request) {
	fail(w, errors.New("pastas WASAPI disponíveis apenas no Windows"), http.StatusNotImplemented)
}

func (a *App) nativeLegacyGradeHandler(w http.ResponseWriter, r *http.Request) {
	fail(w, errors.New("ensaio de grade WASAPI disponível apenas no Windows"), http.StatusNotImplemented)
}
