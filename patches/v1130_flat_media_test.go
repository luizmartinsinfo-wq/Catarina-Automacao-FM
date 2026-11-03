package main

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func TestV1130MigrateNestedCatalogToSeparateFolders(t *testing.T) {
	s, err := openStore(t.TempDir())
	if err != nil {
		t.Fatal(err)
	}
	root := t.TempDir()
	oldGrade := catalogDir(root, "Programacao/GRADE")
	oldMap := catalogDir(root, "Programacao/MAPA")
	oldJingle := catalogDir(root, "Audios/Vinhetas/Cantadas")
	for _, folder := range []string{oldGrade, oldMap, oldJingle} {
		if err := os.MkdirAll(folder, 0700); err != nil {
			t.Fatal(err)
		}
	}
	if err := os.WriteFile(filepath.Join(oldGrade, "SEXTA.txt"), []byte("10:00 HC\n"), 0600); err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(filepath.Join(oldMap, "MAPA.txt"), []byte("10:00 VHT\n"), 0600); err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(filepath.Join(oldJingle, "vinheta.mp3"), []byte("radio"), 0600); err != nil {
		t.Fatal(err)
	}
	s.state.Settings.MediaRoot = root
	s.state.Settings.TextPlanPath = oldGrade
	s.state.Settings.MapPlanPath = oldMap
	s.state.Settings.ClockFolder = catalogDir(root, "Audios/Hora Certa")
	s.state.MediaFoldersPrepared = true
	s.state.MediaFolderLayout = 0
	show := true
	s.state.Roots = []FolderRoot{
		{Path: oldGrade, Name: "GRADE · musical TXT", Kind: "music", ShowInStudio: &show},
		{Path: oldMap, Name: "MAPA · comercial TXT", Kind: "commercial", ShowInStudio: &show},
		{Path: oldJingle, Name: "Vinhetas cantadas", Kind: "jingle", ShowInStudio: &show},
	}
	if err := s.prepareMediaCatalog(""); err != nil {
		t.Fatal(err)
	}
	if s.state.MediaFolderLayout != 4 || s.state.Settings.TextPlanPath != catalogDir(root, "GRADE") || s.state.Settings.MapPlanPath != catalogDir(root, "MAPA") {
		t.Fatalf("grade/mapa não migraram para pastas separadas: %+v", s.state.Settings)
	}
	if s.state.Settings.ClockFolder != catalogDir(root, "HORA_CERTA") {
		t.Fatal("pasta vazia da hora certa não foi alterada")
	}
	for _, item := range []string{
		filepath.Join(root, "GRADE", "SEXTA.txt"), filepath.Join(root, "MAPA", "MAPA.txt"),
		filepath.Join(oldGrade, "SEXTA.txt"), filepath.Join(oldMap, "MAPA.txt"),
		filepath.Join(oldJingle, "vinheta.mp3"),
	} {
		if _, err := os.Stat(item); err != nil {
			t.Fatalf("arquivo da rádio não foi preservado: %s: %v", item, err)
		}
	}
	var foundFlat, foundOldShortcut bool
	for _, shortcut := range s.state.Roots {
		if shortcut.Path == catalogDir(root, "VINHETAS_CANTADAS") {
			foundFlat = true
		}
		if shortcut.Path == oldJingle || strings.Contains(shortcut.Name, "pasta anterior") {
			foundOldShortcut = true
		}
	}
	if !foundFlat || foundOldShortcut {
		t.Fatal("a nova navegação deve conter apenas as pastas atuais; os arquivos antigos permanecem no disco")
	}
	// A subsequent startup must keep the chosen paths and not duplicate roots.
	count := len(s.state.Roots)
	if err := s.prepareMediaCatalog(""); err != nil || len(s.state.Roots) != count {
		t.Fatalf("a segunda abertura alterou atalhos: antes=%d agora=%d atalhos=%+v erro=%v", count, len(s.state.Roots), s.state.Roots, err)
	}
}

func TestV1130ConflictingTXTIsNeverOverwritten(t *testing.T) {
	s, err := openStore(t.TempDir())
	if err != nil {
		t.Fatal(err)
	}
	root := t.TempDir()
	oldPath := catalogDir(root, "Programacao/GRADE")
	newPath := catalogDir(root, "GRADE")
	for _, folder := range []string{oldPath, newPath} {
		if err := os.MkdirAll(folder, 0700); err != nil {
			t.Fatal(err)
		}
	}
	oldFile, newFile := filepath.Join(oldPath, "SEXTA.txt"), filepath.Join(newPath, "SEXTA.txt")
	if err := os.WriteFile(oldFile, []byte("09:00 HC"), 0600); err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(newFile, []byte("09:30 MUSICA"), 0600); err != nil {
		t.Fatal(err)
	}
	s.state.Settings.TextPlanPath = oldPath
	s.state.Settings.MediaRoot = root
	s.state.MediaFoldersPrepared = true
	if err := s.prepareMediaCatalog(""); err != nil {
		t.Fatal(err)
	}
	if s.state.Settings.TextPlanPath != oldPath {
		t.Fatal("GRADE personalizada foi trocada mesmo com TXT conflitante")
	}
	data, err := os.ReadFile(newFile)
	if err != nil || string(data) != "09:30 MUSICA" {
		t.Fatal("GRADE existente foi substituída")
	}
}
