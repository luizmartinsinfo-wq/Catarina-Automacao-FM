package main

import (
	"errors"
	"net/http"
	"strings"
	"time"
)

// The live TXT is always read through the existing validated reading loader.
// A reading with a backing track still requires the full studio mixer.
func (a *App) qtReadingTrackLocked(entry Entry) (Track, error) {
	if !strings.HasPrefix(entry.TrackID, readingPrefix) {
		return Track{}, errors.New("entrada nao e leitura manual")
	}
	track, err := a.store.loadReading(&a.store.state, readingCode(entry.TrackID))
	if err != nil {
		return Track{}, err
	}
	if track.Kind != "reading" || track.ReadingText == "" ||
		(track.BedID != "" && track.BedID != "none") {
		return Track{}, errors.New("leitura Qt necessita TXT valido e sem trilha de fundo")
	}
	return track, nil
}

// Caller holds Store.mu (usually inside Store.update). This never starts or
// stops WASAPI: it uses the existing live-reading HoldEntry contract.
func (a *App) markQtGradeReading(st *State, expectedID string) error {
	if st.PauseHold || expectedID == "" || len(st.Queue) == 0 ||
		st.Queue[0].ID != expectedID || !strings.HasPrefix(st.Queue[0].TrackID, readingPrefix) {
		return errors.New("leitura mudou ou ja foi iniciada; grade preservada")
	}
	entry := st.Queue[0]
	if _, err := a.qtReadingTrackLocked(entry); err != nil {
		return err
	}
	st.Queue = st.Queue[1:]
	st.PauseHold = true
	st.HoldEntry = &entry
	return nil
}

func shouldQtHoldReadingAtEnd(health automationHealthResult, st *State, now time.Time) bool {
	return qtSafeHoldWindow(health, st, now) &&
		health.NextCandidate.Status == "requer_resolucao_do_motor" &&
		strings.HasPrefix(st.Queue[0].TrackID, readingPrefix)
}

func (a *App) holdQtReadingAtEnd(health automationHealthResult, session string, now time.Time) error {
	return a.store.update(func(st *State) error {
		if !a.qtContinuityAllowedLocked(session) || !shouldQtHoldReadingAtEnd(health, st, now) {
			return errors.New("leitura Qt perdeu controle ou mudou horario; comando preservado")
		}
		return a.markQtGradeReading(st, health.NextCandidate.EntryID)
	})
}

func (a *App) qtReadingOwner(w http.ResponseWriter, r *http.Request) (string, bool) {
	if !a.nativeShell {
		fail(w, errors.New("leitura Qt apenas no laboratorio"), http.StatusConflict)
		return "", false
	}
	if !a.requireLease(w, r) {
		return "", false
	}
	owner := r.Header.Get("X-Playout-Owner")
	if !strings.HasPrefix(owner, "qt-catarina-") {
		fail(w, errors.New("leitura manual exige controle Qt"), http.StatusConflict)
		return "", false
	}
	return owner, true
}

func (a *App) qtGradeReadingHandler(w http.ResponseWriter, r *http.Request) {
	owner, ok := a.qtReadingOwner(w, r)
	if !ok {
		return
	}
	if officialAudioRunning() {
		fail(w, errors.New("aguarde terminar o audio antes de abrir leitura manual"), http.StatusConflict)
		return
	}
	var q struct {
		ExpectedEntryID string `json:"expectedEntryId"`
	}
	if !decode(w, r, &q) {
		return
	}
	err := a.store.update(func(st *State) error {
		if a.store.lease != owner {
			return errors.New("controle da leitura Qt mudou")
		}
		return a.markQtGradeReading(st, q.ExpectedEntryID)
	})
	if err != nil {
		fail(w, err, http.StatusConflict)
		return
	}
	send(w, map[string]any{"ok": true, "held": true, "entryId": q.ExpectedEntryID})
}

// GET reads the current TXT only after the reading is securely held. It never
// exposes arbitrary paths or allows the frontend to choose another file.
func (a *App) qtHeldReadingHandler(w http.ResponseWriter, r *http.Request) {
	owner, ok := a.qtReadingOwner(w, r)
	if !ok {
		return
	}
	a.store.mu.Lock()
	defer a.store.mu.Unlock()
	st := &a.store.state
	if a.store.lease != owner || !st.PauseHold || st.HoldEntry == nil ||
		!strings.HasPrefix(st.HoldEntry.TrackID, readingPrefix) {
		fail(w, errors.New("nao existe leitura manual sob controle Qt"), http.StatusConflict)
		return
	}
	track, err := a.qtReadingTrackLocked(*st.HoldEntry)
	if err != nil {
		fail(w, err, http.StatusConflict)
		return
	}
	send(w, map[string]any{"held": true, "entryId": st.HoldEntry.ID,
		"title": track.Title, "text": track.ReadingText})
}

func (a *App) qtFinishReadingHandler(w http.ResponseWriter, r *http.Request) {
	owner, ok := a.qtReadingOwner(w, r)
	if !ok {
		return
	}
	if officialAudioRunning() {
		fail(w, errors.New("aguarde o fim do audio antes de concluir leitura"), http.StatusConflict)
		return
	}
	var q struct {
		ExpectedEntryID string `json:"expectedEntryId"`
	}
	if !decode(w, r, &q) {
		return
	}
	err := a.store.update(func(st *State) error {
		if a.store.lease != owner || !st.PauseHold || st.HoldEntry == nil ||
			st.HoldEntry.ID != q.ExpectedEntryID ||
			!strings.HasPrefix(st.HoldEntry.TrackID, readingPrefix) {
			return errors.New("leitura alterada; nenhuma PAUSA foi liberada")
		}
		st.PauseHold = false
		st.HoldEntry = nil
		return nil
	})
	if err != nil {
		fail(w, err, http.StatusConflict)
		return
	}
	send(w, map[string]any{"ok": true, "resumed": true})
}
