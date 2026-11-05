package main

import (
	"encoding/json"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

func TestV22WindowLoadsMapAndTodayTomorrowGradeWithoutEarlyQueue(t *testing.T) {
	s, _ := fixture(t)
	grade := makeTXTFolder(t, s.dir, "GRADE", "SABADO", "23:45 HC, VHT, MUSICA\n")
	if err := os.WriteFile(filepath.Join(grade, "DOMINGO.txt"), []byte("00:15 HC, NOVA_MUSICA\n01:00 HC\n"), 0600); err != nil {
		t.Fatal(err)
	}
	mapDir := makeTXTFolder(t, s.dir, "MAPA", "MAPA", "23:50 FARMACIA\n00:20 MERCADO\n")
	if err := s.update(func(st *State) error {
		st.Settings.TextPlanEnabled = true
		st.Settings.TextPlanPath = grade
		st.Settings.MapPlanEnabled = true
		st.Settings.MapPlanPath = mapDir
		st.Settings.PlanHours = 2
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	now := time.Date(2026, 10, 24, 23, 30, 12, 0, time.Local)
	window := s.planWindow(now, 2)
	if len(window.Warnings) != 0 || len(window.Blocks) != 5 || window.Hours != 2 {
		t.Fatalf("two-day TXT preview: %+v", window)
	}
	want := []string{"23:45 GRADE", "23:50 MAPA", "00:15 GRADE", "00:20 MAPA", "01:00 GRADE"}
	for i, block := range window.Blocks {
		at, err := time.Parse(time.RFC3339, block.At)
		if err != nil || at.Format("15:04")+" "+block.Source != want[i] {
			t.Fatalf("window item %d: %+v", i, block)
		}
		if block.Source == "MAPA" && block.Kind != "commercial" {
			t.Fatal("MAPA lost commercial kind", block)
		}
	}
	if len(s.state.Queue) != 0 {
		t.Fatal("future hours were sent early to the on-air queue")
	}
	short := s.planWindow(now, 1)
	if len(short.Blocks) != 4 {
		t.Fatal("short window includes future items beyond horizon", short.Blocks)
	}
	if n, _, err := s.dueAll(time.Date(2026, 10, 25, 0, 15, 0, 0, time.Local)); err != nil || n != 1 || len(s.state.Queue) != 2 {
		t.Fatal("tomorrow's grade not actually executed on its minute", n, err, s.state.Queue)
	}
	window = s.planWindow(now, 2)
	for _, block := range window.Blocks {
		if strings.HasPrefix(block.At, "2026-10-25T00:15") {
			t.Fatal("played TXT slot duplicated in preview", block)
		}
	}
}

func TestV22TXTOverridesLegacySameCategory(t *testing.T) {
	s, tr := fixture(t)
	grade := makeTXTFolder(t, s.dir, "GRADE", "SABADO", "22:00 HC\n")
	mapDir := makeTXTFolder(t, s.dir, "MAPA", "MAPA", "22:15 VHT, FARMACIA\n")
	if err := s.update(func(st *State) error {
		st.Settings.TextPlanEnabled, st.Settings.TextPlanPath = true, grade
		st.Settings.MapPlanEnabled, st.Settings.MapPlanPath = true, mapDir
		st.Schedules = []Schedule{
			{ID: "legacy-music", Name: "Antigo musical", At: "22:00", Days: []int{6}, TrackIDs: []string{tr[0].ID}, Enabled: true},
			{ID: "legacy-ad", Name: "Antigo comercial", At: "22:15", Days: []int{6}, TrackIDs: []string{tr[1].ID}, BlockKind: "commercial", Enabled: true},
		}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	now := time.Date(2026, 10, 24, 22, 0, 0, 0, time.Local)
	if n, _, err := s.dueAll(now); err != nil || n != 1 || len(s.state.Queue) != 1 || s.state.Queue[0].TrackID != "@HC" {
		t.Fatal("legacy grade displaced TXT", n, err, s.state.Queue)
	}
	if n, _, err := s.dueAll(now.Add(15 * time.Minute)); err != nil || n != 1 || len(s.state.Queue) != 3 || s.state.Queue[1].BlockKind != "commercial" {
		t.Fatal("legacy ad duplicated MAPA", n, err, s.state.Queue)
	}
}

func TestV22EmptyMissingDayWarnsButDoesNotBlockOtherTXT(t *testing.T) {
	s, _ := fixture(t)
	mapDir := makeTXTFolder(t, s.dir, "MAPA", "MAPA", "22:15 FARMACIA\n")
	grade := makeTXTFolder(t, s.dir, "GRADE", "SABADO", "22:00 MUSICA\n")
	s.update(func(st *State) error {
		st.Settings.MapPlanEnabled, st.Settings.MapPlanPath = true, mapDir
		st.Settings.TextPlanEnabled, st.Settings.TextPlanPath = true, grade
		return nil
	})
	view := s.planWindow(time.Date(2026, 10, 24, 23, 0, 0, 0, time.Local), 2)
	if len(view.Warnings) != 1 || !strings.Contains(view.Warnings[0], "DOMINGO") || len(view.Blocks) != 0 {
		t.Fatal("missing future day warning incorrect", view)
	}
	if !validSettings(Settings{PlanHours: 1}) || !validSettings(Settings{PlanHours: 24}) || validSettings(Settings{PlanHours: 7}) {
		t.Fatal("invalid horizon accepted or valid horizon rejected")
	}
}

func TestV22FolderDiscoveryAndWindowAPIs(t *testing.T) {
	a, _ := testApp(t)
	grade := makeTXTFolder(t, a.store.dir, "GRADE", "SABADO", "22:00 HC\n")
	mapDir := makeTXTFolder(t, a.store.dir, "MAPA", "MAPA", "22:15 FARMACIA\n")
	r := request(t, a, "GET", "/api/plan-folders", nil, "", "", true)
	if r.Code != 200 {
		t.Fatal("folder discovery API failed", r.Code, r.Body.String())
	}
	var found map[string]string
	if err := json.Unmarshal(r.Body.Bytes(), &found); err != nil || found["grade"] != grade || found["mapa"] != mapDir {
		t.Fatal("saved TXT folders not found", err, found)
	}
	a.store.update(func(st *State) error {
		st.Settings.TextPlanEnabled, st.Settings.TextPlanPath = true, grade
		st.Settings.MapPlanEnabled, st.Settings.MapPlanPath = true, mapDir
		return nil
	})
	r = request(t, a, "GET", "/api/plan-window", nil, "", "", true)
	if r.Code != 200 || !strings.Contains(r.Body.String(), `"hours":24`) {
		t.Fatal("default 24h TXT window missing", r.Code, r.Body.String())
	}
}
