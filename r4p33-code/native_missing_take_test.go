package main

import (
	"encoding/json"
	"os"
	"testing"
)

// A MAPA can contain multiple missing TXT codes and stale catalog entries.
// Prefetch must consume each as an auditable missing item, then hand over the
// next real audio without waiting for the currently playing song to end.
func TestNativeOverlapSkipsMissingSequenceAndRespectsPause(t *testing.T) {
	a, tracks := testApp(t)
	owner := "native-missing-take-test"
	if r := request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true); r.Code != 200 {
		t.Fatalf("lease: %d %s", r.Code, r.Body.String())
	}
	if err := os.Remove(tracks[1].Path); err != nil {
		t.Fatal(err)
	}
	entries := []Entry{
		{ID: "missing-culture", TrackID: "@PENDENTE:APOIOCULT"},
		{ID: "missing-hour", TrackID: "@PENDENTE:SINALDAHORA"},
		{ID: "empty-slot", TrackID: "@VAZIO:00:00"},
		{ID: "removed-file", TrackID: tracks[1].ID},
		{ID: "removed-catalog", TrackID: "deleted-catalog-track-id"},
		{ID: "real-audio", TrackID: tracks[0].ID},
		{ID: "pause", TrackID: "@PAUSA"},
		{ID: "after-pause", TrackID: tracks[2].ID},
	}
	if err := a.store.update(func(st *State) error {
		st.Queue = entries
		return nil
	}); err != nil {
		t.Fatal(err)
	}

	for i, want := range entries[:6] {
		result := request(t, a, "POST", "/api/take", map[string]any{
			"nativeOfficial": true, "allowOverlap": true, "expectedEntryId": want.ID,
		}, "", owner, true)
		if result.Code != 200 {
			t.Fatalf("take %d (%s): %d %s", i, want.ID, result.Code, result.Body.String())
		}
		var body struct {
			Entry Entry `json:"entry"`
			Track Track `json:"track"`
		}
		if err := json.Unmarshal(result.Body.Bytes(), &body); err != nil {
			t.Fatal(err)
		}
		kind := "missing"
		if i == 5 {
			kind = "music"
		}
		if body.Entry.ID != want.ID || body.Track.Kind != kind {
			t.Fatalf("take %d: expected %s/%s, got %s/%s", i, want.ID, kind, body.Entry.ID, body.Track.Kind)
		}
		if len(a.store.state.Queue) != len(entries)-i-1 {
			t.Fatalf("take %d consumed wrong entries: %d remain", i, len(a.store.state.Queue))
		}
	}
	before := len(a.store.state.Queue)
	if r := request(t, a, "POST", "/api/take", map[string]any{
		"nativeOfficial": true, "allowOverlap": true, "expectedEntryId": "pause",
	}, "", owner, true); r.Code != 409 {
		t.Fatalf("PAUSA unexpectedly consumed during overlap: %d", r.Code)
	}
	if len(a.store.state.Queue) != before || a.store.state.Queue[0].TrackID != "@PAUSA" {
		t.Fatal("PAUSA or following audio was removed")
	}
}
