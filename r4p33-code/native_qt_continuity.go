package main

import (
	"errors"
	"net/http"
	"strings"
	"time"
)

// Armed only for a specific Qt owner and a specific physical WASAPI session.
// The operator can close Qt without disarming: the Go motor must continue.
// Explicit browser handoff, another lease owner, STOP or session end disarm.
type qtContinuityState struct {
	Owner   string
	Session string
	Armed   bool
}

func (a *App) qtContinuityEnabled() bool {
	a.qtMu.Lock()
	defer a.qtMu.Unlock()
	return a.nativeShell && a.qtAuto.Armed
}

func (a *App) qtContinuitySession() string {
	a.qtMu.Lock()
	defer a.qtMu.Unlock()
	if !a.nativeShell || !a.qtAuto.Armed {
		return ""
	}
	return a.qtAuto.Session
}

func (a *App) disarmQtContinuity() {
	a.qtMu.Lock()
	a.qtAuto = qtContinuityState{}
	a.qtMu.Unlock()
}

// Caller holds Store.mu. This is also executed on explicit browser takeover.
func (a *App) disarmQtIfOwnerChanged(owner string) {
	a.qtMu.Lock()
	if a.qtAuto.Armed && a.qtAuto.Owner != owner {
		a.qtAuto = qtContinuityState{}
	}
	a.qtMu.Unlock()
}

// Caller holds Store.mu; lock order is always Store.mu then App.qtMu.
func (a *App) qtContinuityAllowedLocked(session string) bool {
	a.qtMu.Lock()
	defer a.qtMu.Unlock()
	return a.nativeShell && a.qtAuto.Armed && session != "" &&
		a.qtAuto.Session == session && a.qtAuto.Owner != "" &&
		a.store.lease == a.qtAuto.Owner
}

func (a *App) qtContinuityAllows(session string) bool {
	a.store.mu.Lock()
	defer a.store.mu.Unlock()
	return a.qtContinuityAllowedLocked(session)
}

func (a *App) canQtEnqueue(health automationHealthResult, session string, now time.Time) bool {
	a.store.mu.Lock()
	defer a.store.mu.Unlock()
	if !a.qtContinuityAllowedLocked(session) || !shouldQtEnqueueAt(health, &a.store.state, now) {
		return false
	}
	_, found := a.qtResolvedTrackAtLocked(a.store.state.Queue[0], qtProjectedPlayTime(now, health.RemainingSec))
	return found
}

func (a *App) qtContinuityHandler(w http.ResponseWriter, r *http.Request) {
	if !a.nativeShell {
		fail(w, errors.New("continuidade Qt disponivel somente no laboratorio nativo"), http.StatusConflict)
		return
	}
	if r.Method == http.MethodGet {
		send(w, map[string]any{"armed": a.qtContinuityEnabled()})
		return
	}
	if !a.requireLease(w, r) {
		return
	}
	var q struct {
		Action  string `json:"action"`
		Session string `json:"session"`
	}
	if !decode(w, r, &q) {
		return
	}
	owner := r.Header.Get("X-Playout-Owner")
	switch q.Action {
	case "disarm":
		a.qtMu.Lock()
		if a.qtAuto.Armed && a.qtAuto.Owner != owner {
			a.qtMu.Unlock()
			fail(w, errors.New("outra janela possui a continuidade"), http.StatusConflict)
			return
		}
		a.qtAuto = qtContinuityState{}
		a.qtMu.Unlock()
		send(w, map[string]any{"ok": true, "armed": false})
	case "arm":
		if !strings.HasPrefix(owner, "qt-catarina-") || q.Session == "" ||
			q.Session != officialQtSession() {
			fail(w, errors.New("o motor OFICIAL nao possui esta sessao WASAPI Qt ativa"), http.StatusConflict)
			return
		}
		a.store.mu.Lock()
		if a.store.lease != owner || time.Since(a.store.leaseAt) > 12*time.Second {
			a.store.mu.Unlock()
			fail(w, errors.New("controle Qt expirado durante ativacao"), http.StatusConflict)
			return
		}
		a.qtMu.Lock()
		a.qtAuto = qtContinuityState{Owner: owner, Session: q.Session, Armed: true}
		a.qtMu.Unlock()
		a.store.mu.Unlock()
		send(w, map[string]any{"ok": true, "armed": true})
	default:
		fail(w, errors.New("acao de continuidade desconhecida"), http.StatusBadRequest)
	}
}
