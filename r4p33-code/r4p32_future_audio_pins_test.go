package main

import (
	"os"
	"path/filepath"
	"slices"
	"strings"
	"testing"
	"time"
)

func futureGradeForPinnedTest(t *testing.T, text string) (*App, string, PlanWindowBlock) {
	t.Helper()
	a, _ := testApp(t)
	grade := makeTXTFolder(t, a.store.dir, "GRADE", "SABADO", text)
	if err := a.store.update(func(st *State) error {
		st.Settings.TextPlanEnabled, st.Settings.TextPlanPath = true, grade
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	file := filepath.Join(grade, "SABADO.txt")
	when := time.Date(2026, 11, 7, 18, 0, 0, 0, time.FixedZone("BRT", -3*3600))
	view := a.store.planWindow(when, 24)
	if len(view.Blocks) == 0 {
		t.Fatal("future GRADE was not loaded", view.Warnings)
	}
	return a, file, view.Blocks[0]
}

func TestR4P32ReorderSameMUSICACommandsKeepsConcreteSongs(t *testing.T) {
	a, file, before := futureGradeForPinnedTest(t, "19:00 MUSICA, MUSICA, MUSICA\n")
	if len(before.ChosenTrackIDs) != 3 || before.ChosenTrackIDs[0] == "" || before.ChosenTrackIDs[1] == "" {
		t.Fatal("the future GRADE should preselect existing songs", before.ChosenTrackIDs)
	}
	choices := slices.Clone(before.ChosenTrackIDs)
	choices[0], choices[1] = choices[1], choices[0]
	r := request(t, a, "POST", "/api/plan-block/edit", map[string]any{
		"source": "GRADE", "at": before.At, "revision": before.Revision,
		"codes": before.Codes, "chosenTrackIds": choices,
	}, "", "", true)
	if r.Code != 200 {
		t.Fatalf("identical TXT references still need to support audio moves: %d %s", r.Code, r.Body.String())
	}
	contents, _ := os.ReadFile(file)
	if !strings.Contains(string(contents), "19:00 MUSICA, MUSICA, MUSICA") {
		t.Fatal("operator reorder must preserve the automatic TXT references", string(contents))
	}
	when := time.Date(2026, 11, 7, 18, 0, 0, 0, time.FixedZone("BRT", -3*3600))
	after := a.store.planWindow(when, 24)
	if !slices.Equal(after.Blocks[0].ChosenTrackIDs, choices) {
		t.Fatalf("manual reorder chose different songs: got %v want %v", after.Blocks[0].ChosenTrackIDs, choices)
	}
	reopened, err := openStore(a.store.dir)
	if err != nil {
		t.Fatal(err)
	}
	reloaded := reopened.planWindow(when, 24)
	if !slices.Equal(reloaded.Blocks[0].ChosenTrackIDs, choices) {
		t.Fatal("chosen titles were lost after restart")
	}
	if len(reopened.state.PlanChoicePins) != 1 {
		t.Fatal("manual choices should be pinned only for the edited calendar day")
	}
}

func TestR4P32ReorderMixedCodeKeepsAllOtherSelections(t *testing.T) {
	a, tracks := testApp(t)
	grade := makeTXTFolder(t, a.store.dir, "GRADE", "SABADO", "19:00 MUSICA, "+tracks[0].Code+", MUSICA, MUSICA\n")
	if err := a.store.update(func(st *State) error {
		st.Settings.TextPlanEnabled, st.Settings.TextPlanPath = true, grade
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	when := time.Date(2026, 11, 7, 18, 0, 0, 0, time.FixedZone("BRT", -3*3600))
	before := a.store.planWindow(when, 24).Blocks[0]
	if len(before.Codes) != 4 || before.ChosenTrackIDs[0] == "" {
		t.Fatal("unexpected fixture", before)
	}
	codes := slices.Clone(before.Codes)
	code := codes[0]
	codes = append(codes[1:], code)
	choices := slices.Clone(before.ChosenTrackIDs)
	chosen := choices[0]
	choices = append(choices[1:], chosen)
	r := request(t, a, "POST", "/api/plan-block/edit", map[string]any{
		"source": "GRADE", "at": before.At, "revision": before.Revision,
		"codes": codes, "chosenTrackIds": choices,
	}, "", "", true)
	if r.Code != 200 {
		t.Fatalf("future drag failed: %d %s", r.Code, r.Body.String())
	}
	after := a.store.planWindow(when, 24).Blocks[0]
	if !slices.Equal(after.Codes, codes) || !slices.Equal(after.ChosenTrackIDs, choices) {
		t.Fatalf("songs changed after drag: codes=%v choices=%v", after.Codes, after.ChosenTrackIDs)
	}
	// An explicit external TXT change invalidates the dated pin safely.
	if err := os.WriteFile(filepath.Join(grade, "SABADO.txt"), []byte("19:00 MUSICA, MUSICA\n"), 0600); err != nil {
		t.Fatal(err)
	}
	modified := a.store.planWindow(when, 24).Blocks[0]
	if len(modified.ChosenTrackIDs) != 2 || slices.Equal(modified.ChosenTrackIDs, choices[:2]) && slices.Equal(modified.TrackIDs, after.TrackIDs[:2]) {
		t.Fatal("external TXT change should not reuse an incompatible pin", modified)
	}
}

func TestR4P32RejectUnrequestedSongReplacement(t *testing.T) {
	a, _, before := futureGradeForPinnedTest(t, "19:00 MUSICA, MUSICA\n")
	r := request(t, a, "POST", "/api/plan-block/edit", map[string]any{
		"source": "GRADE", "at": before.At, "revision": before.Revision,
		"codes": before.Codes, "chosenTrackIds": []string{"unknown-audio", "unknown-audio"},
	}, "", "", true)
	if r.Code != 409 || len(a.store.state.PlanChoicePins) != 0 {
		t.Fatalf("bad titles were pinned: HTTP %d %s", r.Code, r.Body.String())
	}
}
