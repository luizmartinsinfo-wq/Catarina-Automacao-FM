package main

import (
	"encoding/json"
	"os"
	"path/filepath"
	"reflect"
	"sync"
	"testing"
)

func sampleStudioLayout() StudioLayout {
	return StudioLayout{Locked: false, Width: 1400, Panels: []PanelGeometry{
		{ID: "player", X: 0, Y: 0, Width: 1400, Height: 240, Z: 0},
		{ID: "queue", X: 0, Y: 256, Width: 500, Height: 650, Z: 1},
		{ID: "files", X: 516, Y: 256, Width: 580, Height: 600, Z: 2},
		{ID: "carts", X: 1112, Y: 256, Width: 288, Height: 650, Z: 3},
	}}
}
func layoutRequest(t *testing.T, a *App, action string, revision int64, layout StudioLayout) int {
	t.Helper()
	return request(t, a, "POST", "/api/studio-layout", map[string]any{"action": action, "expectedRevision": revision, "layout": layout}, "", "", true).Code
}

func TestStudioLayoutMigrationStartsLockedAndPreservesRadioState(t *testing.T) {
	a, tr := testApp(t)
	a.store.update(func(st *State) error {
		st.Queue = []Entry{{ID: "queued", TrackID: tr[0].ID}}
		st.PauseHold = true
		st.Settings.Master = .45
		return nil
	})
	b, _ := os.ReadFile(filepath.Join(a.store.dir, "cadastro.json"))
	var raw map[string]json.RawMessage
	json.Unmarshal(b, &raw)
	delete(raw, "studioLayout")
	b, _ = json.Marshal(raw)
	os.WriteFile(filepath.Join(a.store.dir, "cadastro.json"), b, 0600)
	s, e := openStore(a.store.dir)
	if e != nil {
		t.Fatal(e)
	}
	if !s.state.StudioLayout.Locked || len(s.state.StudioLayout.Panels) != 0 || len(s.state.Queue) != 1 || s.state.Queue[0].ID != "queued" || !s.state.PauseHold || s.state.Settings.Master != .45 {
		t.Fatal("legacy upgrade changed programming or unlocked panels")
	}
}
func TestStudioLayoutMoveResizeLockAndResetPersistWithoutChangingPlayback(t *testing.T) {
	a, tr := testApp(t)
	a.store.update(func(st *State) error {
		st.Queue = []Entry{{ID: "pending", TrackID: tr[0].ID}}
		st.ActivePlaybacks["onair"] = PlaybackRecord{EntryID: "onair", TrackID: tr[1].ID, Status: "tocando"}
		return nil
	})
	before := append([]Entry{}, a.store.state.Queue...)
	layout := sampleStudioLayout()
	if status := layoutRequest(t, a, "unlock", 0, layout); status != 200 {
		t.Fatal("cannot unlock", status)
	}
	layout.Panels[1].Width = 620
	layout.Panels[1].Height = 720
	layout.Panels[2].X = 636
	layout.Panels[2].Width = 460
	if status := layoutRequest(t, a, "save", 1, layout); status != 200 {
		t.Fatal("cannot resize", status)
	}
	if status := layoutRequest(t, a, "lock", 2, layout); status != 200 {
		t.Fatal("cannot lock", status)
	}
	if !a.store.state.StudioLayout.Locked || a.store.state.StudioLayout.Panels[1].Width != 620 || !reflect.DeepEqual(before, a.store.state.Queue) || a.store.state.ActivePlaybacks["onair"].Status != "tocando" {
		t.Fatal("layout touched programming")
	}
	s, e := openStore(a.store.dir)
	if e != nil || !s.state.StudioLayout.Locked || s.state.StudioLayout.Revision != 3 || s.state.StudioLayout.Panels[1].Height != 720 {
		t.Fatal("layout not durable", e)
	}
	if status := layoutRequest(t, a, "reset", 3, StudioLayout{}); status != 200 || !a.store.state.StudioLayout.Locked || len(a.store.state.StudioLayout.Panels) != 0 || a.store.state.StudioLayout.Revision != 4 || !reflect.DeepEqual(before, a.store.state.Queue) {
		t.Fatal("reset lost queue or failed to lock")
	}
}
func TestStudioLayoutLockedPanelsRejectStrayResizeAndStaleWindows(t *testing.T) {
	a, _ := testApp(t)
	layout := sampleStudioLayout()
	if status := layoutRequest(t, a, "save", 0, layout); status != 400 {
		t.Fatal("locked default accepted a resize")
	}
	layoutRequest(t, a, "unlock", 0, layout)
	layoutRequest(t, a, "lock", 1, layout)
	before, _ := json.Marshal(a.store.state)
	layout.Panels[1].X = 20
	for _, tc := range []struct {
		action   string
		revision int64
		status   int
	}{{"save", 2, 400}, {"unlock", 0, 409}, {"reset", 1, 409}} {
		status := layoutRequest(t, a, tc.action, tc.revision, layout)
		after, _ := json.Marshal(a.store.state)
		if status != tc.status || string(before) != string(after) {
			t.Fatal("lock/revision guard failed", tc, status)
		}
	}
}
func TestStudioLayoutInvalidBoundsAndIncompletePanelSetsAreAtomic(t *testing.T) {
	a, _ := testApp(t)
	layoutRequest(t, a, "unlock", 0, sampleStudioLayout())
	before, _ := json.Marshal(a.store.state)
	for _, alter := range []func(*StudioLayout){func(l *StudioLayout) { l.Panels = l.Panels[:3] }, func(l *StudioLayout) { l.Panels[0].ID = "unknown" }, func(l *StudioLayout) { l.Panels[1].ID = "player" }, func(l *StudioLayout) { l.Panels[1].X = -1 }, func(l *StudioLayout) { l.Panels[2].Width = 50 }, func(l *StudioLayout) { l.Panels[1].Height = 20 }, func(l *StudioLayout) { l.Panels[3].X = 1400 }, func(l *StudioLayout) { l.Panels[0].Y = 9999 }, func(l *StudioLayout) { l.Panels[2].Z = 1 }, func(l *StudioLayout) { l.Width = 13000 }} {
		candidate := sampleStudioLayout()
		alter(&candidate)
		if status := layoutRequest(t, a, "save", 1, candidate); status != 400 {
			t.Fatal("invalid geometry accepted", candidate)
		}
		after, _ := json.Marshal(a.store.state)
		if string(before) != string(after) {
			t.Fatal("failed geometry changed state")
		}
	}
}
func TestStudioLayoutConcurrentWindowsCannotOverwriteSameRevision(t *testing.T) {
	a, _ := testApp(t)
	layoutRequest(t, a, "unlock", 0, sampleStudioLayout())
	var wg sync.WaitGroup
	statuses := make(chan int, 2)
	for _, height := range []int{700, 800} {
		wg.Add(1)
		go func(h int) {
			defer wg.Done()
			layout := sampleStudioLayout()
			layout.Panels[1].Height = h
			statuses <- layoutRequest(t, a, "save", 1, layout)
		}(height)
	}
	wg.Wait()
	close(statuses)
	counts := map[int]int{}
	for status := range statuses {
		counts[status]++
	}
	if counts[200] != 1 || counts[409] != 1 || a.store.state.StudioLayout.Revision != 2 {
		t.Fatal("concurrent edits overwrote each other", counts)
	}
}
func TestStudioLayoutRequiresSessionAndSameOrigin(t *testing.T) {
	a, _ := testApp(t)
	body := map[string]any{"action": "reset", "expectedRevision": 0}
	if r := request(t, a, "POST", "/api/studio-layout", body, "", "", false); r.Code != 401 {
		t.Fatal("unauthenticated layout write")
	}
	if r := request(t, a, "POST", "/api/studio-layout", body, "https://example.com", "", true); r.Code != 403 {
		t.Fatal("external origin changed layout")
	}
}

func TestStudioLayoutRepeatedLockCannotChangeProtectedGeometry(t *testing.T) {
	a, _ := testApp(t)
	layout := sampleStudioLayout()
	layoutRequest(t, a, "unlock", 0, layout)
	layoutRequest(t, a, "lock", 1, layout)
	before := append([]PanelGeometry{}, a.store.state.StudioLayout.Panels...)
	layout.Panels[1].X = 25
	if status := layoutRequest(t, a, "lock", 2, layout); status != 200 || !a.store.state.StudioLayout.Locked || !reflect.DeepEqual(before, a.store.state.StudioLayout.Panels) {
		t.Fatal("repeated lock moved a protected panel", status)
	}
}
