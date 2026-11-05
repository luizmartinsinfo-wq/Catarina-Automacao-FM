package main

import (
	"encoding/json"
	"testing"
)

func TestChorusResolvesAutomaticMusicWithoutConsumingTheSong(t *testing.T) {
	s, _ := fixture(t)
	err := s.update(func(st *State) error {
		st.Queue = []Entry{{ID: uid(), TrackID: "@REFRAO"}, {ID: uid(), TrackID: "@MUSICA"}}
		return nil
	})
	if err != nil {
		t.Fatal(err)
	}
	clip, err := s.resolveEntry(&s.state, "@REFRAO", false)
	if err != nil {
		t.Fatal(err)
	}
	if !clip.IsChorus || clip.Kind != "jingle" || clip.Edit == nil || clip.Edit.Out-clip.Edit.In < 3 {
		t.Fatalf("invalid teaser: %+v", clip)
	}
	if len(s.state.Queue) != 2 || s.state.Queue[1].SelectedTrackID != clip.ID {
		t.Fatalf("next musical placeholder was not linked: %+v", s.state.Queue)
	}
	clip2, err := s.resolveEntry(&s.state, "@REFRAO", false)
	if err != nil || clip2.ID != clip.ID {
		t.Fatalf("song changed after preparation: %+v %v", clip2, err)
	}
}

func TestChorusSkipsJingleToFindUpcomingSongButNotPause(t *testing.T) {
	s, tracks := fixture(t)
	err := s.update(func(st *State) error {
		st.Queue = []Entry{{ID: uid(), TrackID: "@REFRAO"}, {ID: uid(), TrackID: "@VINHETA"}, {ID: uid(), TrackID: tracks[1].ID}}
		return nil
	})
	if err != nil {
		t.Fatal(err)
	}
	clip, err := s.resolveEntry(&s.state, "@REFRAO", false)
	if err != nil || clip.ID != tracks[1].ID {
		t.Fatalf("should preview first future song across jingles: %+v %v", clip, err)
	}
	s.state.Queue[1].TrackID = "@PAUSA"
	if _, err := s.resolveEntry(&s.state, "@REFRAO", false); err == nil {
		t.Fatal("preview should not cross an operator pause")
	}
}

func TestChorusUsesSavedCueAndSuppressesFullSongStamp(t *testing.T) {
	s, tracks := fixture(t)
	err := s.update(func(st *State) error {
		for i := range st.Tracks {
			if st.Tracks[i].ID == tracks[1].ID {
				st.Tracks[i].Duration = 140
				st.Tracks[i].Chorus = &AudioChorus{Start: 71, Length: 18}
				st.Tracks[i].Stamp = &AudioStamp{TrackID: tracks[2].ID, At: 8, Gain: 1, Duck: 0.5}
			}
		}
		st.Queue = []Entry{{ID: uid(), TrackID: "@REFRAO"}, {ID: uid(), TrackID: tracks[1].ID}}
		return nil
	})
	if err != nil {
		t.Fatal(err)
	}
	clip, err := s.resolveEntry(&s.state, "@REFRAO", false)
	if err != nil {
		t.Fatal(err)
	}
	if clip.Edit.In != 71 || clip.Edit.Out != 89 || clip.Stamp != nil || !clip.IsChorus {
		t.Fatalf("incorrect saved teaser: %+v", clip)
	}
	full, ok := s.trackLocked(tracks[1].ID)
	if !ok || full.Chorus == nil || full.Stamp == nil || full.Kind != "music" {
		t.Fatal("preparing chorus modified the original song")
	}
}

func TestChorusKeepsSavedCueWhenCatalogDurationIsStale(t *testing.T) {
	s, tracks := fixture(t)
	// Simulate a previously validated MP3 marker followed by a stale duration
	// estimate. The media player will clamp against the actual metadata.
	for i := range s.state.Tracks {
		if s.state.Tracks[i].ID == tracks[1].ID {
			s.state.Tracks[i].Duration = 65
			s.state.Tracks[i].Chorus = &AudioChorus{Start: 71, Length: 18}
		}
	}
	s.state.Queue = []Entry{{ID: uid(), TrackID: "@REFRAO"}, {ID: uid(), TrackID: tracks[1].ID}}
	clip, err := s.resolveEntry(&s.state, "@REFRAO", false)
	if err != nil {
		t.Fatalf("stale catalog metadata must not reject a saved chorus: %v", err)
	}
	if clip.Edit.In != 71 || clip.Edit.Out != 89 {
		t.Fatalf("saved cue changed: %+v", clip.Edit)
	}
}

func TestPrepareChorusHTTPBindsFutureMusicBeforeTake(t *testing.T) {
	a, _ := testApp(t)
	owner := "v34-chorus-prepare-test"
	if response := request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true); response.Code != 200 {
		t.Fatal(response.Body.String())
	}
	err := a.store.update(func(st *State) error {
		st.Queue = []Entry{{ID: uid(), TrackID: "@REFRAO"}, {ID: uid(), TrackID: "@MUSICA"}}
		return nil
	})
	if err != nil {
		t.Fatal(err)
	}
	id := a.store.state.Queue[0].ID
	response := request(t, a, "POST", "/api/chorus/prepare", map[string]string{"entryId": id}, "", owner, true)
	if response.Code != 200 {
		t.Fatal(response.Body.String())
	}
	var preview struct {
		TrackID string  `json:"trackId"`
		Start   float64 `json:"start"`
	}
	if err := json.Unmarshal(response.Body.Bytes(), &preview); err != nil {
		t.Fatal(err)
	}
	if preview.TrackID == "" || a.store.state.Queue[1].SelectedTrackID != preview.TrackID || len(a.store.state.Queue) != 2 {
		t.Fatalf("preparation removed or changed song: %+v", a.store.state.Queue)
	}
	response = request(t, a, "POST", "/api/take", map[string]any{"onlyMusic": false}, "", owner, true)
	if response.Code != 200 {
		t.Fatal(response.Body.String())
	}
	var taken struct {
		Track Track `json:"track"`
	}
	if err := json.Unmarshal(response.Body.Bytes(), &taken); err != nil {
		t.Fatal(err)
	}
	if taken.Track.ID != preview.TrackID || !taken.Track.IsChorus || len(a.store.state.Queue) != 1 {
		t.Fatalf("did not play prepared teaser: %+v", taken.Track)
	}
}
