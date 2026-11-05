package main

import (
	"encoding/json"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

func TestV21UnknownCodesAndEmptyHoursAreVisibleInsteadOfRejected(t *testing.T) {
	s, _ := fixture(t)
	text := "[SABADO]\n22:00\n22:15 HC, FARMACIA, LOJATAL, VHT\n22:30,\n"
	blocks, err := parseTextPlan(text, "SABADO.txt", planTracks(&s.state), nil)
	if err != nil || len(blocks) != 3 {
		t.Fatalf("blank/unknown schedule rejected: %v %+v", err, blocks)
	}
	if blocks[0].TrackIDs[0] != "@VAZIO:22:00" || blocks[1].TrackIDs[1] != "@PENDENTE:FARMACIA" || blocks[1].TrackIDs[2] != "@PENDENTE:LOJATAL" || blocks[2].TrackIDs[0] != "@VAZIO:22:30" {
		t.Fatal("missing placeholders are not preserved in order", blocks)
	}
	dir := makeTXTFolder(t, s.dir, "GRADE", "SABADO", text)
	status := s.loadTextPlan(dir, true, time.Date(2026, 10, 24, 22, 0, 0, 0, time.Local))
	if status.Error != "" || len(status.Missing) != 2 {
		t.Fatal("missing codes must be warnings", status)
	}
	s.update(func(st *State) error { st.Settings.TextPlanEnabled = true; st.Settings.TextPlanPath = dir; return nil })
	n, _, err := s.dueAll(time.Date(2026, 10, 24, 22, 0, 0, 0, time.Local))
	if err != nil || n != 1 || len(s.state.Queue) != 1 || s.state.Queue[0].TrackID != "@VAZIO:22:00" {
		t.Fatal("empty hour must create visible slot", n, err, s.state.Queue)
	}
}

func TestV21OneMapFileAppliesToAllDaysAndStaysCommercial(t *testing.T) {
	s, _ := fixture(t)
	mapDir := makeTXTFolder(t, s.dir, "MAPA", "MAPA", "22:15 VHT, HC, FARMACIA, LOJATAL, VHT\n22:45")
	s.update(func(st *State) error { st.Settings.MapPlanEnabled = true; st.Settings.MapPlanPath = mapDir; return nil })
	for _, now := range []time.Time{time.Date(2026, 10, 24, 22, 15, 0, 0, time.Local), time.Date(2026, 10, 25, 22, 15, 0, 0, time.Local)} {
		status := s.loadMapPlan(mapDir, true, now)
		if status.Error != "" || len(status.Blocks) != 14 || !strings.HasSuffix(strings.ToUpper(status.File), "MAPA.TXT") || len(status.Missing) != 2 {
			t.Fatalf("single map file not applied every day: %+v", status)
		}
		n, _, err := s.dueAll(now)
		if err != nil || n != 1 || s.state.Queue[0].BlockKind != "commercial" || s.state.Queue[2].TrackID != "@PENDENTE:FARMACIA" {
			t.Fatal("map not queued today", n, err, s.state.Queue)
		}
	}
	n, _, err := s.dueAll(time.Date(2026, 10, 25, 22, 45, 0, 0, time.Local))
	last := s.state.Queue[len(s.state.Queue)-1]
	if err != nil || n != 1 || last.TrackID != "@VAZIO:22:45" || last.BlockKind != "commercial" {
		t.Fatal("empty commercial time missing", n, err)
	}
}

func TestV21TXTCodeResolvesOnTakeOrReturnsSafeMissingMarker(t *testing.T) {
	a, tr := testApp(t)
	owner := "v21-single-playout-owner"
	if r := request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true); r.Code != 200 {
		t.Fatal("cannot lease", r.Body.String())
	}
	if err := a.store.update(func(st *State) error {
		st.Queue = []Entry{{ID: "late", TrackID: "@PENDENTE:FARMACIA", BlockKind: "commercial"}, {ID: "missing", TrackID: "@PENDENTE:SEM_ARQUIVO", BlockKind: "commercial"}, {ID: "empty", TrackID: "@VAZIO:22:45", BlockKind: "commercial"}}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	// The audio is registered AFTER the TXT block was queued.
	if err := a.store.update(func(st *State) error { st.Tracks[0].Code = "FARMACIA"; st.Tracks[0].Kind = "commercial"; return nil }); err != nil {
		t.Fatal(err)
	}
	read := func() (Track, Entry) {
		r := request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
		if r.Code != 200 {
			t.Fatalf("take failed: %d %s", r.Code, r.Body.String())
		}
		var payload struct {
			Track Track `json:"track"`
			Entry Entry `json:"entry"`
		}
		if err := json.Unmarshal(r.Body.Bytes(), &payload); err != nil {
			t.Fatal(err)
		}
		return payload.Track, payload.Entry
	}
	first, en := read()
	if first.ID != tr[0].ID || en.BlockKind != "commercial" {
		t.Fatal("late registered code not resolved", first, en)
	}
	second, _ := read()
	if second.Kind != "missing" || second.Code != "SEM_ARQUIVO" || !strings.Contains(second.Title, "NÃO ENCONTRADO") {
		t.Fatal("unknown code should be safe skip marker", second)
	}
	third, _ := read()
	if third.Kind != "missing" || !strings.Contains(third.Title, "BLOCO VAZIO") || len(a.store.state.Queue) != 0 {
		t.Fatal("blank block should be safe skip marker", third)
	}
	if !entryExists(&a.store.state, "@PENDENTE:FUTURO") {
		t.Fatal("pending queue reference not recognized after restart")
	}
}

func TestV21FolderMapAcceptsWeekdayFileWhenCommonMapIsMissing(t *testing.T) {
	s, _ := fixture(t)
	dir := filepath.Join(s.dir, "MAPA")
	os.MkdirAll(dir, 0700)
	os.WriteFile(filepath.Join(dir, "SABADO.txt"), []byte("22:15 HC"), 0600)
	status := s.loadMapPlan(dir, true, time.Date(2026, 10, 24, 22, 0, 0, 0, time.Local))
	// MAPA used to require the common MAPA.txt. LAB 2M now allows the same
	// date-specific → weekday fallback as GRADE; this old assertion was stale.
	if !status.Enabled || status.Error != "" || !strings.HasSuffix(status.File, "SABADO.txt") || len(status.Blocks) != 1 {
		t.Fatal("weekday fallback was not loaded", status)
	}
}
