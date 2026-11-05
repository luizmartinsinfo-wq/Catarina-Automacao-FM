package main

import (
	"context"
	"encoding/json"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

func TestCodesAreUniqueEditableAndStableAcrossRestart(t *testing.T) {
	s, tr := fixture(t)
	if tr[0].Code != "M0001" || tr[1].Code != "M0002" {
		t.Fatal("automatic codes missing", tr)
	}
	s.update(func(st *State) error { st.Tracks[0].Code = "043"; return nil })
	again, e := openStore(s.dir)
	if e != nil || again.state.Tracks[0].Code != "043" || again.state.Tracks[0].ID != tr[0].ID {
		t.Fatal("code or internal ID changed", e)
	}
}
func TestCodeCollisionAndReservedNamesLeaveOriginalIntact(t *testing.T) {
	a, tr := testApp(t)
	for _, code := range []string{tr[1].Code, "HC", "MUSICA", "VINHETA", "bad code"} {
		r := request(t, a, "POST", "/api/track", map[string]any{"id": tr[0].ID, "title": tr[0].Title, "artist": tr[0].Artist, "kind": "music", "code": code}, "", "", true)
		if r.Code != 400 || a.store.state.Tracks[0].Code != tr[0].Code {
			t.Fatal("bad code accepted", code, r.Body.String())
		}
	}
}
func TestLegacyLibraryGetsCodesWithoutChangingQueue(t *testing.T) {
	s, tr := fixture(t)
	s.update(func(st *State) error { st.Queue = []Entry{{ID: "entry", TrackID: tr[1].ID}}; return nil })
	path := filepath.Join(s.dir, "cadastro.json")
	b, _ := os.ReadFile(path)
	var data map[string]any
	json.Unmarshal(b, &data)
	for _, v := range data["tracks"].([]any) {
		delete(v.(map[string]any), "code")
	}
	delete(data, "auto")
	b, _ = json.Marshal(data)
	os.WriteFile(path, b, 0600)
	again, e := openStore(s.dir)
	if e != nil || again.state.Tracks[0].Code == "" || again.state.Queue[0].TrackID != tr[1].ID {
		t.Fatal("legacy migration failed", e)
	}
}
func rotationFixture(t *testing.T) (*App, []Track) {
	a, tr := testApp(t)
	paths := []string{}
	for _, name := range []string{"vinheta1.wav", "vinheta2.wav"} {
		p := filepath.Join(a.store.dir, name)
		writeTone(p, .1, 440)
		paths = append(paths, p)
	}
	a.store.addFiles(paths, "jingle", false)
	a.store.update(func(st *State) error {
		st.Settings.AutoFill = true
		st.Settings.AutoInterleave = true
		st.Settings.RepeatMinutes = 0
		return nil
	})
	return a, tr
}
func TestGradePreselectsAlternatingMusicAndJingleBeforePlayback(t *testing.T) {
	a, _ := rotationFixture(t)
	owner := "rotation-owner-123456789"
	request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true)
	// The old independent AutoFill was removed: only explicit GRADE entries
	// may play, and all six choices must already exist before the first PLAY.
	if err := a.store.update(func(st *State) error {
		for i := 0; i < 6; i++ {
			ref := "@MUSICA"
			if i%2 == 1 {
				ref = "@VINHETA"
			}
			st.Queue = append(st.Queue, Entry{ID: "grade-" + string(rune('a'+i)), TrackID: ref, Source: "GRADE TXT"})
		}
		preselectQueuedAudio(st, time.Now())
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	for _, entry := range a.store.state.Queue {
		if entry.SelectedTrackID == "" {
			t.Fatalf("grade deixou seleção tardia: %+v", entry)
		}
	}
	for i := 0; i < 6; i++ {
		r := request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
		if r.Code != 200 {
			t.Fatal(r.Body.String())
		}
		var result struct {
			Track Track `json:"track"`
		}
		json.Unmarshal(r.Body.Bytes(), &result)
		expected := "music"
		if i%2 == 1 {
			expected = "jingle"
		}
		if result.Track.Kind != expected {
			t.Fatal("wrong alternation", i, result.Track.Kind)
		}
	}
	again, e := openStore(a.store.dir)
	if e != nil || len(again.state.Queue) != 0 {
		t.Fatal("grade consumed changed after restart", e)
	}
}
func TestGradeDoesNotReplaceMissingJingleWithAnotherSong(t *testing.T) {
	a, _ := testApp(t)
	a.store.update(func(st *State) error {
		st.Settings.AutoFill = true
		st.Queue = []Entry{{ID: "music", TrackID: "@MUSICA"}, {ID: "jingle", TrackID: "@VINHETA"}}
		preselectQueuedAudio(st, time.Now())
		return nil
	})
	owner := "missing-jingle-owner-12345"
	request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true)
	first := request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
	if first.Code != 200 || !strings.Contains(first.Body.String(), `"kind":"music"`) {
		t.Fatal("música da grade não tocou", first.Body.String())
	}
	r := request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
	if r.Code != 200 || !strings.Contains(r.Body.String(), `"kind":"missing"`) || len(a.store.state.Queue) != 0 {
		t.Fatal("vinheta ausente virou outra música", r.Body.String())
	}
}
func TestTextPlanUnderstandsWeekdaysCodesCommandsAndHardStart(t *testing.T) {
	s, tr := fixture(t)
	text := "[SABADO]\n08:00 HC " + tr[0].Code + " VINHETA\n!09:00 MUSICA VINHETA\n[DOMINGO]\n8:30 " + tr[1].Code
	blocks, e := parseTextPlan(text, "grade.txt", s.state.Tracks, nil)
	if e != nil || len(blocks) != 3 {
		t.Fatal(e)
	}
	if blocks[0].Days[0] != 6 || blocks[0].TrackIDs[0] != "@HC" || blocks[0].TrackIDs[1] != tr[0].ID || !blocks[1].HardStart || blocks[2].At != "08:30" {
		t.Fatal("wrong text interpretation", blocks)
	}
}
func TestTextPlanRejectsInvalidTimeDuplicateAndEncoding(t *testing.T) {
	s, tr := fixture(t)
	for _, text := range []string{"[SABADO]\n24:01 HC", "[SABADO]\n08:00 HC\n08:00 " + tr[0].Code, string([]byte{255, 254, 13, 0})} {
		if _, e := parseTextPlan(text, "grade.txt", s.state.Tracks, nil); e == nil {
			t.Fatal("invalid text accepted", text)
		}
	}
}
func TestDailyDirectoryLoadsTheCorrectDayAndReloadsEditsOnce(t *testing.T) {
	s, tr := fixture(t)
	dir := filepath.Join(s.dir, "grades")
	os.Mkdir(dir, 0700)
	path := filepath.Join(dir, "SABADO.txt")
	os.WriteFile(path, []byte("08:00 "+tr[0].Code+" HC"), 0600)
	os.WriteFile(filepath.Join(dir, "DOMINGO.txt"), []byte("08:00 "+tr[2].Code), 0600)
	now := time.Date(2026, 10, 24, 8, 0, 2, 0, time.Local)
	s.update(func(st *State) error { st.Settings.TextPlanEnabled = true; st.Settings.TextPlanPath = dir; return nil })
	n, _, e := s.dueAll(now)
	if e != nil || n != 1 || len(s.state.Queue) != 2 || s.state.Queue[0].TrackID != tr[0].ID {
		t.Fatal("wrong daily grade", n, e)
	}
	os.WriteFile(path, []byte("08:00 "+tr[1].Code+"\n08:01 "+tr[2].Code), 0600)
	n, _, e = s.dueAll(now.Add(10 * time.Second))
	if e != nil || n != 0 || len(s.state.Queue) != 2 {
		t.Fatal("edit duplicated already-inserted minute", e)
	}
	n, _, e = s.dueAll(now.Add(time.Minute))
	if e != nil || n != 1 || len(s.state.Queue) != 3 || s.state.Queue[2].TrackID != tr[2].ID {
		t.Fatal("new text not reloaded", e)
	}
}
func TestInvalidTextPlanNeverPartiallyQueuesAValidLine(t *testing.T) {
	s, tr := fixture(t)
	path := filepath.Join(s.dir, "grade.txt")
	os.WriteFile(path, []byte("08:00 "+tr[0].Code+"\n25:00 UNKNOWN"), 0600)
	s.update(func(st *State) error { st.Settings.TextPlanEnabled = true; st.Settings.TextPlanPath = path; return nil })
	n, _, e := s.dueAll(time.Date(2026, 10, 24, 8, 0, 0, 0, time.Local))
	if e != nil || n != 0 || len(s.state.Queue) != 0 || s.planStatus.Error == "" {
		t.Fatal("invalid plan partially applied")
	}
}
func TestHardStartBlockPrecedesOtherPendingItems(t *testing.T) {
	s, tr := fixture(t)
	now := time.Date(2026, 10, 24, 8, 0, 0, 0, time.Local)
	s.update(func(st *State) error {
		st.Queue = []Entry{{ID: uid(), TrackID: tr[0].ID}}
		st.Schedules = []Schedule{{ID: "normal", Name: "Normal", At: "08:00", Days: []int{6}, Enabled: true, TrackIDs: []string{tr[1].ID}}, {ID: "hard", Name: "Hora certa", At: "08:00", Days: []int{6}, Enabled: true, HardStart: true, TrackIDs: []string{"@HC"}}}
		return nil
	})
	n, hard, e := s.dueWith(now, nil)
	if e != nil || n != 2 || !hard || s.state.Queue[0].TrackID != "@HC" || s.state.Queue[1].TrackID != tr[1].ID {
		t.Fatal("hard start priority", e)
	}
}
func TestVoiceBedLinksValidateAndPreventRemovingDefaultBed(t *testing.T) {
	a, tr := testApp(t)
	a.store.update(func(st *State) error { st.Tracks[0].Kind = "voice"; st.Tracks[1].Kind = "bed"; return nil })
	r := request(t, a, "POST", "/api/track", map[string]any{"id": tr[0].ID, "title": tr[0].Title, "kind": "voice", "bedId": tr[1].ID}, "", "", true)
	if r.Code != 200 || a.store.state.Tracks[0].BedID != tr[1].ID {
		t.Fatal("bed assignment failed", r.Body.String())
	}
	config := a.store.state.Settings
	config.VoiceBedID = tr[1].ID
	r = request(t, a, "POST", "/api/settings", config, "", "", true)
	if r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	r = request(t, a, "POST", "/api/track", map[string]any{"id": tr[1].ID, "remove": true}, "", "", true)
	if r.Code != 400 {
		t.Fatal("default bed removed")
	}
}
func TestClockPhrasesUseCorrectSingularAndMidnight(t *testing.T) {
	for _, tc := range []struct {
		h, m     int
		contains string
	}{{0, 0, "meia-noite em ponto"}, {12, 0, "meio-dia em ponto"}, {1, 1, "1 hora e 1 minuto"}, {8, 30, "8 horas e 30 minutos"}} {
		text := clockPhrase(time.Date(2026, 10, 24, tc.h, tc.m, 0, 0, time.Local))
		if !strings.Contains(text, tc.contains) {
			t.Fatal(text)
		}
	}
}
func TestClockCacheReusesWAVForSameMinute(t *testing.T) {
	dir := t.TempDir()
	now := time.Date(2026, 10, 24, 8, 30, 5, 0, time.Local)
	calls := 0
	speak := func(ctx context.Context, q SpeechRequest, path string) error {
		calls++
		if q.Text != clockPhrase(now) {
			t.Error("wrong clock phrase")
		}
		return writeTone(path, .1, 220)
	}
	for i := 0; i < 2; i++ {
		b, stamp, e := prepareClockWAV(context.Background(), dir, "voice", func() time.Time { return now }, speak)
		if e != nil || len(b) < 44 || stamp.Minute() != 30 {
			t.Fatal(e)
		}
	}
	if calls != 1 {
		t.Fatal("clock cache did not reuse audio")
	}
}
func TestClockRegeneratesWhenMinuteChangesDuringSynthesis(t *testing.T) {
	dir := t.TempDir()
	old := time.Date(2026, 10, 24, 23, 59, 59, 0, time.Local)
	next := old.Add(2 * time.Second)
	reads := 0
	now := func() time.Time {
		reads++
		if reads == 1 {
			return old
		}
		return next
	}
	calls := 0
	_, stamp, e := prepareClockWAV(context.Background(), dir, "voice", now, func(ctx context.Context, q SpeechRequest, path string) error {
		calls++
		return writeTone(path, .1, 220)
	})
	if e != nil || calls != 2 || stamp.Minute() != 0 || stamp.Day() != 25 {
		t.Fatal("stale minute announced", stamp, e)
	}
}
func TestQueuedCommandsResolveWithoutBecomingLibraryFiles(t *testing.T) {
	a, _ := rotationFixture(t)
	a.store.update(func(st *State) error {
		st.Queue = []Entry{{ID: "clock", TrackID: "@HC"}, {ID: "song", TrackID: "@MUSICA"}}
		preselectQueuedAudio(st, time.Now())
		return nil
	})
	owner := "commands-owner-1234567"
	request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true)
	r := request(t, a, "POST", "/api/take", map[string]bool{"onlyMusic": true}, "", owner, true)
	if r.Code != 409 || len(a.store.state.Queue) != 2 {
		t.Fatal("HC entered crossfade")
	}
	r = request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
	if r.Code != 200 || !strings.Contains(r.Body.String(), `"code":"HC"`) {
		t.Fatal(r.Body.String())
	}
	r = request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
	if r.Code != 200 || !strings.Contains(r.Body.String(), `"kind":"music"`) {
		t.Fatal("music command failed", r.Body.String())
	}
}
