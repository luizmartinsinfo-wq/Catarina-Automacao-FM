package main

import (
	"os"
	"path/filepath"
	"slices"
	"testing"
	"time"
)

func TestR4P35TemporaryGradeDoesNotRewriteOfficialTXT(t *testing.T) {
	for _, source := range []string{"GRADE", "MAPA"} {
		t.Run(source, func(t *testing.T) {
			a, tracks := testApp(t)
			when := time.Now().In(time.Local).Add(3 * time.Hour).Truncate(time.Minute)
			dir := t.TempDir()
			name := when.Format("02-01-2006") + ".txt"
			if source == "MAPA" {
				name = "MAPA.txt"
				if err := a.store.update(func(st *State) error {
					for i := range st.Tracks {
						st.Tracks[i].Kind = "commercial"
					}
					return nil
				}); err != nil {
					t.Fatal(err)
				}
			}
			file := filepath.Join(dir, name)
			original := []byte(when.Format("15:04") + " " + tracks[0].Code + ", " + tracks[1].Code + "\n")
			if err := os.WriteFile(file, original, 0600); err != nil {
				t.Fatal(err)
			}
			if err := a.store.update(func(st *State) error {
				st.Settings.TextPlanEnabled, st.Settings.MapPlanEnabled = source == "GRADE", source == "MAPA"
				st.Settings.TextPlanPath, st.Settings.MapPlanPath = dir, dir
				st.Settings.PlanHours = 24
				return nil
			}); err != nil {
				t.Fatal(err)
			}
			owner := "r4p35-temporary-test-window"
			if r := request(t, a, "POST", "/api/lease", map[string]any{"owner": owner}, "", "", true); r.Code != 200 {
				t.Fatal("lease", r.Body.String())
			}
			getBlock := func() PlanWindowBlock {
				t.Helper()
				blocks := a.store.planWindow(time.Now(), 24).Blocks
				for _, block := range blocks {
					if block.Source == source && block.At == when.Format(time.RFC3339) {
						return block
					}
				}
				t.Fatalf("future %s block not found: %+v", source, blocks)
				return PlanWindowBlock{}
			}
			before := getBlock()
			if before.Temporary || before.LiveRevision != before.Revision {
				t.Fatalf("original must not look temporary: %+v", before)
			}
			updated := []string{tracks[1].Code, tracks[0].Code}
			sel := []string{"", ""}
			body := map[string]any{
				"source": source, "at": before.At, "revision": before.Revision,
				"liveRevision": before.LiveRevision, "codes": updated, "chosenTrackIds": sel,
				"hardStart": false,
			}
			if r := request(t, a, "POST", "/api/plan-block/live-edit", body, "", owner, true); r.Code != 200 {
				t.Fatal("live edit", r.Code, r.Body.String())
			}
			if bytes, err := os.ReadFile(file); err != nil || string(bytes) != string(original) {
				t.Fatalf("original %s rewritten: %q %v", source, bytes, err)
			}
			files, _ := os.ReadDir(dir)
			if len(files) != 1 {
				t.Fatalf("unexpected backup/TXT file created: %d", len(files))
			}
			after := getBlock()
			if !after.Temporary || after.LiveRevision == after.Revision || !slices.Equal(after.Codes, updated) ||
				!slices.Equal(after.TrackIDs, []string{tracks[1].ID, tracks[0].ID}) {
				t.Fatalf("on-air override not in preview: %+v", after)
			}
			var loaded TextPlanStatus
			if source == "GRADE" {
				loaded = a.store.loadTextPlan(dir, true, when)
			} else {
				loaded = a.store.loadMapPlan(dir, true, when)
			}
			found := false
			for _, block := range loaded.Blocks {
				if block.ID == before.ScheduleID && slices.Equal(block.TrackIDs, []string{tracks[1].ID, tracks[0].ID}) {
					found = true
				}
			}
			if !found {
				t.Fatal("scheduler did not receive temporary order")
			}
			// A stale editor must not overwrite another operator action.
			if r := request(t, a, "POST", "/api/plan-block/live-edit", body, "", owner, true); r.Code != 409 {
				t.Fatal("stale browser change accepted", r.Code, r.Body.String())
			}
			reset := map[string]any{"action": "reset", "source": source, "at": after.At,
				"revision": after.Revision, "liveRevision": after.LiveRevision}
			if r := request(t, a, "POST", "/api/plan-block/live-edit", reset, "", owner, true); r.Code != 200 {
				t.Fatal("reset failed", r.Code, r.Body.String())
			}
			recovered := getBlock()
			if recovered.Temporary || !slices.Equal(recovered.Codes, []string{tracks[0].Code, tracks[1].Code}) {
				t.Fatalf("TXT original not restored: %+v", recovered)
			}
			if bytes, err := os.ReadFile(file); err != nil || string(bytes) != string(original) {
				t.Fatal("reset changed source TXT", string(bytes), err)
			}
		})
	}
}

func TestR4P35ExternalMakerUpdateInvalidatesTemporaryChange(t *testing.T) {
	a, tracks := testApp(t)
	when := time.Now().In(time.Local).Add(3 * time.Hour).Truncate(time.Minute)
	dir := t.TempDir()
	file := filepath.Join(dir, when.Format("02-01-2006")+".txt")
	text := when.Format("15:04") + " " + tracks[0].Code + ", " + tracks[1].Code + "\n"
	if err := os.WriteFile(file, []byte(text), 0600); err != nil {
		t.Fatal(err)
	}
	if err := a.store.update(func(st *State) error {
		st.Settings.TextPlanPath, st.Settings.TextPlanEnabled = dir, true
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	owner := "r4p35-maker-invalidation"
	if r := request(t, a, "POST", "/api/lease", map[string]any{"owner": owner}, "", "", true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	blocks := a.store.planWindow(time.Now(), 24).Blocks
	var block PlanWindowBlock
	for _, b := range blocks {
		if b.Source == "GRADE" {
			block = b
			break
		}
	}
	if block.Source == "" {
		t.Fatal("GRADE not displayed")
	}
	body := map[string]any{"source": "GRADE", "at": block.At, "revision": block.Revision,
		"liveRevision": block.LiveRevision, "codes": []string{tracks[1].Code, tracks[0].Code},
		"chosenTrackIds": []string{"", ""}}
	if r := request(t, a, "POST", "/api/plan-block/live-edit", body, "", owner, true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	// Only the Maker changes the physical TXT in this test.
	if err := os.WriteFile(file, []byte(when.Format("15:04")+" "+tracks[2].Code+"\n"), 0600); err != nil {
		t.Fatal(err)
	}
	for _, b := range a.store.planWindow(time.Now(), 24).Blocks {
		if b.Source == "GRADE" {
			if b.Temporary || !slices.Equal(b.Codes, []string{tracks[2].Code}) || !slices.Equal(b.TrackIDs, []string{tracks[2].ID}) {
				t.Fatalf("a newer Maker TXT must take precedence: %+v", b)
			}
			return
		}
	}
	t.Fatal("updated block missing")
}

func TestR4P35PlayoutLoadsLiveOrderButNotDiskOrder(t *testing.T) {
	for _, hard := range []bool{false, true} {
		name := "soft"
		if hard { name = "hard" }
		t.Run(name, func(t *testing.T) {
			store, tracks := fixture(t)
			when := time.Now().In(time.Local).Add(2 * time.Hour).Truncate(time.Minute)
			dir := t.TempDir()
			file := filepath.Join(dir, when.Format("02-01-2006")+".txt")
			prefix := ""
			if hard { prefix = "!" }
			original := []byte(prefix + when.Format("15:04") + " " + tracks[0].Code + ", " + tracks[1].Code + "\n")
			if err := os.WriteFile(file, original, 0600); err != nil { t.Fatal(err) }
			if err := store.update(func(st *State) error {
				st.Settings.TextPlanPath, st.Settings.TextPlanEnabled = dir, true
				return nil
			}); err != nil { t.Fatal(err) }
			status := store.loadTextPlan(dir, true, when)
			var slot Schedule
			for _, item := range status.Blocks {
				if item.At == when.Format("15:04") && slices.Contains(item.Days,int(when.Weekday())) {
					slot = item
					break
				}
			}
			if slot.ID == "" { t.Fatal("slot missing") }
			key := slot.ID+"/"+when.Format("2006-01-02")
			store.mu.Lock()
			store.livePlanEdits=map[string]livePlanEdit{key:{
				Source:"GRADE",File:file,BaseRevision:txtRevision(original),
				Codes:[]string{tracks[1].Code,tracks[0].Code},
				References:[]string{tracks[1].ID,tracks[0].ID},
				Selected:[]string{"",""},
			}}
			store.mu.Unlock()
			var err error
			if hard {
				_, _, err = store.dueAll(when)
			} else {
				_, err = store.feedTXT(time.Now())
			}
			if err != nil { t.Fatal(err) }
			if len(store.state.Queue)<2 || store.state.Queue[0].TrackID!=tracks[1].ID ||
				store.state.Queue[1].TrackID!=tracks[0].ID {
				t.Fatalf("runtime did not honor temporary song order: %+v",store.state.Queue)
			}
			bytes,err:=os.ReadFile(file)
			if err!=nil || string(bytes)!=string(original) { t.Fatal("playout wrote to TXT",err) }
		})
	}
}
