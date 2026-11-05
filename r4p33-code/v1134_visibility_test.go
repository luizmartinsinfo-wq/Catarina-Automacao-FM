package main

import (
	"os"
	"path/filepath"
	"testing"
)

func TestV1134HidesExistingShortcutsAndKeepsRDSInternal(t *testing.T) {
	s, err := openStore(t.TempDir())
	if err != nil {
		t.Fatal(err)
	}
	root := t.TempDir()
	shown := true
	music := filepath.Join(root, "MUSICAS")
	if err := os.MkdirAll(music, 0700); err != nil {
		t.Fatal(err)
	}
	s.state.Settings.MediaRoot = root
	s.state.MediaFolderLayout = 3
	s.state.Roots = []FolderRoot{
		{Path: music, Name: "Músicas", Kind: "music", ShowInStudio: &shown},
		{Path: s.rdsRoot, Name: "RDS · transmissão", Kind: "voice", ShowInStudio: &shown},
	}
	if err := s.prepareMediaCatalog(""); err != nil {
		t.Fatal(err)
	}
	if s.state.MediaFolderLayout != 4 {
		t.Fatalf("layout = %d", s.state.MediaFolderLayout)
	}
	for _, r := range s.state.Roots {
		if pathKey(r.Path) == pathKey(s.rdsRoot) {
			t.Fatal("RDS é diretório interno, não atalho de áudio")
		}
		if r.ShowInStudio == nil || *r.ShowInStudio {
			t.Fatalf("pasta não oculta: %s", r.Name)
		}
	}
	if len(explorerSearchRoots(&s.state)) != 0 {
		t.Fatal("pastas ocultas ainda são pesquisadas")
	}
	if err := s.writeRDSLine("Artista - Título"); err != nil {
		t.Fatal(err)
	}
	if err := s.prepareMediaCatalog(""); err != nil {
		t.Fatal(err)
	}
	for _, file := range []string{"RDS.txt", "musica_atual.txt"} {
		data, err := os.ReadFile(filepath.Join(s.rdsRoot, file))
		if err != nil || string(data) != "Artista - Título" {
			t.Fatalf("arquivo %s do RDS foi alterado: %q %v", file, data, err)
		}
	}
	for i := range s.state.Roots {
		if pathKey(s.state.Roots[i].Path) == pathKey(music) {
			s.state.Roots[i].ShowInStudio = &shown
		}
	}
	if err := s.prepareMediaCatalog(""); err != nil {
		t.Fatal(err)
	}
	if len(explorerSearchRoots(&s.state)) != 1 {
		t.Fatal("visibilidade escolhida pelo operador foi perdida")
	}
}
