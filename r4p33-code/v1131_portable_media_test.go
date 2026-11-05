package main

import (
 "os"
 "path/filepath"
 "testing"
)

func TestV1131PortableRootBesideExecutableOrTestData(t *testing.T) {
 data := t.TempDir()
 if got := proposedMediaRoot(data); got != filepath.Join(data, "Catarina Automacao FM") {
  t.Fatalf("raiz isolada em teste: %s", got)
 }
}

func TestV1131AutomaticDocumentsMigrationPreservesOldFiles(t *testing.T) {
 home := t.TempDir()
 t.Setenv("HOME", home)
 oldRoot := filepath.Join(home, "Documents", "Catarina Automacao FM")
 newRoot := t.TempDir()
 s, err := openStore(t.TempDir())
 if err != nil { t.Fatal(err) }
 for _, kind := range []string{"GRADE", "MAPA", "VINHETAS"} {
  if err := os.MkdirAll(filepath.Join(oldRoot, kind), 0700); err != nil { t.Fatal(err) }
 }
 if err := os.WriteFile(filepath.Join(oldRoot, "GRADE", "SEGUNDA.txt"), []byte("08:00 ABC"), 0600); err != nil { t.Fatal(err) }
 if err := os.WriteFile(filepath.Join(oldRoot, "VINHETAS", "vinheta.mp3"), []byte("original"), 0600); err != nil { t.Fatal(err) }
 for _, spec := range radioMediaCatalog {
  if err := os.MkdirAll(filepath.Join(newRoot, spec.path), 0700); err != nil { t.Fatal(err) }
 }
 s.state.Settings.MediaRoot = oldRoot
 s.state.Settings.TextPlanPath = filepath.Join(oldRoot, "GRADE")
 s.state.MediaFolderLayout = 2
 s.state.MediaFoldersPrepared = true
 s.migratePortableMediaRoot(oldRoot, newRoot)
 if s.state.Settings.MediaRoot != newRoot || s.state.Settings.TextPlanPath != filepath.Join(newRoot, "GRADE") { t.Fatal("raiz não trocada") }
 for _, path := range []string{filepath.Join(oldRoot, "GRADE", "SEGUNDA.txt"), filepath.Join(newRoot, "GRADE", "SEGUNDA.txt"), filepath.Join(oldRoot, "VINHETAS", "vinheta.mp3")} {
  if _, err := os.Stat(path); err != nil { t.Fatalf("arquivo perdido: %s: %v", path, err) }
 }
}
