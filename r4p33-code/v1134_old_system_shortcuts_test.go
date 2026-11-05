package main

import (
	"os"
	"path/filepath"
	"testing"
)

func TestV1134RemovesOldRDSAndReadingBookmarksPersistently(t *testing.T) {
	dataDir := t.TempDir()
	s, err := openStore(dataDir)
	if err != nil {
		t.Fatal(err)
	}
	root := filepath.Join(t.TempDir(), "Catarina_Automacao_FM")
	legacy := filepath.Join(t.TempDir(), "Catarina Automacao FM")
	oldRDS112 := filepath.Join(legacy, "1.12.0", "Catarina_Automacao_FM_v1.12.0_Com_Fonte", "RDS")
	oldRDS113 := filepath.Join(legacy, "1.13.0", "RDS")
	oldReading := filepath.Join(legacy, "1.13.0", "LEITURA")
	oldMusic := filepath.Join(legacy, "1.13.0", "CATARINA_FM_v1.13.2", "MUSICAS")
	oldJingles := filepath.Join(legacy, "1.13.0", "CATARINA_FM_v1.13.2", "VINHETAS")
	custom := filepath.Join(legacy, "Vinhetas")
	novidades := filepath.Join(t.TempDir(), "NOVIDADES")
	for _, folder := range []string{oldRDS112, oldRDS113, oldReading, oldMusic, oldJingles, custom, novidades} {
		if err := os.MkdirAll(folder, 0700); err != nil {
			t.Fatal(err)
		}
	}
	for _, file := range []string{
		filepath.Join(oldRDS112, "RDS.txt"),
		filepath.Join(oldMusic, "Musica antiga.mp3"),
		filepath.Join(oldJingles, "Vinheta antiga.mp3"),
		filepath.Join(custom, "Vinheta escolhida.mp3"),
	} {
		if err := os.WriteFile(file, []byte("preservar"), 0600); err != nil {
			t.Fatal(err)
		}
	}
	shown := true
	hidden := false
	s.state.Settings.MediaRoot = root
	s.state.MediaFolderLayout = 4 // Existing installs already use layout 4.
	s.state.MediaFoldersPrepared = true
	s.state.Roots = []FolderRoot{
		{Path: filepath.Join(root, "MUSICAS"), Name: "Músicas", Kind: "music", ShowInStudio: &hidden},
		{Path: filepath.Join(root, "VINHETAS"), Name: "Vinhetas", Kind: "jingle", ShowInStudio: &hidden},
		{Path: oldRDS112, Name: "RDS · transmissão", Kind: "voice", ShowInStudio: &shown},
		{Path: oldRDS113, Name: "RDS · transmissão", Kind: "voice", ShowInStudio: &shown},
		{Path: s.rdsRoot, Name: "RDS · transmissão", Kind: "voice", ShowInStudio: &shown},
		{Path: oldReading, Name: "Leituras · TXT do locutor", Kind: "voice", ShowInStudio: &shown},
		{Path: s.readingRoot, Name: "Leituras · TXT do locutor", Kind: "voice", ShowInStudio: &shown},
		{Path: oldMusic, Name: "Músicas", Kind: "music", ShowInStudio: &shown},
		{Path: oldJingles, Name: "Vinhetas", Kind: "jingle", ShowInStudio: &shown},
		{Path: custom, Name: "Vinhetas", Kind: "jingle", ShowInStudio: &shown},
		{Path: novidades, Name: "NOVIDADES", Kind: "music", ShowInStudio: &shown},
		{Path: novidades, Name: "NOVIDADES", Kind: "music", ShowInStudio: &shown},
	}
	if err := s.prepareMediaCatalog(""); err != nil {
		t.Fatal(err)
	}
	if len(s.state.Roots) != 4 {
		t.Fatalf("esperados 4 atalhos validos, encontrados %d: %+v", len(s.state.Roots), s.state.Roots)
	}
	for _, shortcut := range s.state.Roots {
		if internalMediaShortcut(shortcut, s.rdsRoot, s.readingRoot) ||
			previousReleaseCatalogShortcut(shortcut, root) {
			t.Fatalf("atalho antigo permanece: %+v", shortcut)
		}
	}
	if s.state.Roots[2].Path != custom || s.state.Roots[2].ShowInStudio == nil || !*s.state.Roots[2].ShowInStudio {
		t.Fatal("atalho personalizado foi eliminado ou ocultado")
	}
	for _, file := range []string{
		filepath.Join(oldRDS112, "RDS.txt"),
		filepath.Join(oldMusic, "Musica antiga.mp3"),
		filepath.Join(oldJingles, "Vinheta antiga.mp3"),
		filepath.Join(custom, "Vinheta escolhida.mp3"),
	} {
		if got, err := os.ReadFile(file); err != nil || string(got) != "preservar" {
			t.Fatalf("arquivo do operador modificado: %s: %q %v", file, got, err)
		}
	}
	// On layout 4 cleanup must be saved: old shortcuts cannot return on restart.
	reopened, err := openStore(dataDir)
	if err != nil {
		t.Fatal(err)
	}
	if len(reopened.state.Roots) != 4 {
		t.Fatalf("limpeza nao foi salva: %+v", reopened.state.Roots)
	}
	if err := reopened.prepareMediaCatalog(""); err != nil || len(reopened.state.Roots) != 4 {
		t.Fatalf("atalhos recriados na reabertura: %+v; %v", reopened.state.Roots, err)
	}
}
