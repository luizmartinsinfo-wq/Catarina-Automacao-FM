package main

import (
	"testing"
)

func TestV37SeparateVoiceLevelDefaultsAndCanBeSaved(t *testing.T) {
	a, _ := testApp(t)
	if a.store.state.Settings.VoiceVolume != 1 {
		t.Fatal("voice/TTS should start at 100%, preserving older installations")
	}
	s := a.store.state.Settings
	s.VoiceVolume = 0.35
	s.Bed = 0.22
	s.ButtonsVolume = 0.6
	s.CueVolume = 0.4
	r := request(t, a, "POST", "/api/settings", s, "", "", true)
	if r.Code != 200 {
		t.Fatalf("cannot save independent mixer channels: %s", r.Body.String())
	}
	reloaded, err := openStore(a.store.dir)
	if err != nil {
		t.Fatal(err)
	}
	got := reloaded.state.Settings
	if got.VoiceVolume != .35 || got.Bed != .22 || got.ButtonsVolume != .6 || got.CueVolume != .4 {
		t.Fatalf("independent mixer values were not retained: %+v", got)
	}
	s.VoiceVolume = -0.1
	if r = request(t, a, "POST", "/api/settings", s, "", "", true); r.Code != 400 {
		t.Fatal("invalid negative voice gain accepted")
	}
}
