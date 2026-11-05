package main

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

func TestV25ReportsLoadedSourcesInsteadOfMisleadingZero(t *testing.T) {
	s, _ := fixture(t)
	grade := makeTXTFolder(t, s.dir, "GRADE", "SABADO", "22:00 HC, MUSICA\n22:30 HC, VHT\n")
	mapDir := makeTXTFolder(t, s.dir, "MAPA", "MAPA", "22:15 FARMACIA, VHT\n")
	if err := s.update(func(st *State) error {
		st.Settings.TextPlanEnabled = true
		st.Settings.TextPlanPath = grade
		st.Settings.MapPlanEnabled = true
		st.Settings.MapPlanPath = mapDir
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	now := time.Date(2026, 10, 24, 22, 10, 0, 0, time.Local)
	window := s.planWindow(now, 1)
	if len(window.Sources) != 2 || window.Sources[0].Source != "MAPA" || window.Sources[0].Total != 1 || window.Sources[1].Total != 2 || len(window.Blocks) != 2 {
		t.Fatalf("TXT summary must count all real saved slots and future slots separately: %+v", window)
	}
	if err := s.update(func(st *State) error {
		for _, b := range window.Blocks {
			st.Runs[b.ScheduleID+"/2026-10-24"] = true
		}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	window = s.planWindow(now, 1)
	if len(window.Blocks) != 0 || window.Sources[0].Total != 1 || window.Sources[1].Total != 2 {
		t.Fatal("already-loaded TXT blocks must remain visible as source diagnostics", window)
	}
}

func TestV25WatcherRefreshesUnplayedTXTAndCountsDown(t *testing.T) {
	a, _ := testApp(t)
	grade := makeTXTFolder(t, a.store.dir, "GRADE", "SABADO", "22:10 HC, VHT\n")
	if err := a.store.update(func(st *State) error {
		st.Settings.TextPlanEnabled = true
		st.Settings.TextPlanPath = grade
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	now := time.Date(2026, 10, 24, 22, 5, 0, 0, time.Local)
	first, err := a.store.scanTXT(now, false)
	if err != nil || !first.Checked || first.CheckCount != 1 {
		t.Fatal("initial scan failed", first, err)
	}
	loaded, err := a.store.feedTXT(now)
	if err != nil || loaded != 1 || len(a.store.state.Queue) != 2 {
		t.Fatal("initial TXT did not load", loaded, err)
	}
	old := a.store.state.Queue[0].PlanRevision
	if old == "" || a.store.state.Queue[0].PlanLength != 2 {
		t.Fatal("TXT rows must keep source revision and complete length", a.store.state.Queue)
	}
	if r, e := a.store.scanTXT(now.Add(2*time.Second), false); e != nil || r.Checked {
		t.Fatal("scan must honor five-second interval", r, e)
	}
	file := filepath.Join(grade, "SABADO.txt")
	if err := os.WriteFile(file, []byte("22:10 VHT, HC, MUSICA\n"), 0600); err != nil {
		t.Fatal(err)
	}
	watch, err := a.store.scanTXT(now.Add(6*time.Second), false)
	if err != nil || !watch.Checked || len(watch.Changed) == 0 || watch.Replaced != 1 {
		t.Fatal("Notepad change must be detected and unapplied queue slot replaced", watch, err)
	}
	queue := a.store.state.Queue
	if len(queue) != 3 || queue[0].TrackID != "@VINHETA" || queue[1].TrackID != "@HC" || queue[2].TrackID != "@MUSICA" || queue[0].PlanRevision == old {
		t.Fatal("saved TXT order was not reflected in unplayed queue", queue)
	}
	if watch.NextCheckAt == "" || watch.CheckedAt == "" {
		t.Fatal("watcher must report countdown fields", watch)
	}
}

func TestV25WatcherDoesNotDisturbPartiallyStartedTXT(t *testing.T) {
	s, _ := fixture(t)
	grade := makeTXTFolder(t, s.dir, "GRADE", "SABADO", "22:10 HC, MUSICA\n")
	if err := s.update(func(st *State) error {
		st.Settings.TextPlanEnabled = true
		st.Settings.TextPlanPath = grade
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	now := time.Date(2026, 10, 24, 22, 5, 0, 0, time.Local)
	_, _ = s.scanTXT(now, false)
	if n, e := s.feedTXT(now); e != nil || n != 1 {
		t.Fatal(n, e)
	}
	original := append([]Entry{}, s.state.Queue...)
	if err := s.update(func(st *State) error {
		st.ActivePlaybacks[original[0].ID] = PlaybackRecord{EntryID: original[0].ID}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(filepath.Join(grade, "SABADO.txt"), []byte("22:10 VHT\n"), 0600); err != nil {
		t.Fatal(err)
	}
	watch, err := s.scanTXT(now.Add(6*time.Second), false)
	if err != nil || watch.Replaced != 0 || len(s.state.Queue) != 2 || s.state.Queue[0].ID != original[0].ID {
		t.Fatal("on-air block was overwritten", watch, err, s.state.Queue)
	}
}

func TestV25WatcherPreservesManualReorderAndMissingFile(t *testing.T) {
	s, _ := fixture(t)
	grade := makeTXTFolder(t, s.dir, "GRADE", "SABADO", "22:10 HC, MUSICA\n")
	if err := s.update(func(st *State) error {
		st.Settings.TextPlanEnabled = true
		st.Settings.TextPlanPath = grade
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	now := time.Date(2026, 10, 24, 22, 5, 0, 0, time.Local)
	_, _ = s.scanTXT(now, false)
	if n, e := s.feedTXT(now); n != 1 || e != nil {
		t.Fatal(n, e)
	}
	first := s.state.Queue[0].ID
	if err := s.update(func(st *State) error { st.Queue[0], st.Queue[1] = st.Queue[1], st.Queue[0]; return nil }); err != nil {
		t.Fatal(err)
	}
	file := filepath.Join(grade, "SABADO.txt")
	if err := os.WriteFile(file, []byte("22:10 VHT, HC\n"), 0600); err != nil {
		t.Fatal(err)
	}
	w, e := s.scanTXT(now.Add(6*time.Second), false)
	if e != nil || w.Replaced != 0 || s.state.Queue[1].ID != first {
		t.Fatal("manual order should remain unchanged", w, e, s.state.Queue)
	}
	if err := os.Remove(file); err != nil {
		t.Fatal(err)
	}
	w, e = s.scanTXT(now.Add(12*time.Second), false)
	if e != nil || len(w.Changed) == 0 || len(s.state.Queue) != 2 {
		t.Fatal("missing TXT must not destroy queued audio", w, e, s.state.Queue)
	}
	if err := os.WriteFile(file, []byte("22:10 VHT, HC\n"), 0600); err != nil {
		t.Fatal(err)
	}
	w, e = s.scanTXT(now.Add(18*time.Second), false)
	if e != nil || len(w.Changed) == 0 || len(s.state.Queue) != 2 {
		t.Fatal("restored TXT must be detected", w, e, s.state.Queue)
	}
}

func TestV1134LateStartNeverReplaysAnyEarlierHour(t *testing.T) {
	s, _ := fixture(t)
	grade := makeTXTFolder(t, s.dir, "GRADE", "DOMINGO", "00:00 HC, MUSICA\n01:00 MUSICA\n")
	mapDir := makeTXTFolder(t, s.dir, "MAPA", "MAPA", "00:05 LOJA\n")
	if err := s.update(func(st *State) error {
		st.Settings.TextPlanEnabled = true
		st.Settings.TextPlanPath = grade
		st.Settings.MapPlanEnabled = true
		st.Settings.MapPlanPath = mapDir
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	now := time.Date(2026, 10, 25, 0, 9, 0, 0, time.Local)
	n, e := s.feedTXT(now)
	if e != nil || n != 1 || len(s.state.Queue) != 1 || !strings.HasPrefix(s.state.Queue[0].Source, "GRADE") || strings.HasPrefix(s.state.Queue[0].Source, "MAPA") {
		t.Fatal("late start must begin from the next chronological slot", n, e, s.state.Queue)
	}
	if !strings.Contains(s.state.Queue[0].Source, "01:00") {
		t.Fatal("old musical hour was incorrectly recovered", s.state.Queue)
	}
}

func TestV25ClearPlayedPreservesTXTMarkersAndAudit(t *testing.T) {
	a, _, owner := folderFixture(t)
	if err := a.store.update(func(st *State) error {
		st.Played = []PlaybackRecord{{EntryID: "old-audio", TrackID: "t", Status: "fim"}}
		st.Runs["txt-test/2026-10-25"] = true
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	r := request(t, a, "POST", "/api/played/clear", map[string]bool{}, "", owner, true)
	if r.Code != 200 || len(a.store.state.Played) != 0 || !a.store.state.Runs["txt-test/2026-10-25"] {
		t.Fatal("clear played must preserve the schedule run history", r.Code, r.Body.String(), a.store.state)
	}
}
