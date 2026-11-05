package main

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
)

// Commercials alone keep the old MAPA convention, other audio receives IDs.
func TestV2MR3RecognizesC000ThroughC999AndCodesOtherAudio(t *testing.T) {
	a, _ := testApp(t)
	root := t.TempDir()
	commercials := filepath.Join(root, "comerciais")
	vinhetas := filepath.Join(root, "vinhetas")
	for _, dir := range []string{commercials, vinhetas} {
		if err := os.Mkdir(dir, 0700); err != nil {
			t.Fatal(err)
		}
	}
	for _, file := range []string{"C000 abertura.mp3", "C043 Cresol.mp3", "c999 encerramento.mp3", "C1000 não é código.mp3", "Sem prefixo.mp3"} {
		if err := os.WriteFile(filepath.Join(commercials, file), []byte("amostra"), 0600); err != nil {
			t.Fatal(err)
		}
	}
	if err := os.WriteFile(filepath.Join(vinhetas, "Vinheta da rádio.mp3"), []byte("amostra"), 0600); err != nil {
		t.Fatal(err)
	}
	if err := a.store.update(func(st *State) error {
		st.ManualCodesOnly = true
		st.Settings.MediaRoot = root
		for i := range st.Tracks {
			st.Tracks[i].Code = ""
		}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	for _, spec := range []struct{ name, path, kind string }{
		{"Comerciais", commercials, "commercial"},
		{"Vinhetas", vinhetas, "jingle"},
	} {
		r := request(t, a, "POST", "/api/audio-folder", map[string]any{"folder": map[string]any{
			"name": spec.name, "path": spec.path, "kind": spec.kind, "code": "", "showInStudio": true,
		}}, "", "", true)
		if r.Code != 200 {
			t.Fatalf("cadastro de %s: %s", spec.name, r.Body.String())
		}
	}
	for _, code := range []string{"C000", "C043", "C999"} {
		if referenceForTXTCode(&a.store.state, code) == "" {
			t.Errorf("MAPA não encontrou o comercial %s", code)
		}
	}
	if referenceForTXTCode(&a.store.state, "C1000") != "" {
		t.Error("C1000 não faz parte dos códigos de MAPA por prefixo")
	}
	for _, tr := range a.store.state.Tracks {
		switch filepath.Dir(tr.Path) {
		case commercials:
			want := commercialFilenameCode(tr.Path)
			if tr.Code != want {
				t.Errorf("%s: código %q, esperado %q", filepath.Base(tr.Path), tr.Code, want)
			}
		case vinhetas:
			if !strings.HasPrefix(tr.Code, "V") {
				t.Errorf("vinheta ficou sem código automático: %s", tr.Code)
			}
		}
	}
	for _, folder := range a.store.state.AudioFolders {
		if !strings.HasPrefix(folder.Code, "P") {
			t.Errorf("a pasta ficou sem código único: %s", folder.Code)
		}
	}
}
