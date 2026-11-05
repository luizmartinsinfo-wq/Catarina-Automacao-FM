package main

import (
	"errors"
	"net/http"
	"strings"
	"time"
)

// A queued PAUSA stops future playout, not the final seconds of the track
// already on air. Apply the existing PauseHold/HoldEntry contract atomically;
// the physical mixer is never paused or stopped by this grade command.
func markQtGradePause(st *State, entryID string) error {
	if st.PauseHold || entryID == "" || len(st.Queue) == 0 ||
		st.Queue[0].ID != entryID || st.Queue[0].TrackID != "@PAUSA" {
		return errors.New("PAUSA mudou ou ja foi executada; grade preservada")
	}
	entry := st.Queue[0]
	st.Queue = st.Queue[1:]
	st.PauseHold = true
	st.HoldEntry = &entry
	return nil
}

func shouldQtHoldAtEnd(health automationHealthResult, st *State, now time.Time) bool {
	return qtSafeHoldWindow(health, st, now) &&
		health.NextCandidate.Status == "comando_pausa" && st.Queue[0].TrackID == "@PAUSA"
}

// Common timing/scheduler guard for non-audio commands requiring a human
// acknowledgement. Both PAUSA and live reading retain their own entry type.
func qtSafeHoldWindow(health automationHealthResult, st *State, now time.Time) bool {
	if !health.AudioPlaying || health.AudioPaused || health.Looping || health.CurrentEntry == "" ||
		health.PreparedEntry != "" || health.UpcomingClock != nil ||
		health.RemainingSec < 0 || health.RemainingSec > 8 ||
		st.PauseHold || len(st.Queue) == 0 || st.Queue[0].ID != health.NextCandidate.EntryID ||
		st.Queue[0].TrackID != health.NextCandidate.TrackID ||
		health.schedulerFingerprint != schedulerFingerprint(st) {
		return false
	}
	if st.Queue[0].ScheduledAt != "" {
		at, err := time.Parse(time.RFC3339, st.Queue[0].ScheduledAt)
		if err != nil || at.After(now) {
			return false
		}
	}
	return true
}

func (a *App) holdQtGradeAtEnd(health automationHealthResult, session string, now time.Time) error {
	return a.store.update(func(st *State) error {
		if !a.qtContinuityAllowedLocked(session) || !shouldQtHoldAtEnd(health, st, now) {
			return errors.New("PAUSA Qt perdeu controle ou mudou horario; comando mantido")
		}
		return markQtGradePause(st, health.NextCandidate.EntryID)
	})
}

// Explicit idle command for a PAUSA found at the beginning of the grade.
// A Qt operator owns the local lease, and a running mixer must not be altered.
func (a *App) qtGradePauseHandler(w http.ResponseWriter, r *http.Request) {
	if !a.nativeShell {
		fail(w, errors.New("PAUSA Qt somente no laboratorio nativo"), http.StatusConflict)
		return
	}
	if !a.requireLease(w, r) {
		return
	}
	owner := r.Header.Get("X-Playout-Owner")
	if !strings.HasPrefix(owner, "qt-catarina-") || officialAudioRunning() {
		fail(w, errors.New("PAUSA Qt exige janela nativa com audio oficial parado"), http.StatusConflict)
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
			return errors.New("controle Qt mudou")
		}
		return markQtGradePause(st, q.ExpectedEntryID)
	})
	if err != nil {
		fail(w, err, http.StatusConflict)
		return
	}
	send(w, map[string]any{"ok": true, "hold": true, "entryId": q.ExpectedEntryID})
}
