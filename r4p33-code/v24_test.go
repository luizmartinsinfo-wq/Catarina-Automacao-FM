package main

import (
	"encoding/json"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

func TestV24ContinuousTXTAndHardBarrierAndPreselectedSongs(t *testing.T) {
	a, pool, owner := folderFixture(t)
	grade := makeTXTFolder(t, a.store.dir, "GRADE", "SABADO", "22:10 GAUCHA, GAUCHA\n!22:30 HC, GAUCHA\n22:45 GAUCHA\n")
	mapDir := makeTXTFolder(t, a.store.dir, "MAPA", "MAPA", "22:15 FARMACIA, VHT\n")
	a.store.update(func(st *State) error {
		st.Settings.TextPlanEnabled, st.Settings.TextPlanPath = true, grade
		st.Settings.MapPlanEnabled, st.Settings.MapPlanPath = true, mapDir
		return nil
	})
	now := time.Date(2026, 10, 24, 22, 5, 0, 0, time.Local)
	preview := a.store.planWindow(now, 1)
	if len(preview.Blocks) != 4 || len(preview.Blocks[0].ChosenTrackIDs) != 2 || preview.Blocks[0].ChosenTrackIDs[0] == "" || preview.Blocks[0].ChosenTrackIDs[1] == "" || preview.Blocks[0].ChosenTrackIDs[0] == preview.Blocks[0].ChosenTrackIDs[1] {
		t.Fatal("the TXT plan must display actual different songs chosen from folder", preview)
	}
	if !preview.Blocks[2].Hard {
		t.Fatal("!HH:MM was not recognized as mandatory timing")
	}
	n, err := a.store.feedTXT(now)
	if err != nil || n != 2 || len(a.store.state.Queue) != 4 {
		t.Fatal("normal blocks did not enter continuous queue ahead of clock, or crossed the hard barrier", n, err, a.store.state.Queue)
	}
	queued := a.store.state.Queue
	if queued[0].TrackID != folderPrefix+pool.ID || queued[0].SelectedTrackID != preview.Blocks[0].ChosenTrackIDs[0] || queued[1].SelectedTrackID != preview.Blocks[0].ChosenTrackIDs[1] || queued[2].BlockKind != "commercial" {
		t.Fatal("folder selection or commercial block order lost", queued)
	}
	if n, err = a.store.feedTXT(now.Add(10 * time.Second)); err != nil || n != 0 || len(a.store.state.Queue) != 4 {
		t.Fatal("previously materialized slots were repeated", n, err)
	}
	played := request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
	var take struct {
		Track Track `json:"track"`
	}
	_ = json.Unmarshal(played.Body.Bytes(), &take)
	if played.Code != 200 || take.Track.ID != preview.Blocks[0].ChosenTrackIDs[0] {
		t.Fatal("on-air song differs from the song displayed on the grade", played.Body.String())
	}
	// Refill must remain behind the !22:30 barrier, even with an empty queue.
	a.store.update(func(st *State) error { st.Queue = []Entry{}; return nil })
	if n, err = a.store.feedTXT(now.Add(15 * time.Second)); err != nil || n != 0 {
		t.Fatal("prefetch crossed upcoming hard start", n, err)
	}
	if n, hard, e := a.store.dueAll(now.Add(25 * time.Minute)); e != nil || n != 1 || !hard || len(a.store.state.Queue) != 2 {
		t.Fatal("hard block did not enter at its clock minute", n, hard, e, a.store.state.Queue)
	}
	if n, err = a.store.feedTXT(now.Add(26 * time.Minute)); err != nil || n != 1 || len(a.store.state.Queue) != 3 || a.store.state.Queue[2].SelectedTrackID == "" {
		t.Fatal("continuous playback did not resume after hard slot", n, err, a.store.state.Queue)
	}
}

func TestV24EditorTogglesHardMarkerWithoutRewritingOtherBlocks(t *testing.T) {
	a, _ := testApp(t)
	grade := makeTXTFolder(t, a.store.dir, "GRADE", "SABADO", "22:30 HC, VHT # one\r\n22:45 HC # two\r\n")
	a.store.update(func(st *State) error { st.Settings.TextPlanEnabled, st.Settings.TextPlanPath = true, grade; return nil })
	file := filepath.Join(grade, "SABADO.txt")
	before, _ := os.ReadFile(file)
	when := "2026-10-24T22:30:00-03:00"
	r := request(t, a, "POST", "/api/plan-block/edit", map[string]any{"source": "GRADE", "at": when, "revision": txtRevision(before), "codes": []string{"HC", "VHT"}, "hardStart": true}, "", "", true)
	if r.Code != 200 {
		t.Fatal("activating the hard-start command failed", r.Body.String())
	}
	after, _ := os.ReadFile(file)
	if !strings.HasPrefix(string(after), "!22:30 HC, VHT # one\r\n22:45 HC # two\r\n") {
		t.Fatal("editor did not preserve other scheduled TXT rows", string(after))
	}
	r = request(t, a, "POST", "/api/plan-block/edit", map[string]any{"source": "GRADE", "at": when, "revision": txtRevision(after), "codes": []string{"HC", "VHT"}, "hardStart": false}, "", "", true)
	if r.Code != 200 {
		t.Fatal("disabling hard-start command failed", r.Body.String())
	}
	after, _ = os.ReadFile(file)
	if !strings.HasPrefix(string(after), "22:30 HC, VHT # one\r\n") {
		t.Fatal("hard marker not disabled", string(after))
	}
}

func TestR4P13SoftNextDayKeepsSequenceAndDoesNotRepeatAtMidnight(t *testing.T) {
	s, _ := fixture(t)
	grade := makeTXTFolder(t, s.dir, "GRADE", "SABADO", "23:45 HC\n")
	if err := os.WriteFile(filepath.Join(grade, "DOMINGO.txt"), []byte("00:15 HC\n"), 0600); err != nil {
		t.Fatal(err)
	}
	s.update(func(st *State) error { st.Settings.TextPlanEnabled, st.Settings.TextPlanPath = true, grade; return nil })
	now := time.Date(2026, 10, 24, 23, 30, 0, 0, time.Local)
	if n, e := s.feedTXT(now); e != nil || n != 2 || len(s.state.Queue) != 2 {
		t.Fatal("soft Sunday block must enter Saturday's continuous sequence", n, e)
	}
	nextDayRuns := 0
	for runKey := range s.state.Runs {
		if strings.HasSuffix(runKey, "/2026-10-25") {
			nextDayRuns++
		}
	}
	if nextDayRuns != 1 {
		t.Fatal("next-day early playout must be keyed to the scheduled date", s.state.Runs)
	}
	if n, _, e := s.dueAll(now.Add(15 * time.Minute)); e != nil || n != 0 {
		t.Fatal("early-loaded Saturday block was duplicated on schedule", n, e)
	}
	s.update(func(st *State) error { st.Queue = []Entry{}; return nil })
	if n, e := s.feedTXT(now.Add(20 * time.Minute)); e != nil || n != 0 || len(s.state.Queue) != 0 {
		t.Fatal("next-day block duplicated before midnight", n, e)
	}
	if n, e := s.feedTXT(now.Add(31 * time.Minute)); e != nil || n != 0 || len(s.state.Queue) != 0 {
		t.Fatal("early-loaded Sunday block duplicated after midnight", n, e)
	}
}

func TestR4P13HardStartAtMidnightStillBlocksSoftPrefetch(t *testing.T) {
	s, _ := fixture(t)
	grade := makeTXTFolder(t, s.dir, "GRADE", "SABADO", "23:45 HC\n")
	if err := os.WriteFile(filepath.Join(grade, "DOMINGO.txt"), []byte("!00:00 VHT\n00:03 HC\n"), 0600); err != nil {
		t.Fatal(err)
	}
	s.update(func(st *State) error { st.Settings.TextPlanEnabled, st.Settings.TextPlanPath = true, grade; return nil })
	now := time.Date(2026, 10, 24, 23, 50, 0, 0, time.Local)
	if n, e := s.feedTXT(now); e != nil || n != 0 {
		t.Fatal("crossing midnight must not anticipate a hard-start block", n, e)
	}
	if n, hard, e := s.dueAll(now.Add(10 * time.Minute)); e != nil || n != 1 || !hard {
		t.Fatal("midnight hard-start must enter on its exact clock minute", n, hard, e)
	}
	if n, e := s.feedTXT(now.Add(11 * time.Minute)); e != nil || n != 1 {
		t.Fatal("soft blocks must resume after midnight hard-start", n, e)
	}
}

func TestR4P13MissingMidnightCommercialDoesNotHideNextMusic(t *testing.T) {
	s, _ := fixture(t)
	grade := makeTXTFolder(t, s.dir, "GRADE", "TERCA", "00:00 HC\n")
	mapDir := makeTXTFolder(t, s.dir, "MAPA", "TERCA", "00:00 APOIOCULT, APOIOSAIDA\n")
	s.update(func(st *State) error {
		st.Settings.TextPlanEnabled, st.Settings.TextPlanPath = true, grade
		st.Settings.MapPlanEnabled, st.Settings.MapPlanPath = true, mapDir
		return nil
	})
	now := time.Date(2026, 11, 2, 23, 50, 0, 0, time.Local) // segunda -> terca
	n, err := s.feedTXT(now)
	if err != nil || n != 2 || len(s.state.Queue) == 0 {
		t.Fatal("missing commercial codes and the next day's music must load together", n, err, s.state.Queue)
	}
	queue := s.state.Queue
	if queue[len(queue)-1].BlockKind != "musical" {
		t.Fatal("missing midnight MAPA must not hide the following GRADE", queue)
	}
	if len(queue) > 1 && queue[0].BlockKind != "commercial" {
		t.Fatal("when MAPA has playable entries, it must precede GRADE", queue)
	}
	for _, entry := range queue {
		if !strings.HasSuffix(entry.BlockID, "/2026-11-03") {
			t.Fatal("block run key must refer to tomorrow, not the current date", entry)
		}
	}
}
