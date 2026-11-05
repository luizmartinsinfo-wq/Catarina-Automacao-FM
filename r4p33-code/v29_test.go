package main

import (
	"testing"
)

func TestV29TransitionMarkersAndDefaults(t *testing.T) {
	s := defaults().Settings
	if !validSettings(s) || s.Crossfade <= 0 || s.ChorusSeconds < 3 {
		t.Fatal("invalid v0.29 defaults")
	}
	s.OfficialDevice, s.ButtonsDevice, s.CueDevice = "same-board", "same-board", "same-board"
	if !validSettings(s) {
		t.Fatal("sharing one audio output must be supported")
	}
	trackLength := 180.0
	inFade, outFade := 0.3, 1.3
	edit := &AudioEdit{Gain: 1, In: 5, Out: 150, Segue: 145, FadeIn: &inFade, FadeOut: &outFade}
	if err := validateAudioEdit(edit, trackLength); err != nil {
		t.Fatal(err)
	}
	edit.Segue = 151
	if validateAudioEdit(edit, trackLength) == nil {
		t.Fatal("segue marker beyond end should be invalid")
	}
	if validateAudioChorus(&AudioChorus{Start: 70, Length: 25}, trackLength) != nil || validateAudioChorus(&AudioChorus{Start: 170, Length: 25}, trackLength) == nil {
		t.Fatal("chorus boundaries not validated")
	}
}

func TestV29ChorusResolvesNextMusicalTrack(t *testing.T) {
	s, tracks := fixture(t)
	if !reservedCode("REFRAO") || !isCommand("@REFRAO") {
		t.Fatal("chorus command not recognized")
	}
	err := s.update(func(st *State) error {
		for i := range st.Tracks {
			if st.Tracks[i].ID == tracks[1].ID {
				st.Tracks[i].Duration = 150
				st.Tracks[i].Chorus = &AudioChorus{Start: 65, Length: 18}
			}
		}
		st.Queue = []Entry{{ID: uid(), TrackID: "@REFRAO"}, {ID: uid(), TrackID: tracks[1].ID}, {ID: uid(), TrackID: tracks[2].ID}}
		return nil
	})
	if err != nil {
		t.Fatal(err)
	}
	clip, err := s.resolveEntry(&s.state, "@REFRAO", false)
	if err != nil {
		t.Fatal(err)
	}
	if clip.ID != tracks[1].ID || clip.Kind != "jingle" || clip.Edit == nil || clip.Edit.In != 65 || clip.Edit.Out != 83 {
		t.Fatalf("wrong chorus clip resolved: %+v", clip)
	}
	if s.state.Queue[1].TrackID != tracks[1].ID {
		t.Fatal("resolving a chorus must not consume the upcoming full song")
	}
}

func TestV29OverlapDoesNotConsumePausesOrChangedEntries(t *testing.T) {
	a, tracks := testApp(t)
	owner := "v29-window-123456789"
	if response := request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true); response.Code != 200 {
		t.Fatal(response.Body.String())
	}
	_ = a.store.update(func(st *State) error {
		st.Queue = []Entry{{ID: uid(), TrackID: "@PAUSA"}, {ID: uid(), TrackID: tracks[0].ID}}
		return nil
	})
	head := a.store.state.Queue[0].ID
	req := map[string]any{"allowOverlap": true, "expectedEntryId": head}
	if response := request(t, a, "POST", "/api/take", req, "", owner, true); response.Code != 409 || len(a.store.state.Queue) != 2 {
		t.Fatal("overlap must not skip PAUSA", response.Body.String())
	}
	_ = a.store.update(func(st *State) error { st.Queue = []Entry{{ID: uid(), TrackID: tracks[0].ID}}; return nil })
	if response := request(t, a, "POST", "/api/take", req, "", owner, true); response.Code != 409 || len(a.store.state.Queue) != 1 {
		t.Fatal("overlap must reject stale queue head", response.Body.String())
	}
}
