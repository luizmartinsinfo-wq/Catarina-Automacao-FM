package main

import (
	"os"
	"path/filepath"
	"testing"
)

func TestV31TransitionProfilesHaveIndependentBounds(t *testing.T) {
	s := defaults().Settings
	if !validSettings(s) || s.Transitions.Music.Crossfade <= 0 {
		t.Fatal("category transitions were not initialized")
	}
	if s.Transitions.Music.Crossfade <= s.Transitions.Commercial.Crossfade {
		t.Fatal("music transitions must be independently configurable")
	}
	s.Transitions.Commercial = AudioTransition{Crossfade: 1.4, FadeIn: .2, FadeOut: .3}
	if !validSettings(s) {
		t.Fatal("valid commercial profile rejected")
	}
	s.Transitions.TTS = AudioTransition{Crossfade: -1}
	if validSettings(s) {
		t.Fatal("negative transition accepted")
	}
	s.Transitions.TTS = AudioTransition{FadeOut: 21}
	if validSettings(s) {
		t.Fatal("overlong TTS fade accepted")
	}
}

func TestV31FolderVisibilitySurvivesRestartWithoutRemovingCodes(t *testing.T) {
	a, folder, _ := folderFixture(t)
	response := request(t, a, "POST", "/api/audio-folder", map[string]any{
		"folder":         map[string]any{"id": folder.ID, "showInStudio": false},
		"visibilityOnly": true,
	}, "", "", true)
	if response.Code != 200 || a.store.state.AudioFolders[0].ShowInStudio == nil || *a.store.state.AudioFolders[0].ShowInStudio {
		t.Fatal("failed to hide registered code folder", response.Body.String())
	}
	if !entryExists(&a.store.state, folderPrefix+folder.ID) {
		t.Fatal("hiding a code folder broke automation references")
	}
	dir := filepath.Join(a.store.dir, "Vinhetas cantadas")
	if err := os.MkdirAll(dir, 0700); err != nil {
		t.Fatal(err)
	}
	response = request(t, a, "POST", "/api/files/root", map[string]any{"path": dir, "name": "Vinhetas cantadas", "kind": "jingle", "showInStudio": false}, "", "", true)
	if response.Code != 200 || len(a.store.state.Roots) != 1 || a.store.state.Roots[0].ShowInStudio == nil || *a.store.state.Roots[0].ShowInStudio {
		t.Fatal("failed to register hidden shortcut", response.Body.String())
	}
	again, err := openStore(a.store.dir)
	if err != nil || again.state.AudioFolders[0].ShowInStudio == nil || *again.state.AudioFolders[0].ShowInStudio || again.state.Roots[0].ShowInStudio == nil || *again.state.Roots[0].ShowInStudio || again.state.Roots[0].Name != "Vinhetas cantadas" {
		t.Fatal("folder visibility or label lost on restart", err)
	}
}
