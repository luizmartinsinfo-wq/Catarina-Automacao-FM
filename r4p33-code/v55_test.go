package main

import (
	"encoding/json"
	"os"
	"path/filepath"
	"testing"
	"time"
)

func TestV55StartupFollowsClockNotOldTXT(t *testing.T) {
	s, _ := fixture(t)
	now := time.Date(2026, 10, 28, 14, 10, 0, 0, time.Local)
	entry := func(id, at, source string) Entry {
		return Entry{ID: id, TrackID: "@HC", Source: source, ScheduledAt: at}
	}
	_ = s.update(func(st *State) error {
		st.Queue = []Entry{
			entry("old", now.Add(-75*time.Minute).Format(time.RFC3339), "GRADE TXT · 12:55"),
			entry("manual", "", "Adicionado pelo locutor"),
			entry("current", now.Add(-10*time.Minute).Format(time.RFC3339), "MAPA TXT · 14:00"),
			entry("future", now.Add(50*time.Minute).Format(time.RFC3339), "GRADE TXT · 15:00"),
		}
		return nil
	})
	n, err := s.alignStartupQueue(now)
	// R2: 14:00 is only 10 minutes behind, much nearer than 15:00.
	// Ignore the block from 12:55, but keep the manually added item.
	if err != nil || n != 1 || len(s.state.Queue) != 3 || s.state.Queue[0].ID != "manual" || s.state.Queue[1].ID != "current" || s.state.Queue[2].ID != "future" {
		t.Fatalf("alinhamento da grade: removidos=%d err=%v fila=%+v", n, err, s.state.Queue)
	}
}

func TestV55CartResumeSkipsPauseAndOpeningJingles(t *testing.T) {
	a, _ := testApp(t)
	owner := "cart-playout-test-123456789"
	if r := request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	if err := a.store.update(func(st *State) error {
		st.PauseHold = true
		st.HoldEntry = &Entry{ID: "held", TrackID: "@PAUSA"}
		st.Queue = []Entry{{ID: "skip-pause", TrackID: "@PAUSA"}, {ID: "skip-jingle", TrackID: "@VINHETA"}, {ID: "play-next", TrackID: "@HC"}}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	r := request(t, a, "POST", "/api/resume-cart", map[string]any{}, "", owner, true)
	var payload struct {
		Skipped int `json:"skipped"`
	}
	_ = json.Unmarshal(r.Body.Bytes(), &payload)
	if r.Code != 200 || payload.Skipped != 2 || a.store.state.PauseHold || a.store.state.HoldEntry != nil || len(a.store.state.Queue) != 1 || a.store.state.Queue[0].ID != "play-next" {
		t.Fatalf("retomada por disparo: status=%d resultado=%s fila=%+v", r.Code, r.Body.String(), a.store.state.Queue)
	}
}

func TestV55FourthOutputAndFolderGroup(t *testing.T) {
	a, _ := testApp(t)
	if a.store.state.Settings.AuxVolume != .8 {
		t.Fatal("nova saída AUX deve herdar volume padrão 80%")
	}
	settings := a.store.state.Settings
	settings.AuxDevice = "saida-usb-4"
	settings.AuxVolume = .45
	r := request(t, a, "POST", "/api/settings", settings, "", "", true)
	if r.Code != 200 || a.store.state.Settings.AuxVolume != .45 || a.store.state.Settings.AuxDevice != "saida-usb-4" {
		t.Fatal("a 4ª saída não foi salva", r.Body.String())
	}
	path := filepath.Join(t.TempDir(), "vinhetas")
	if err := os.MkdirAll(path, 0700); err != nil {
		t.Fatal(err)
	}
	r = request(t, a, "POST", "/api/files/root", map[string]any{"path": path, "name": "Vinhetas", "kind": "jingle", "group": "jingles", "showInStudio": true}, "", "", true)
	if r.Code != 200 || len(a.store.state.Roots) == 0 || a.store.state.Roots[0].Group != "jingles" {
		t.Fatal("grupo da pasta não foi salvo", r.Body.String())
	}
}
