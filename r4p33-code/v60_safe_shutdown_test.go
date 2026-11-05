package main

import (
	"encoding/json"
	"os"
	"path/filepath"
	"testing"
)

func TestV60JinglesDefaultToImmediateFullVolume(t *testing.T) {
	got := defaultAudioTransitions().Jingle
	if got != (AudioTransition{}) {
		t.Fatalf("vinhetas precisam iniciar sem fade/crossfade por padrão: %+v", got)
	}
}

func TestV60OnlyPreviousJingleDefaultsAreMigrated(t *testing.T) {
	old := AudioTransition{Crossfade: .3, FadeIn: .05, FadeOut: .2}
	custom := AudioTransition{Crossfade: .6, FadeIn: .4, FadeOut: .8}
	for _, tt := range []struct {
		name string
		in   AudioTransition
		want AudioTransition
	}{
		{name: "padrao anterior", in: old, want: AudioTransition{}},
		{name: "personalizacao do operador", in: custom, want: custom},
	} {
		t.Run(tt.name, func(t *testing.T) {
			folder := t.TempDir()
			state := defaults()
			state.JingleDefaultsMigrated = false // Simula cadastro de uma versão anterior.
			state.Settings.Transitions.Jingle = tt.in
			content, err := json.Marshal(state)
			if err != nil {
				t.Fatal(err)
			}
			if err := os.WriteFile(filepath.Join(folder, "cadastro.json"), content, 0600); err != nil {
				t.Fatal(err)
			}
			store, err := openStore(folder)
			if err != nil {
				t.Fatal(err)
			}
			if got := store.state.Settings.Transitions.Jingle; got != tt.want {
				t.Fatalf("transição inesperada: %+v; esperado %+v", got, tt.want)
			}
			reopened, err := openStore(folder)
			if err != nil {
				t.Fatal(err)
			}
			if got := reopened.state.Settings.Transitions.Jingle; got != tt.want {
				t.Fatalf("a transição não foi preservada após reiniciar: %+v", got)
			}
			// Após a primeira migração, o locutor pode escolher os antigos
			// valores manualmente sem que sejam alterados em nova abertura.
			if err := reopened.update(func(st *State) error {
				st.Settings.Transitions.Jingle = old
				return nil
			}); err != nil {
				t.Fatal(err)
			}
			third, err := openStore(folder)
			if err != nil || third.state.Settings.Transitions.Jingle != old {
				t.Fatalf("uma personalização posterior à migração não pode ser sobrescrita: %v", err)
			}
		})
	}
}
