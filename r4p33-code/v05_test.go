package main

import (
	"encoding/json"
	"fmt"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

func pauseFixture(t *testing.T) (*App, []Track, string) {
	t.Helper()
	a, tr := testApp(t)
	owner := "pause-owner-123456789"
	request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true)
	a.store.update(func(st *State) error {
		st.Queue = []Entry{{ID: "pause-1", TrackID: "@PAUSA"}, {ID: "after", TrackID: tr[0].ID}}
		st.Settings.AutoFill = true
		return nil
	})
	return a, tr, owner
}
func TestPauseWaitsForBoundaryAndBlocksTakeUntilExplicitResume(t *testing.T) {
	a, tr, owner := pauseFixture(t)
	if r := request(t, a, "POST", "/api/take", map[string]bool{"onlyMusic": true}, "", owner, true); r.Code != 409 || len(a.store.state.Queue) != 2 || a.store.state.PauseHold {
		t.Fatal("PAUSA consumed during crossfade", r.Body.String())
	}
	r := request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
	if r.Code != 200 || !a.store.state.PauseHold || a.store.state.HoldEntry.ID != "pause-1" || len(a.store.state.Queue) != 1 {
		t.Fatal("PAUSA not latched", r.Body.String())
	}
	for i := 0; i < 3; i++ {
		r = request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
		if r.Code != 409 || !strings.Contains(r.Body.String(), `"hold":true`) || len(a.store.state.Queue) != 1 {
			t.Fatal("PAUSA bypassed", r.Body.String())
		}
	}
	if r = request(t, a, "POST", "/api/resume", map[string]bool{}, "", "another-window-12345678", true); r.Code != 409 || !a.store.state.PauseHold {
		t.Fatal("resume without lease")
	}
	if r = request(t, a, "POST", "/api/resume", map[string]bool{}, "", owner, true); r.Code != 200 || a.store.state.PauseHold || a.store.state.HoldEntry != nil {
		t.Fatal("resume failed", r.Body.String())
	}
	r = request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
	if r.Code != 200 || !strings.Contains(r.Body.String(), tr[0].ID) {
		t.Fatal("next audio unavailable", r.Body.String())
	}
}
func TestPauseSurvivesRestartAndScheduledHardBlockDoesNotReleaseIt(t *testing.T) {
	a, tr, owner := pauseFixture(t)
	request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
	now := time.Date(2026, 10, 24, 9, 0, 5, 0, time.Local)
	a.store.update(func(st *State) error {
		st.Schedules = []Schedule{{ID: "hard", Name: "Jornal", Enabled: true, HardStart: true, At: "09:00", Days: []int{6}, TrackIDs: []string{tr[1].ID}}}
		return nil
	})
	n, hard, e := a.store.dueWith(now, nil)
	if e != nil || n != 1 || !hard || !a.store.state.PauseHold {
		t.Fatal("schedule changed hold", n, hard, e)
	}
	en := a.store.state.Queue[0]
	if en.BlockID != "hard/2026-10-24" || en.BlockName != "Jornal" || en.ScheduledAt == "" {
		t.Fatal("block metadata missing", en)
	}
	if r := request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true); r.Code != 409 {
		t.Fatal("hard block bypassed PAUSA")
	}
	again, e := openStore(a.store.dir)
	if e != nil || !again.state.PauseHold || again.state.HoldEntry.ID != "pause-1" || len(again.state.Queue) != 2 {
		t.Fatal("hold lost", e)
	}
}
func TestPauseCanBeScheduledParsedReorderedAndIsNotAnAudio(t *testing.T) {
	a, tr, _ := pauseFixture(t)
	blocks, e := parseTextPlan("[SABADO]\n08:00 "+tr[0].Code+" PAUSA HC", "grade.txt", a.store.state.Tracks, nil)
	if e != nil || blocks[0].TrackIDs[1] != "@PAUSA" {
		t.Fatal("TXT PAUSA", e)
	}
	q := blocks[0]
	q.ID = ""
	r := request(t, a, "POST", "/api/schedule", map[string]any{"schedule": q}, "", "", true)
	if r.Code != 200 {
		t.Fatal("schedule PAUSA rejected", r.Body.String())
	}
	r = request(t, a, "POST", "/api/queue", map[string]any{"action": "reorder", "entryId": "pause-1"}, "", "", true)
	if r.Code != 200 || a.store.state.Queue[1].TrackID != "@PAUSA" {
		t.Fatal("marker reorder failed")
	}
	for _, action := range []string{"inicio", "fim", "pausa_grade"} {
		a.store.eventLocked(Event{Action: action, TrackID: "@PAUSA", EntryID: "pause-1", Channel: "programa"})
	}
	if len(a.store.state.Played) != 0 {
		t.Fatal("command counted as audio")
	}
	if !reservedCode("PAUSA") || validKind("pause") {
		t.Fatal("PAUSA treated as media kind")
	}
}
func TestPlayedKeepsLast50UniqueEntriesAndMetadataSnapshots(t *testing.T) {
	s, tr := fixture(t)
	for i := 0; i < 55; i++ {
		id := fmt.Sprintf("played-%02d", i)
		start := Event{Action: "inicio", Channel: "programa", TrackID: tr[0].ID, EntryID: id, Title: "Título original", Artist: "Artista original", Code: "ORIGINAL", Source: "Bloco da manhã", Duration: 180}
		if e := s.eventLocked(start); e != nil {
			t.Fatal(e)
		}
		if e := s.eventLocked(Event{Action: "fim", Channel: "programa", TrackID: tr[0].ID, EntryID: id, PlayedSeconds: 180}); e != nil {
			t.Fatal(e)
		}
	}
	if len(s.state.Played) != 50 || s.state.Played[0].EntryID != "played-05" || s.state.Played[49].EntryID != "played-54" || len(s.state.ActivePlaybacks) != 0 {
		t.Fatal("history retention failed")
	}
	s.eventLocked(Event{Action: "fim", Channel: "programa", TrackID: tr[0].ID, EntryID: "played-54"})
	s.update(func(st *State) error {
		st.Tracks[0].Title = "Novo título"
		st.Tracks[0].Artist = "Outro artista"
		return nil
	})
	again, e := openStore(s.dir)
	if e != nil {
		t.Fatal(e)
	}
	r := again.state.Played[49]
	if r.Title != "Título original" || r.Artist != "Artista original" || r.Code != "ORIGINAL" || r.Source != "Bloco da manhã" || r.PlayedSeconds != 180 || len(again.state.Played) != 50 {
		t.Fatal("snapshot lost", r)
	}
}
func TestPlayedRequiresStartAndIgnoresCueCartsAndManualPause(t *testing.T) {
	s, tr := fixture(t)
	for _, channel := range []string{"cart", "pre-escuta", "trilha"} {
		for _, action := range []string{"inicio", "fim"} {
			s.eventLocked(Event{Action: action, Channel: channel, TrackID: tr[0].ID, EntryID: channel})
		}
	}
	s.eventLocked(Event{Action: "erro", Channel: "programa", TrackID: tr[0].ID, EntryID: "never-started"})
	s.eventLocked(Event{Action: "inicio", Channel: "programa", TrackID: tr[0].ID, EntryID: "one"})
	s.eventLocked(Event{Action: "pausa", Channel: "programa", TrackID: tr[0].ID, EntryID: "one"})
	if len(s.state.Played) != 0 || len(s.state.ActivePlaybacks) != 1 {
		t.Fatal("false completed audio")
	}
	s.eventLocked(Event{Action: "interrompido", Channel: "programa", TrackID: tr[0].ID, EntryID: "one", PlayedSeconds: 1.5})
	if len(s.state.Played) != 1 || s.state.Played[0].Status != "interrompido" || s.state.Played[0].PlayedSeconds != 1.5 {
		t.Fatal("partial playback lost")
	}
}
func TestPlayedHandlesOverlappingRepeatedTracksByEntryIdentity(t *testing.T) {
	s, tr := fixture(t)
	for _, id := range []string{"a", "b"} {
		s.eventLocked(Event{Action: "inicio", Channel: "programa", TrackID: tr[0].ID, EntryID: id})
	}
	s.eventLocked(Event{Action: "transicao", Channel: "programa", TrackID: tr[0].ID, EntryID: "a"})
	if len(s.state.ActivePlaybacks) != 1 || s.state.Played[0].EntryID != "a" || s.state.ActivePlaybacks["b"].EntryID != "b" {
		t.Fatal("overlap mixed up")
	}

	s.eventLocked(Event{Action: "fim", Channel: "programa", TrackID: tr[0].ID, EntryID: "b"})
	s.eventLocked(Event{Action: "inicio", Channel: "programa", TrackID: tr[0].ID, EntryID: "c"})
	s.eventLocked(Event{Action: "inicio", Channel: "programa", TrackID: tr[0].ID, EntryID: "d"})
	s.eventLocked(Event{Action: "fim", Channel: "programa", TrackID: tr[0].ID, EntryID: "d"})
	s.eventLocked(Event{Action: "transicao", Channel: "programa", TrackID: tr[0].ID, EntryID: "c"})
	if s.state.Played[2].EntryID != "c" || s.state.Played[3].EntryID != "d" {
		t.Fatal("archive order follows end instead of start")
	}
}
func TestPlayedRecoveryDoesNotClaimAnUnconfirmedEnd(t *testing.T) {
	s, tr := fixture(t)
	s.eventLocked(Event{Action: "inicio", Channel: "programa", TrackID: tr[0].ID, EntryID: "open"})
	again, e := openStore(s.dir)
	if e != nil || len(again.state.Played) != 1 || again.state.Played[0].Status != "sem-fim" || again.state.Played[0].FinishedAt != "" || len(again.state.ActivePlaybacks) != 0 {
		t.Fatal("restart claimed full playback", e)
	}
}
func TestPlayedMigratesLegacyLogsOnce(t *testing.T) {
	s, tr := fixture(t)
	s.eventLocked(Event{Action: "inicio", Channel: "programa", TrackID: tr[0].ID})
	s.eventLocked(Event{Action: "fim", Channel: "programa", TrackID: tr[0].ID})
	path := filepath.Join(s.dir, "cadastro.json")
	b, _ := os.ReadFile(path)
	var data map[string]any
	json.Unmarshal(b, &data)
	delete(data, "played")
	delete(data, "activePlaybacks")
	b, _ = json.Marshal(data)
	os.WriteFile(path, b, 0600)
	again, e := openStore(s.dir)
	if e != nil || len(again.state.Played) != 1 || again.state.Played[0].Title != tr[0].Title {
		t.Fatal("legacy migration", e)
	}
	again, e = openStore(s.dir)
	if e != nil || len(again.state.Played) != 1 {
		t.Fatal("migration duplicated", e)
	}
}
func TestDurationBatchPreservesEditedMetadataAndRejectsInvalidBatchAtomically(t *testing.T) {
	a, tr := testApp(t)
	r := request(t, a, "POST", "/api/durations", map[string]any{"items": []map[string]any{{"id": tr[0].ID, "duration": 123.45}}}, "", "", true)
	if r.Code != 200 || a.store.state.Tracks[0].Duration != 123.45 || a.store.state.Tracks[0].Title != tr[0].Title || a.store.state.Tracks[0].Code != tr[0].Code {
		t.Fatal("metadata changed", r.Body.String())
	}
	r = request(t, a, "POST", "/api/durations", map[string]any{"items": []map[string]any{{"id": tr[0].ID, "duration": 10}, {"id": tr[1].ID, "duration": -1}}}, "", "", true)
	if r.Code != 400 || a.store.state.Tracks[0].Duration != 123.45 {
		t.Fatal("partial invalid save", r.Body.String())
	}
}
func TestUpcomingRespectsDatesWeekdaysAndExecutedRuns(t *testing.T) {
	now := time.Date(2026, 10, 24, 8, 0, 20, 0, time.FixedZone("BRT", -3*3600))
	q := Schedule{ID: "s", Enabled: true, At: "08:00", Days: []int{6}}
	at, ok := nextOccurrence(q, map[string]bool{}, now)
	if !ok || at.Day() != 24 || at.Hour() != 8 || at.Location() != now.Location() {
		t.Fatal("current minute not due", at)
	}
	at, ok = nextOccurrence(q, map[string]bool{"s/2026-10-24": true}, now)
	if !ok || at.Day() != 31 {
		t.Fatal("executed run included", at)
	}
	q.From = "2026-11-06"
	at, ok = nextOccurrence(q, nil, now)
	if !ok || at.Day() != 7 || at.Month() != 11 {
		t.Fatal("future validity ignored", at)
	}
	q.Until = "2026-11-06"
	if _, ok = nextOccurrence(q, nil, now); ok {
		t.Fatal("expired schedule included")
	}
}
func TestUpcomingCombinesTextTomorrowAndManualSchedule(t *testing.T) {
	s, tr := fixture(t)
	dir := filepath.Join(s.dir, "grades")
	os.Mkdir(dir, 0700)
	os.WriteFile(filepath.Join(dir, "DOMINGO.txt"), []byte("08:00 "+tr[0].Code+" PAUSA"), 0600)
	now := time.Date(2026, 10, 24, 9, 0, 0, 0, time.Local)
	s.update(func(st *State) error {
		st.Settings.TextPlanEnabled = true
		st.Settings.TextPlanPath = dir
		st.Schedules = []Schedule{{ID: "manual", Name: "Domingo 10h", Enabled: true, At: "10:00", Days: []int{0}, TrackIDs: []string{tr[1].ID}}}
		return nil
	})
	next, warning := s.nextUpcoming(now)
	if next == nil || next.Source != "TXT" || next.At.Day() != 25 || next.At.Hour() != 8 || warning == "" {
		t.Fatal("tomorrow TXT not found with missing today", next, warning)
	}
}
