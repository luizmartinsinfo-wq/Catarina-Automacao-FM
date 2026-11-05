//go:build !windows

package main

import (
	"errors"
	"net/http"
)

func officialAudioRunning() bool { return false }
func officialAudioSnapshot() (bool, nativeProgramProgress) {
	return false, nativeProgramProgress{}
}

func (a *App) nativeProgramHandler(w http.ResponseWriter, r *http.Request) {
	fail(w, errors.New("PLAY oficial WASAPI disponível apenas no Windows"), http.StatusNotImplemented)
}
