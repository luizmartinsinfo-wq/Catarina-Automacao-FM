package main

import "testing"

func TestV1133IndependentGradePlacementRules(t *testing.T) {
	st := defaults()
	st.Tracks = []Track{{ID: "commercial", Kind: "commercial"}, {ID: "song", Kind: "music"}, {ID: "jingle", Kind: "jingle"}}
	if checkGradePlacement(&st, "musical", "commercial") != nil || checkGradePlacement(&st, "commercial", "song") != nil {
		t.Fatal("legacy settings should remain permissive")
	}
	st.Settings.AllowCommercialInMusic = false
	if checkGradePlacement(&st, "musical", "commercial") == nil {
		t.Fatal("commercial entered musical block")
	}
	if checkGradePlacement(&st, "commercial", "song") != nil {
		t.Fatal("one setting incorrectly restricted the other")
	}
	st.Settings.AllowMusicInCommercial = false
	if checkGradePlacement(&st, "commercial", "song") == nil {
		t.Fatal("song entered commercial block")
	}
	for _, block := range []string{"commercial", "musical"} {
		if checkGradePlacement(&st, block, "jingle") != nil {
			t.Fatal("vinheta should be allowed in both blocks", block)
		}
	}
}

func TestV1133GradeRulesRejectManualInsertion(t *testing.T) {
	a, tracks := testApp(t)
	owner := "rules-owner-123456789"
	request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true)
	if err := a.store.update(func(st *State) error {
		st.Settings.AllowCommercialInMusic = false
		st.Settings.AllowMusicInCommercial = false
		st.Tracks[1].Kind = "commercial"
		st.Queue = []Entry{{ID: "music-slot", TrackID: tracks[0].ID, BlockID: "music-block", BlockKind: "musical", BlockName: "Música"}, {ID: "ad-slot", TrackID: tracks[1].ID, BlockID: "ad-block", BlockKind: "commercial", BlockName: "Comerciais"}}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	for _, tc := range []struct{ file, after string }{{tracks[1].ID, "music-slot"}, {tracks[0].ID, "ad-slot"}} {
		resp := request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "trackIds": []string{tc.file}, "afterId": tc.after}, "", owner, true)
		if resp.Code == 200 || len(a.store.state.Queue) != 2 {
			t.Fatalf("rule bypassed during manual insertion: %s", resp.Body.String())
		}
	}
}
