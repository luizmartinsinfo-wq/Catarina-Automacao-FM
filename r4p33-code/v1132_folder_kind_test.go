package main

import (
 "os"
 "path/filepath"
 "testing"
)

func TestV1132FolderDeterminesJingleType(t *testing.T) {
 s, err := openStore(t.TempDir())
 if err != nil { t.Fatal(err) }
 root := t.TempDir()
 jingleFolder := filepath.Join(root, "VINHETAS")
 if err := os.MkdirAll(jingleFolder, 0700); err != nil { t.Fatal(err) }
 sample := filepath.Join(jingleFolder, "identificacao.mp3")
 if err := os.WriteFile(sample, []byte("test"), 0600); err != nil { t.Fatal(err) }
 s.state.Roots = []FolderRoot{{Path:root,Kind:"music"},{Path:jingleFolder,Kind:"jingle"}}
 if n, err := s.addFiles([]string{sample}, "music", false); err != nil || n != 1 { t.Fatal(n,err) }
 if len(s.state.Tracks) != 1 || s.state.Tracks[0].Kind != "jingle" { t.Fatal("pasta VINHETAS não prevaleceu") }
 s.state.Tracks[0].Kind="music" // Simulate an old, incorrectly classified import.
 if n, err := s.addFiles([]string{sample}, "jingle", false); err != nil || n != 0 { t.Fatal(n,err) }
 if s.state.Tracks[0].Kind != "jingle" { t.Fatal("importação anterior não foi corrigida") }
}
