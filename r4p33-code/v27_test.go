package main

import (
	"encoding/json"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

func TestV27ReadingTXTIsSavedAndOpenedWithoutAudio(t *testing.T) {
	a, tracks := testApp(t)
	owner := "catarina-reading-operator"
	if r := request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	r := request(t, a, "POST", "/api/reading", map[string]string{"code": "BOMDIA_87", "title": "Abertura Bom Dia 87", "text": "Bom dia, São João do Sul!"}, "", owner, true)
	if r.Code != 200 {
		t.Fatal(r.Code, r.Body.String())
	}
	path := filepath.Join(readingDir(a.store), "BOMDIA_87.txt")
	if content, e := os.ReadFile(path); e != nil || !strings.Contains(string(content), "Bom dia") {
		t.Fatal("TXT not created", e)
	}
	ref := referenceForTXTCode(&a.store.state, "BOMDIA_87")
	if ref != readingPrefix+"BOMDIA_87" {
		t.Fatal("TXT GRADE cannot resolve reading code", ref)
	}
	if err := a.store.update(func(st *State) error {
		st.Queue = []Entry{{ID: "reader-1", TrackID: ref, BlockID: "txt-0900", BlockKind: "musical", Source: "GRADE TXT · 09:00"}, {ID: "next-audio", TrackID: tracks[0].ID, BlockID: "txt-0900", BlockKind: "musical"}}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	if r := request(t, a, "POST", "/api/take", map[string]bool{"onlyMusic": true}, "", owner, true); r.Code != 409 || len(a.store.state.Queue) != 2 {
		t.Fatal("reading prematurely consumed in music crossfade")
	}
	if err := os.WriteFile(path, []byte("Texto alterado no Bloco de Notas\nSegunda linha\n"), 0600); err != nil {
		t.Fatal(err)
	}
	r = request(t, a, "POST", "/api/take", map[string]bool{"onlyMusic": false}, "", owner, true)
	if r.Code != 200 {
		t.Fatal(r.Code, r.Body.String())
	}
	var response struct {
		Entry Entry `json:"entry"`
		Track Track `json:"track"`
	}
	if json.Unmarshal(r.Body.Bytes(), &response) != nil || response.Track.Kind != "reading" || !strings.Contains(response.Track.ReadingText, "Texto alterado") || response.Entry.ID != "reader-1" {
		t.Fatal(r.Body.String())
	}
	if !a.store.state.PauseHold || a.store.state.HoldEntry == nil || len(a.store.state.Queue) != 1 || a.store.state.Queue[0].BlockID != "txt-0900" {
		t.Fatal("reading did not hold subsequent audio in original block")
	}
	if r = request(t, a, "POST", "/api/take", map[string]bool{"onlyMusic": false}, "", owner, true); r.Code != 409 {
		t.Fatal("next audio advanced before presenter concluded")
	}
	if r = request(t, a, "POST", "/api/resume", map[string]any{}, "", owner, true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	if a.store.state.PauseHold || a.store.state.HoldEntry != nil {
		t.Fatal("reading hold not released")
	}
	r = request(t, a, "POST", "/api/take", map[string]bool{"onlyMusic": false}, "", owner, true)
	if r.Code != 200 || !strings.Contains(r.Body.String(), "next-audio") {
		t.Fatal("next audio did not continue", r.Code, r.Body.String())
	}
}

func TestV27ExternalReadingFilesAppearOnNextScanAndInTXT(t *testing.T) {
	s, _ := fixture(t)
	file := filepath.Join(readingDir(s), "MINUTO_PET.txt")
	if err := os.WriteFile(file, []byte("Hoje no Minuto Pet, cuide da água fresca."), 0600); err != nil {
		t.Fatal(err)
	}
	changed, err := s.syncReadings(time.Now(), true)
	if err != nil || !changed || referenceForTXTCode(&s.state, "MINUTO_PET") != readingPrefix+"MINUTO_PET" {
		t.Fatal("external file not registered", changed, err)
	}
	grade := makeTXTFolder(t, s.dir, "GRADE", "SABADO", "09:00 HC, MINUTO_PET, MUSICA\n")
	if err := s.update(func(st *State) error {
		st.Settings.TextPlanEnabled = true
		st.Settings.TextPlanPath = grade
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	view := s.planWindow(time.Date(2026, 10, 24, 8, 59, 0, 0, time.Local), 1)
	if len(view.Blocks) != 1 || view.Blocks[0].TrackIDs[1] != readingPrefix+"MINUTO_PET" {
		t.Fatal("reading missing from GRADE expansion", view.Blocks)
	}
	if n, err := s.feedTXT(time.Date(2026, 10, 24, 8, 59, 0, 0, time.Local)); err != nil || n != 1 {
		t.Fatal(n, err)
	}
	if len(s.state.Queue) != 3 || s.state.Queue[1].TrackID != readingPrefix+"MINUTO_PET" || s.state.Queue[0].BlockID != s.state.Queue[1].BlockID || s.state.Queue[1].BlockID != s.state.Queue[2].BlockID {
		t.Fatal("reading split its TXT block", s.state.Queue)
	}
	reloaded, err := openStore(s.dir)
	if err != nil || referenceForTXTCode(&reloaded.state, "MINUTO_PET") != readingPrefix+"MINUTO_PET" {
		t.Fatal("reading lost after restart", err)
	}
}

func TestV27ReadingCodeCannotShadowExistingAudio(t *testing.T) {
	a, tracks := testApp(t)
	owner := "reading-editor-owner"
	request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true)
	r := request(t, a, "POST", "/api/reading", map[string]string{"code": tracks[0].Code, "title": "Duplicado", "text": "Texto"}, "", owner, true)
	if r.Code != 400 {
		t.Fatal("reading shadowed existing audio code", r.Code)
	}
}
