package main

import (
	"context"
	"strings"
	"testing"
)

func TestV16TemperatureOnlyRoundsSpokenWords(t *testing.T) {
	for _, tc := range []struct {
		value float64
		want  string
	}{{17.5, "18 graus"}, {16.5, "17 graus"}, {23.5, "24 graus"}, {1.2, "1 grau"}, {-1.5, "-2 graus"}} {
		if got := spokenTemperature(&tc.value); got != tc.want {
			t.Errorf("%v: %q, want %q", tc.value, got, tc.want)
		}
	}
}

func TestV16TemplateScriptAndFlexibleRegistration(t *testing.T) {
	store, e := openStore(t.TempDir())
	if e != nil {
		t.Fatal(e)
	}
	if len(store.state.SmartScripts) == 0 || store.state.SmartAuto.Enabled {
		t.Fatal("smart DJ must start with a script and automatic off")
	}
	custom := SmartScript{ID: "minuto-pet", Code: "DROP_PET", Name: "Minuto Pet", Mode: "template", Policy: "fresh", Text: "Catarina FM: proteja seus animais do calor."}
	if e = store.update(func(st *State) error {
		if err := validateSmartScript(st, custom); err != nil {
			return err
		}
		st.SmartScripts = append(st.SmartScripts, custom)
		return nil
	}); e != nil {
		t.Fatal(e)
	}
	store2, e := openStore(store.dir)
	if e != nil {
		t.Fatal(e)
	}
	if _, ok := findSmartScript(&store2.state, custom.ID); !ok {
		t.Fatal("custom script was not persisted")
	}
	store2.state.TTSPresets = []TTSPreset{{ID: "voz", Name: "Voz", Provider: "google", Voice: "Kore", Speed: 1}}
	store2.state.SpeechAutomation.DefaultPresetID = "voz"
	a := &App{store: store2}
	draft, e := a.smartDraft(context.Background(), store2.state, custom)
	if e != nil {
		t.Fatal(e)
	}
	if draft.Text != custom.Text || draft.PresetID != "voz" {
		t.Fatalf("draft: %+v", draft)
	}
	upcoming := Track{ID: "m1", Kind: "music", Artist: "Panda", Title: "Calcinha de Renda"}
	store2.state.Tracks = []Track{upcoming}
	store2.state.Queue = []Entry{{ID: "q1", TrackID: "m1"}}
	store2.state.Played = []PlaybackRecord{{EntryID: "p1", Kind: "music", Title: "Bruno e Marrone - Dormi na Praça", Status: "fim"}}
	music := SmartScript{ID: "teste-musical", Code: "DROP_TESTE", Name: "Teste", Mode: "template", Policy: "fresh", Text: "Você ouviu {{ultimas_musicas}}. Vem {{proxima_musica}}."}
	draft, e = a.smartDraft(context.Background(), store2.state, music)
	if e != nil {
		t.Fatal(e)
	}
	if !strings.Contains(draft.Text, "Bruno e Marrone, com Dormi na Praça") || !strings.Contains(draft.Text, "Panda, com Calcinha de Renda") {
		t.Fatal("wrong music context", draft.Text)
	}
	bad := SmartScript{ID: "x", Name: "X", Mode: "template", Text: "{{inexistente}}"}
	if validateSmartScript(&store2.state, bad) == nil {
		t.Fatal("unknown placeholder accepted")
	}
}

func TestV16AutoOnlyBetweenSongsAndOncePerInterval(t *testing.T) {
	store, e := openStore(t.TempDir())
	if e != nil {
		t.Fatal(e)
	}
	store.state.SmartAuto = SmartAuto{Enabled: true, Interval: 2, ScriptID: "musical"}
	store.state.Tracks = []Track{{ID: "m1", Kind: "music", Title: "Artista - Música"}, {ID: "c1", Kind: "commercial", Title: "Comercial"}}
	store.state.Queue = []Entry{{ID: "q1", TrackID: "m1"}}
	if smartAutoReady(&store.state) {
		t.Fatal("auto should wait for completed songs")
	}
	for i, id := range []string{"exec1", "exec2"} {
		store.mu.Lock()
		if e = store.eventLocked(Event{Action: "inicio", Channel: "programa", EntryID: id, TrackID: "m1", Kind: "music"}); e != nil {
			t.Fatal(e)
		}
		if e = store.eventLocked(Event{Action: "fim", Channel: "programa", EntryID: id, TrackID: "m1", Kind: "music"}); e != nil {
			t.Fatal(e)
		}
		store.mu.Unlock()
		if i == 0 && store.state.SmartAuto.Pending {
			t.Fatal("too early")
		}
	}
	if !store.state.SmartAuto.Pending || !smartAutoReady(&store.state) {
		t.Fatal("missing pending drop")
	}
	store.state.Queue = []Entry{{ID: "ad", TrackID: "c1"}}
	if smartAutoReady(&store.state) {
		t.Fatal("must not preempt commercial")
	}
	store.state.Queue = []Entry{{ID: "q1", TrackID: "m1"}}
	store.state.PauseHold = true
	if smartAutoReady(&store.state) {
		t.Fatal("must respect pause hold")
	}
	store.state.PauseHold = false
	if !smartAutoReady(&store.state) {
		t.Fatal("must resume after hold")
	}
}
