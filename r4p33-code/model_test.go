package main

import (
	"encoding/json"
	"os"
	"path/filepath"
	"reflect"
	"strings"
	"testing"
	"time"
)

func fixture(t *testing.T) (*Store, []Track) {
	t.Helper()
	s, e := openStore(t.TempDir())
	if e != nil {
		t.Fatal(e)
	}
	paths := []string{}
	for _, name := range []string{"Artista A - Música 1.wav", "Artista A - Música 2.wav", "Artista B - Música 3.wav"} {
		p := filepath.Join(s.dir, name)
		if e = writeTone(p, .1, 220); e != nil {
			t.Fatal(e)
		}
		paths = append(paths, p)
	}
	if _, e = s.addFiles(paths, "music", false); e != nil {
		t.Fatal(e)
	}
	// Fixtures are snapshots: failed updates may replace live state on rollback.
	return s, append([]Track{}, s.state.Tracks...)
}
func TestImportDeduplicatesAndKeepsOriginals(t *testing.T) {
	s, tr := fixture(t)
	b, e := os.ReadFile(tr[0].Path)
	if e != nil {
		t.Fatal(e)
	}
	n, e := s.addFiles([]string{tr[0].Path, tr[0].Path}, "commercial", true)
	if e != nil || n != 0 || len(s.state.Queue) != 2 || len(s.state.Tracks) != 3 {
		t.Fatalf("duplicate import: %d %v", n, e)
	}
	if s.state.Tracks[0].Artist != "Artista A" || s.state.Tracks[0].Title != "Música 1" {
		t.Fatal("filename parsing")
	}
	after, _ := os.ReadFile(tr[0].Path)
	if string(b) != string(after) {
		t.Fatal("original changed")
	}
}
func TestM3URelativeUnicodeAndMissing(t *testing.T) {
	s, tr := fixture(t)
	p := filepath.Join(s.dir, "programacao.m3u8")
	os.WriteFile(p, []byte("\ufeff#EXTM3U\n#EXTINF:1,Teste\n"+filepath.Base(tr[0].Path)+"\nhttps://invalid/stream.mp3\nnao-existe.mp3\n"), 0600)
	paths, missing, e := readM3U(p)
	if e != nil || missing != 2 || len(paths) != 1 || paths[0] != tr[0].Path {
		t.Fatalf("m3u %v %v %d", paths, e, missing)
	}
}
func TestScheduleQueuesInOrderOnceAndSurvivesRestart(t *testing.T) {
	s, tr := fixture(t)
	now := time.Date(2026, 10, 23, 8, 0, 5, 0, time.Local)
	sc := Schedule{ID: "bloco", Name: "Intervalo", At: "08:00", Days: []int{5}, From: "2026-10-20", Until: "2026-10-30", Enabled: true, TrackIDs: []string{tr[1].ID, tr[2].ID}}
	s.update(func(st *State) error {
		st.Queue = []Entry{{ID: uid(), TrackID: tr[0].ID}}
		st.Schedules = []Schedule{sc}
		return nil
	})
	n, e := s.due(now)
	if e != nil || n != 1 {
		t.Fatalf("schedule %d %v", n, e)
	}
	if s.state.Queue[0].TrackID != tr[1].ID || s.state.Queue[1].TrackID != tr[2].ID || s.state.Queue[2].TrackID != tr[0].ID {
		t.Fatal("wrong block order")
	}
	n, _ = s.due(now.Add(25 * time.Second))
	if n != 0 || len(s.state.Queue) != 3 {
		t.Fatal("duplicate block")
	}
	again, e := openStore(s.dir)
	if e != nil {
		t.Fatal(e)
	}
	n, _ = again.due(now.Add(30 * time.Second))
	if n != 0 || len(again.state.Queue) != 3 {
		t.Fatal("restart requeued block")
	}
	n, _ = again.due(now.AddDate(0, 0, 1))
	if n != 0 {
		t.Fatal("wrong weekday")
	}
}
func TestMissedSlotsNotReplayedAndValidityRespected(t *testing.T) {
	s, tr := fixture(t)
	now := time.Date(2026, 10, 23, 8, 1, 0, 0, time.Local)
	s.state.Schedules = []Schedule{{ID: "a", Name: "Passado", At: "08:00", Days: []int{5}, Enabled: true, TrackIDs: []string{tr[0].ID}}, {ID: "b", Name: "Futuro", At: "08:01", Days: []int{5}, From: "2026-10-24", Enabled: true, TrackIDs: []string{tr[0].ID}}}
	n, e := s.due(now)
	if e != nil || n != 0 || len(s.state.Queue) != 0 {
		t.Fatal("missed or not-yet-valid block played")
	}
}
func TestStrictArtistRepetitionAndMissingFiles(t *testing.T) {
	s, tr := fixture(t)
	now := time.Now()
	s.recent[tr[0].ID] = now
	c, ok := s.candidateLocked(now)
	if !ok || c.ID != tr[2].ID {
		t.Fatal("artist repetition not enforced")
	}
	os.Remove(tr[2].Path)
	if _, ok = s.candidateLocked(now); ok {
		t.Fatal("missing file or repeated artist selected")
	}
}
func TestFailedPersistenceRollsBackInMemory(t *testing.T) {
	s, _ := fixture(t)
	original := s.state.Settings
	os.Mkdir(filepath.Join(s.dir, "cadastro.json-block"), 0700)
	s.dir = filepath.Join(s.dir, "missing", "child")
	e := s.update(func(st *State) error { st.Settings.Crossfade = 7; return nil })
	if e == nil || !reflect.DeepEqual(s.state.Settings, original) {
		t.Fatal("failed save changed running state")
	}
}
func TestCorruptStateNeverSilentlyResets(t *testing.T) {
	dir := t.TempDir()
	os.WriteFile(filepath.Join(dir, "cadastro.json"), []byte("{broken"), 0600)
	if _, e := openStore(dir); e == nil {
		t.Fatal("corrupt state was accepted")
	}
}
func TestRestartReconstructsRecentPlays(t *testing.T) {
	s, tr := fixture(t)
	s.mu.Lock()
	e := s.eventLocked(Event{Action: "inicio", TrackID: tr[0].ID, Channel: "programa"})
	s.mu.Unlock()
	if e != nil {
		t.Fatal(e)
	}
	s2, e := openStore(s.dir)
	if e != nil || time.Since(s2.recent[tr[0].ID]) > time.Minute {
		t.Fatal("recent history lost", e)
	}
}
func TestCredentialsNotPartOfState(t *testing.T) {
	s, _ := fixture(t)
	b, _ := json.Marshal(s.state)
	if strings.Contains(string(b), "apiKey") || strings.Contains(string(b), "authorization") {
		t.Fatal("secret state field")
	}
}
