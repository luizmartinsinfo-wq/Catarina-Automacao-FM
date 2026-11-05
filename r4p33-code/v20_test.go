package main

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

func makeTXTFolder(t *testing.T, root, name, day, content string) string {
	t.Helper()
	dir := filepath.Join(root, name)
	if e := os.MkdirAll(dir, 0700); e != nil {
		t.Fatal(e)
	}
	if e := os.WriteFile(filepath.Join(dir, day+".txt"), []byte(content), 0600); e != nil {
		t.Fatal(e)
	}
	return dir
}

func TestV20CommaSeparatedCodesAndVHTAlias(t *testing.T) {
	s, tr := fixture(t)
	text := "22:00 HC, VHT, MUSICA, VHT, " + tr[0].Code + ",\n22:30 HC, VHT, MUSICA"
	blocks, e := parseTextPlan(text, "SABADO.txt", planTracks(&s.state), []int{6})
	if e != nil || len(blocks) != 2 {
		t.Fatalf("comma TXT: %v %+v", e, blocks)
	}
	want := []string{"@HC", "@VINHETA", "@MUSICA", "@VINHETA", tr[0].ID}
	if len(blocks[0].TrackIDs) != len(want) {
		t.Fatal("sequence truncated", blocks[0].TrackIDs)
	}
	for i, id := range want {
		if blocks[0].TrackIDs[i] != id {
			t.Fatalf("position %d: got %s, want %s", i, blocks[0].TrackIDs[i], id)
		}
	}
	// An audio explicitly coded VHT must take precedence over the alias.
	if e := s.update(func(st *State) error { st.Tracks[1].Code = "VHT"; st.Tracks[1].Kind = "jingle"; return nil }); e != nil {
		t.Fatal(e)
	}
	blocks, e = parseTextPlan("22:00 VHT, VHT", "SABADO.txt", planTracks(&s.state), []int{6})
	if e != nil || blocks[0].TrackIDs[0] != tr[1].ID || blocks[0].TrackIDs[1] != tr[1].ID {
		t.Fatal("registered VHT must win", e, blocks)
	}
}

func TestV20IndependentGradeAndCommercialMapWithExactOrder(t *testing.T) {
	s, tr := fixture(t)
	grade := makeTXTFolder(t, s.dir, "GRADE", "SABADO", "22:00 HC, VHT, MUSICA\n22:30 HC, VHT, MUSICA")
	commercial := "22:15 VHT, HC, FARMACIA, LOJATAL, VHT, FARMACIA, LOJATAL, VHT\n22:45 VHT, HC, FARMACIA, LOJATAL, VHT"
	mapDir := makeTXTFolder(t, s.dir, "MAPA", "MAPA", commercial)
	if e := s.update(func(st *State) error {
		st.Tracks[0].Code = "FARMACIA"
		st.Tracks[0].Kind = "commercial"
		st.Tracks[1].Code = "LOJATAL"
		st.Tracks[1].Kind = "commercial"
		st.Settings.TextPlanEnabled = true
		st.Settings.TextPlanPath = grade
		st.Settings.MapPlanEnabled = true
		st.Settings.MapPlanPath = mapDir
		return nil
	}); e != nil {
		t.Fatal(e)
	}
	now := time.Date(2026, 10, 24, 22, 0, 0, 0, time.Local)
	n, _, e := s.dueAll(now)
	if e != nil || n != 1 || len(s.state.Queue) != 3 || s.state.Queue[0].TrackID != "@HC" || s.state.Queue[0].BlockKind != "musical" {
		t.Fatal("grade sequence not inserted", n, e, s.state.Queue)
	}
	n, _, e = s.dueAll(now.Add(15 * time.Minute))
	if e != nil || n != 1 || len(s.state.Queue) != 11 {
		t.Fatal("map sequence truncated", n, e, len(s.state.Queue))
	}
	want := []string{"@VINHETA", "@HC", tr[0].ID, tr[1].ID, "@VINHETA", tr[0].ID, tr[1].ID, "@VINHETA"}
	for i, ref := range want {
		// The overdue 22:00 block remains before the 22:15 commercials.
		en := s.state.Queue[i+3]
		if en.TrackID != ref || en.BlockKind != "commercial" || !strings.HasPrefix(en.Source, "MAPA") {
			t.Fatalf("MAPA item %d: %+v; want %s commercial", i, en, ref)
		}
	}
	// The next minute never requeues a previously inserted block.
	n, _, e = s.dueAll(now.Add(15*time.Minute + 10*time.Second))
	if e != nil || n != 0 || len(s.state.Queue) != 11 {
		t.Fatal("MAPA duplicated", n, e)
	}
	n, _, e = s.dueAll(now.Add(30 * time.Minute))
	if e != nil || n != 1 || s.state.Queue[11].TrackID != "@HC" {
		t.Fatal("second grade slot missing", n, e)
	}
	n, _, e = s.dueAll(now.Add(45 * time.Minute))
	if e != nil || n != 1 || s.state.Queue[14].BlockKind != "commercial" {
		t.Fatal("second map slot missing", n, e)
	}
	again, e := openStore(s.dir)
	if e != nil || !again.state.Settings.MapPlanEnabled || again.state.Settings.MapPlanPath != mapDir {
		t.Fatal("MAPA settings lost on restart", e)
	}
}

func TestV20MapAndGradeSameMinuteMapGoesFirst(t *testing.T) {
	s, _ := fixture(t)
	grade := makeTXTFolder(t, s.dir, "GRADE", "SABADO", "22:00 HC, MUSICA")
	mapDir := makeTXTFolder(t, s.dir, "MAPA", "MAPA", "22:00 VHT, HC, VHT")
	s.update(func(st *State) error {
		st.Settings.TextPlanEnabled = true
		st.Settings.TextPlanPath = grade
		st.Settings.MapPlanEnabled = true
		st.Settings.MapPlanPath = mapDir
		return nil
	})
	n, _, e := s.dueAll(time.Date(2026, 10, 24, 22, 0, 0, 0, time.Local))
	if e != nil || n != 2 || len(s.state.Queue) != 5 {
		t.Fatal("same minute not processed", n, e)
	}
	for i := 0; i < 3; i++ {
		if s.state.Queue[i].BlockKind != "commercial" {
			t.Fatal("MAPA must lead", i)
		}
	}
	for i := 3; i < 5; i++ {
		if s.state.Queue[i].BlockKind != "musical" {
			t.Fatal("GRADE must follow MAPA", i)
		}
	}
}

func TestV20PendingMapDoesNotBlockGradeAndEndpointsAreIndependent(t *testing.T) {
	a, _ := testApp(t)
	grade := makeTXTFolder(t, a.store.dir, "GRADE", "SABADO", "22:00 HC, VHT, MUSICA")
	mapDir := makeTXTFolder(t, a.store.dir, "MAPA", "MAPA", "22:15 HC, NAO_EXISTE")
	a.store.update(func(st *State) error {
		st.Settings.TextPlanEnabled = true
		st.Settings.TextPlanPath = grade
		st.Settings.MapPlanEnabled = true
		st.Settings.MapPlanPath = mapDir
		return nil
	})
	n, _, e := a.store.dueAll(time.Date(2026, 10, 24, 22, 0, 0, 0, time.Local))
	if e != nil || n != 1 || a.store.planStatus.Error != "" || a.store.mapStatus.Error != "" || len(a.store.mapStatus.Missing) != 1 {
		t.Fatal("map blocked working grade", n, e)
	}
	if r := request(t, a, "GET", "/api/text-plan", nil, "", "", true); r.Code != 200 || !strings.Contains(r.Body.String(), `"enabled":true`) {
		t.Fatal("grade API", r.Code)
	}
	if r := request(t, a, "GET", "/api/map-plan", nil, "", "", true); r.Code != 200 || !strings.Contains(r.Body.String(), `"enabled":true`) {
		t.Fatal("map status API", r.Code)
	}
	if r := request(t, a, "POST", "/api/map-plan/check", map[string]string{"text": "22:15 VHT, HC"}, "", "", true); r.Code != 200 || !strings.Contains(r.Body.String(), `"blockKind":"commercial"`) {
		t.Fatal("MAPA preview classification", r.Code, r.Body.String())
	}
	if r := request(t, a, "POST", "/api/settings", func() Settings { cfg := a.store.state.Settings; cfg.MapPlanPath = grade; return cfg }(), "", "", true); r.Code != 400 {
		t.Fatal("identical MAPA/GRADE sources accepted", r.Code)
	}
}
