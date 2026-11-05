package main

import (
	"encoding/json"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

func TestV26EqualMinuteAlwaysPlaysCommercialThenMusicThenNextMinute(t *testing.T) {
	s, _ := fixture(t)
	grade := makeTXTFolder(t, s.dir, "GRADE", "SABADO", "09:00 HC, MUSICA\n09:01 VINHETA\n")
	mapDir := makeTXTFolder(t, s.dir, "MAPA", "MAPA", "09:00 FARMACIA, VHT\n")
	if e := s.update(func(st *State) error {
		st.Settings.TextPlanEnabled = true
		st.Settings.TextPlanPath = grade
		st.Settings.MapPlanEnabled = true
		st.Settings.MapPlanPath = mapDir
		return nil
	}); e != nil {
		t.Fatal(e)
	}
	now := time.Date(2026, 10, 24, 8, 59, 0, 0, time.Local)
	view := s.planWindow(now, 1)
	if len(view.Blocks) != 3 || view.Blocks[0].Source != "MAPA" || view.Blocks[1].Source != "GRADE" || view.Blocks[2].At[11:16] != "09:01" {
		t.Fatal("preview did not respect minute priority", view.Blocks)
	}
	if n, e := s.feedTXT(now); e != nil || n != 3 {
		t.Fatal("both TXT sources should load", n, e)
	}
	queue := s.state.Queue
	if len(queue) != 5 || !strings.HasPrefix(queue[0].Source, "MAPA") || queue[1].BlockID != queue[0].BlockID || !strings.HasPrefix(queue[2].Source, "GRADE") || queue[3].BlockID != queue[2].BlockID || queue[4].ScheduledAt[11:16] != "09:01" {
		t.Fatal("commercial must precede music at same HH:MM; next minute follows", queue)
	}
}

func TestV26MapAddedLaterMovesBeforeQueuedMusicAtSameMinute(t *testing.T) {
	s, _ := fixture(t)
	grade := makeTXTFolder(t, s.dir, "GRADE", "SABADO", "09:00 HC, MUSICA\n09:01 HC\n")
	mapDir := makeTXTFolder(t, s.dir, "MAPA", "MAPA", "# inicialmente sem comerciais\n")
	if e := s.update(func(st *State) error {
		st.Settings.TextPlanEnabled = true
		st.Settings.TextPlanPath = grade
		st.Settings.MapPlanEnabled = true
		st.Settings.MapPlanPath = mapDir
		return nil
	}); e != nil {
		t.Fatal(e)
	}
	now := time.Date(2026, 10, 24, 8, 59, 0, 0, time.Local)
	if n, e := s.feedTXT(now); e != nil || n != 2 {
		t.Fatal(n, e)
	}
	initial := s.state.Queue[0].BlockID
	if e := os.WriteFile(filepath.Join(mapDir, "MAPA.txt"), []byte("09:00 FARMACIA, VHT\n"), 0600); e != nil {
		t.Fatal(e)
	}
	if n, e := s.feedTXT(now.Add(9 * time.Second)); e != nil || n != 1 {
		t.Fatal(n, e)
	}
	queue := s.state.Queue
	if len(queue) != 5 || queue[0].BlockKind != "commercial" || queue[1].BlockID != queue[0].BlockID || queue[2].BlockID != initial || queue[4].ScheduledAt[11:16] != "09:01" {
		t.Fatal("later MAPA import must lead already queued same-minute musical block", queue)
	}
}

func TestV26ManualAudioInheritsBlockWithoutBreakingRows(t *testing.T) {
	a, tracks := testApp(t)
	commercial := Entry{ID: "com-1", TrackID: "@HC", BlockID: "txt-map/2026-10-24", BlockName: "Bloco comercial · 09:00", BlockKind: "commercial", ScheduledAt: "2026-10-24T09:00:00-03:00", Source: "MAPA TXT · 09:00"}
	second := commercial
	second.ID = "com-2"
	second.TrackID = "@VINHETA"
	music := Entry{ID: "music-1", TrackID: tracks[0].ID, BlockID: "txt-grade/2026-10-24", BlockName: "Grade musical · 09:00", BlockKind: "musical", ScheduledAt: "2026-10-24T09:00:00-03:00", Source: "GRADE TXT · 09:00"}
	if e := a.store.update(func(st *State) error { st.Queue = []Entry{commercial, second, music}; return nil }); e != nil {
		t.Fatal(e)
	}
	response := request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "trackIds": []string{tracks[0].ID}, "afterId": "com-1"}, "", "", true)
	if response.Code != 200 {
		t.Fatal(response.Code, response.Body.String())
	}
	queue := a.store.state.Queue
	if len(queue) != 4 || queue[1].BlockID != commercial.BlockID || queue[1].BlockKind != "commercial" || queue[2].BlockID != commercial.BlockID || queue[3].BlockID != music.BlockID {
		t.Fatal("insertion split commercial block or changed next music", queue)
	}
	// Insertion in the musical block must inherit that musical header.
	response = request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "trackIds": []string{tracks[0].ID}, "afterId": "music-1"}, "", "", true)
	if response.Code != 200 || a.store.state.Queue[4].BlockID != music.BlockID || a.store.state.Queue[4].BlockKind != "musical" {
		t.Fatal("musical insertion lost its block", response.Body.String(), a.store.state.Queue)
	}
	// No explicit anchor must remain a standalone manual addition.
	response = request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "trackIds": []string{tracks[0].ID}}, "", "", true)
	if response.Code != 200 || a.store.state.Queue[5].BlockID != "" {
		t.Fatal("unselected addition accidentally joined the last TXT block", a.store.state.Queue)
	}
}

func TestV26FolderAndSavedProgramInsertionKeepSourceBlockIntact(t *testing.T) {
	a, p, _ := folderFixture(t)
	first := Entry{ID: "c1", TrackID: "@HC", BlockID: "commercial-slot", BlockName: "Bloco comercial · 09:00", BlockKind: "commercial", ScheduledAt: "2026-10-24T09:00:00-03:00"}
	second := first
	second.ID = "c2"
	if e := a.store.update(func(st *State) error { st.Queue = []Entry{first, second}; return nil }); e != nil {
		t.Fatal(e)
	}
	r := request(t, a, "POST", "/api/files/random", map[string]any{"ref": folderPrefix + p.ID, "afterId": first.ID}, "", "", true)
	if r.Code != 200 || len(a.store.state.Queue) != 3 || a.store.state.Queue[1].BlockID != first.BlockID || a.store.state.Queue[2].ID != second.ID {
		t.Fatal("folder audio split the commercial", r.Code, r.Body.String(), a.store.state.Queue)
	}
	template := saveProgramForTest(t, a, ProgramTemplate{Name: "Locuções", TrackIDs: []string{"@HC", "@VINHETA"}})
	r = request(t, a, "POST", "/api/program-template", map[string]any{"action": "load", "id": template.ID, "afterId": first.ID}, "", "", true)
	queue := a.store.state.Queue
	if r.Code != 200 || len(queue) != 5 || queue[0].BlockID != first.BlockID || queue[1].BlockID != first.BlockID || queue[2].BlockID != first.BlockID || queue[3].BlockID == first.BlockID || queue[3].BlockID != queue[4].BlockID {
		t.Fatal("saved program was inserted inside and split a TXT block", r.Code, r.Body.String(), queue)
	}
}

func TestV26TXTInsertAfterActivePlaybackContinuesBlock(t *testing.T) {
	a, tracks := testApp(t)
	active := PlaybackRecord{EntryID: "playing-1", BlockID: "txt-map/2026-10-24", BlockName: "Bloco comercial · 09:00", BlockKind: "commercial", Source: "MAPA TXT · 09:00"}
	tail := Entry{ID: "tail-1", TrackID: "@VINHETA", BlockID: active.BlockID, BlockName: active.BlockName, BlockKind: "commercial", ScheduledAt: "2026-10-24T09:00:00-03:00"}
	if e := a.store.update(func(st *State) error {
		st.Queue = []Entry{tail}
		st.ActivePlaybacks[active.EntryID] = active
		return nil
	}); e != nil {
		t.Fatal(e)
	}
	response := request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "trackIds": []string{tracks[0].ID}, "afterPlaybackId": active.EntryID}, "", "", true)
	if response.Code != 200 || len(a.store.state.Queue) != 2 || a.store.state.Queue[0].BlockID != active.BlockID || a.store.state.Queue[1].BlockID != active.BlockID {
		t.Fatal("adding after currently playing audio split the active block", response.Code, response.Body.String(), a.store.state.Queue)
	}
}

func TestV26ClockDueDoesNotSplitCurrentCommercialAndRespectsMAPAFirst(t *testing.T) {
	s, _ := fixture(t)
	grade := makeTXTFolder(t, s.dir, "GRADE", "SABADO", "09:00 HC, MUSICA\n")
	mapDir := makeTXTFolder(t, s.dir, "MAPA", "MAPA", "09:00 FARMACIA, VHT\n")
	if e := s.update(func(st *State) error {
		st.Settings.TextPlanEnabled = true
		st.Settings.TextPlanPath = grade
		st.Settings.MapPlanEnabled = true
		st.Settings.MapPlanPath = mapDir
		st.Queue = []Entry{{ID: "old-2", TrackID: "@HC", BlockID: "old-block", BlockKind: "commercial"}, {ID: "old-3", TrackID: "@VINHETA", BlockID: "old-block", BlockKind: "commercial"}}
		st.ActivePlaybacks["old-1"] = PlaybackRecord{EntryID: "old-1", BlockID: "old-block", Status: "inicio"}
		return nil
	}); e != nil {
		t.Fatal(e)
	}
	count, hard, err := s.dueAll(time.Date(2026, 10, 24, 9, 0, 0, 0, time.Local))
	if err != nil || hard || count != 2 {
		t.Fatal(count, hard, err)
	}
	queue := s.state.Queue
	if len(queue) != 6 || queue[0].BlockID != "old-block" || queue[1].BlockID != "old-block" || queue[2].BlockKind != "commercial" || queue[3].BlockID != queue[2].BlockID || queue[4].BlockKind != "musical" || queue[5].BlockID != queue[4].BlockID {
		t.Fatal("due-time block split current commercial or inverted equal-time priority", queue)
	}
}

func TestV26CommercialFirstEvenWhenMusicalHasHardMarker(t *testing.T) {
	s, _ := fixture(t)
	grade := makeTXTFolder(t, s.dir, "GRADE", "SABADO", "!09:00 HC, MUSICA\n")
	mapDir := makeTXTFolder(t, s.dir, "MAPA", "MAPA", "09:00 FARMACIA, VHT\n")
	if e := s.update(func(st *State) error {
		st.Settings.TextPlanEnabled = true
		st.Settings.TextPlanPath = grade
		st.Settings.MapPlanEnabled = true
		st.Settings.MapPlanPath = mapDir
		return nil
	}); e != nil {
		t.Fatal(e)
	}
	n, hard, err := s.dueAll(time.Date(2026, 10, 24, 9, 0, 0, 0, time.Local))
	if err != nil || n != 2 || !hard {
		t.Fatal(n, hard, err)
	}
	queue := s.state.Queue
	if len(queue) != 4 || queue[0].BlockKind != "commercial" || queue[1].BlockID != queue[0].BlockID || queue[2].BlockKind != "musical" || queue[3].BlockID != queue[2].BlockID {
		t.Fatal("commercial-first rule broken with an ! marker on music", queue)
	}
}

func TestV26AlreadyQueuedMAPAStillPrecedesHardMusicalAtSameMinute(t *testing.T) {
	s, _ := fixture(t)
	grade := makeTXTFolder(t, s.dir, "GRADE", "SABADO", "!09:00 HC, MUSICA\n")
	mapDir := makeTXTFolder(t, s.dir, "MAPA", "MAPA", "09:00 FARMACIA, VHT\n")
	if e := s.update(func(st *State) error {
		st.Settings.TextPlanEnabled = true
		st.Settings.TextPlanPath = grade
		st.Settings.MapPlanEnabled = true
		st.Settings.MapPlanPath = mapDir
		return nil
	}); e != nil {
		t.Fatal(e)
	}
	before := time.Date(2026, 10, 24, 8, 59, 0, 0, time.Local)
	if n, e := s.feedTXT(before); e != nil || n != 1 || len(s.state.Queue) != 2 || s.state.Queue[0].BlockKind != "commercial" {
		t.Fatal("MAPA must preload before the future hard musical", n, e, s.state.Queue)
	}
	count, hard, e := s.dueAll(before.Add(time.Minute))
	if e != nil || count != 1 || !hard || len(s.state.Queue) != 4 || s.state.Queue[0].BlockKind != "commercial" || s.state.Queue[2].BlockKind != "musical" {
		t.Fatal("hard musical jumped ahead of the queued MAPA", count, hard, e, s.state.Queue)
	}
}

func TestV26OnAirCommercialAtSameMinuteIsNotCutForHardMusic(t *testing.T) {
	s, _ := fixture(t)
	grade := makeTXTFolder(t, s.dir, "GRADE", "SABADO", "!09:00 HC, MUSICA\n")
	mapDir := makeTXTFolder(t, s.dir, "MAPA", "MAPA", "09:00 FARMACIA, VHT\n")
	if e := s.update(func(st *State) error {
		st.Settings.TextPlanEnabled = true
		st.Settings.TextPlanPath = grade
		st.Settings.MapPlanEnabled = true
		st.Settings.MapPlanPath = mapDir
		return nil
	}); e != nil {
		t.Fatal(e)
	}
	before := time.Date(2026, 10, 24, 8, 59, 0, 0, time.Local)
	if n, e := s.feedTXT(before); n != 1 || e != nil {
		t.Fatal(n, e)
	}
	active := s.state.Queue[0]
	if e := s.update(func(st *State) error {
		st.Queue = st.Queue[1:]
		st.ActivePlaybacks[active.ID] = PlaybackRecord{EntryID: active.ID, BlockID: active.BlockID, BlockKind: "commercial", BlockName: active.BlockName, Source: active.Source}
		return nil
	}); e != nil {
		t.Fatal(e)
	}
	count, hard, e := s.dueAll(before.Add(time.Minute))
	if e != nil || count != 1 || hard || len(s.state.Queue) != 3 || s.state.Queue[0].BlockID != active.BlockID || s.state.Queue[1].BlockKind != "musical" {
		t.Fatal("the active MAPA must complete without a forced skip", count, hard, e, s.state.Queue)
	}
}

func TestV26QueueReorderAcrossBlockKeepsGroupsContiguous(t *testing.T) {
	a, tracks := testApp(t)
	if e := a.store.update(func(st *State) error {
		st.Queue = []Entry{
			{ID: "c1", TrackID: tracks[0].ID, BlockID: "block-commercial", BlockName: "Bloco comercial · 09:00", BlockKind: "commercial"},
			{ID: "c2", TrackID: tracks[0].ID, BlockID: "block-commercial", BlockName: "Bloco comercial · 09:00", BlockKind: "commercial"},
			{ID: "m1", TrackID: tracks[0].ID, BlockID: "block-music", BlockName: "Grade musical · 09:00", BlockKind: "musical"},
			{ID: "m2", TrackID: tracks[0].ID, BlockID: "block-music", BlockName: "Grade musical · 09:00", BlockKind: "musical"},
		}
		return nil
	}); e != nil {
		t.Fatal(e)
	}
	r := request(t, a, "POST", "/api/queue", map[string]any{"action": "reorder", "entryId": "m1", "beforeId": "c2"}, "", "", true)
	if r.Code != 200 {
		t.Fatal(r.Code, r.Body.String())
	}
	queue := a.store.state.Queue
	if queue[0].BlockID != "block-commercial" || queue[1].BlockID != "block-commercial" || queue[2].BlockID != "block-commercial" || queue[3].BlockID != "block-music" {
		t.Fatal("manual reorder split grouped audio", queue)
	}
	var payload map[string]any
	_ = json.Unmarshal(r.Body.Bytes(), &payload)
}
