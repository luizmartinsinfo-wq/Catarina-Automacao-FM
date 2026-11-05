package main

import (
	"encoding/json"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func TestV481SearchAllRegisteredFoldersOrCurrentFolderOnly(t *testing.T) {
	a, _ := testApp(t)
	shown := true
	base := t.TempDir()
	ser := filepath.Join(base, "Sertanejo")
	rock := filepath.Join(base, "Rock")
	deep := filepath.Join(ser, "Festas", "Lançamentos")
	if err := os.MkdirAll(deep, 0700); err != nil {
		t.Fatal(err)
	}
	if err := os.MkdirAll(rock, 0700); err != nil {
		t.Fatal(err)
	}
	pathOne := filepath.Join(deep, "Gusttavo Lima - Saudade.wav")
	pathTwo := filepath.Join(rock, "Roupa Nova - Volta.wav")
	for _, p := range []string{pathOne, pathTwo} {
		if err := writeTone(p, .1, 230); err != nil {
			t.Fatal(err)
		}
	}
	if err := a.store.update(func(st *State) error {
		st.Roots = append(st.Roots, FolderRoot{Path: ser, Name: "Sertanejo", Kind: "music", ShowInStudio: &shown}, FolderRoot{Path: rock, Name: "Rock", Kind: "music", ShowInStudio: &shown})
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	search := func(path, term string) []FileItem {
		t.Helper()
		r := request(t, a, "POST", "/api/files/search", map[string]string{"path": path, "term": term}, "", "", true)
		if r.Code != 200 {
			t.Fatalf("search %s returned %d: %s", path, r.Code, r.Body.String())
		}
		var result struct {
			Items         []FileItem `json:"items"`
			SearchedRoots int        `json:"searchedRoots"`
			Scope         string     `json:"scope"`
		}
		if err := json.Unmarshal(r.Body.Bytes(), &result); err != nil {
			t.Fatal(err)
		}
		if path == "" && result.SearchedRoots < 2 {
			t.Fatalf("root search scanned only %d locations", result.SearchedRoots)
		}
		if result.Scope != path {
			t.Fatalf("unexpected search scope %q", result.Scope)
		}
		return result.Items
	}
	items := search("", "Saudade")
	if len(items) != 1 || items[0].Path != pathOne {
		t.Fatalf("root did not descend into folders: %+v", items)
	}
	if items = search(rock, "Saudade"); len(items) != 0 {
		t.Fatalf("searched outside selected folder: %+v", items)
	}
	if items = search(ser, "Saudade"); len(items) != 1 || items[0].Path != pathOne {
		t.Fatalf("search inside selected tree failed: %+v", items)
	}
	if items = search("", "volta"); len(items) != 1 || items[0].Path != pathTwo {
		t.Fatalf("search across multiple roots failed: %+v", items)
	}
}

func TestV481SearchRegisteredTitleAndSkipsNonAudio(t *testing.T) {
	a, _ := testApp(t)
	shown := true
	dir := t.TempDir()
	p := filepath.Join(dir, "codigo-m0001.wav")
	if err := writeTone(p, .1, 440); err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(filepath.Join(dir, "Secret-music-notes.txt"), []byte("not audio"), 0600); err != nil {
		t.Fatal(err)
	}
	if _, err := a.store.addFiles([]string{p}, "music", false); err != nil {
		t.Fatal(err)
	}
	if err := a.store.update(func(st *State) error {
		st.Roots = append(st.Roots, FolderRoot{Path: dir, Name: "Acervo", Kind: "music", ShowInStudio: &shown})
		for i := range st.Tracks {
			if pathKey(st.Tracks[i].Path) == pathKey(p) {
				st.Tracks[i].Title = "Canção de Praia Grande"
				st.Tracks[i].Artist = "Artista catarinense"
			}
		}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	for _, term := range []string{"praia", "catarinense"} {
		r := request(t, a, "POST", "/api/files/search", map[string]string{"path": dir, "term": term}, "", "", true)
		if r.Code != 200 || !strings.Contains(r.Body.String(), "codigo-m0001.wav") {
			t.Fatalf("registered metadata search failed for %q: %s", term, r.Body.String())
		}
	}
	r := request(t, a, "POST", "/api/files/search", map[string]string{"path": dir, "term": "Secret"}, "", "", true)
	if r.Code != 200 || strings.Contains(r.Body.String(), "Secret-music-notes.txt") {
		t.Fatalf("a non-audio file was included: %s", r.Body.String())
	}
}

func TestSearchDoesNotEscapeRegisteredAudioFolders(t *testing.T) {
	a, _ := testApp(t)
	shown := true
	base := t.TempDir()
	registered := filepath.Join(base, "Radio")
	outside := filepath.Join(base, "Documentos")
	for _, dir := range []string{registered, outside} {
		if err := os.MkdirAll(dir, 0700); err != nil {
			t.Fatal(err)
		}
	}
	insideFile := filepath.Join(registered, "vinheta-teste.wav")
	outsideFile := filepath.Join(outside, "vinheta-secreta.wav")
	for _, p := range []string{insideFile, outsideFile} {
		if err := writeTone(p, .1, 230); err != nil {
			t.Fatal(err)
		}
	}
	if _, err := a.store.addFiles([]string{outsideFile}, "jingle", false); err != nil {
		t.Fatal(err)
	}
	if err := a.store.update(func(st *State) error {
		st.Roots = append(st.Roots, FolderRoot{Path: registered, Name: "Rádio", Kind: "jingle", ShowInStudio: &shown})
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	root := request(t, a, "POST", "/api/files/search", map[string]string{"term": "vinheta"}, "", "", true)
	if root.Code != 200 || !strings.Contains(root.Body.String(), "vinheta-teste") || strings.Contains(root.Body.String(), "vinheta-secreta") {
		t.Fatalf("global search escaped registered roots: %d %s", root.Code, root.Body.String())
	}
	outsideSearch := request(t, a, "POST", "/api/files/search", map[string]string{"path": outside, "term": "vinheta"}, "", "", true)
	if outsideSearch.Code != 400 {
		t.Fatalf("outside folder should be rejected: %d %s", outsideSearch.Code, outsideSearch.Body.String())
	}
}
