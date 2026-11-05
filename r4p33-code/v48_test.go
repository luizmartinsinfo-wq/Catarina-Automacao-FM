package main

import (
	"encoding/binary"
	"encoding/json"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

func TestV48AutoLocutionsOnlyMusicalAndABTakePriority(t *testing.T) {
	s, tracks := fixture(t)
	voiceFolder := studioMediaFolder(s, "LOCUCOES")
	// LAB 2M no longer manufactures this folder on startup; the old
	// automatic-locution regression creates its own dedicated fixture.
	if err := os.MkdirAll(voiceFolder, 0700); err != nil {
		t.Fatal(err)
	}
	for _, name := range []string{"27102100A.mp3", "27102100B.mp3", "27102100.mp3", "28102100A.mp3"} {
		if err := os.WriteFile(filepath.Join(voiceFolder, name), []byte("sample-mp3"), 0600); err != nil {
			t.Fatal(err)
		}
	}
	if changed, err := s.syncAutoMedia(time.Now(), true); err != nil || !changed {
		t.Fatal("automatic import", changed, err)
	}
	now := time.Date(2026, 10, 27, 21, 0, 0, 0, time.Local)
	base := []Entry{
		{ID: "music-1", TrackID: tracks[0].ID, BlockID: "bloco-2100", BlockKind: "musical"},
		{ID: "music-2", TrackID: tracks[1].ID, BlockID: "bloco-2100", BlockKind: "musical"},
	}
	result := autoLocutionEntries(&s.state, now, base)
	if len(result) != 4 || result[0].TrackID == base[0].TrackID || result[1].TrackID != base[0].TrackID || result[2].TrackID != base[1].TrackID || result[3].TrackID == base[1].TrackID {
		t.Fatalf("A/B must wrap music: %+v", result)
	}
	if !strings.HasSuffix(result[0].Source, "27102100A.mp3") || !strings.HasSuffix(result[3].Source, "27102100B.mp3") {
		t.Fatalf("A and B slots swapped: %+v", result)
	}
	if commercial := autoLocutionEntries(&s.state, now, []Entry{{ID: "commercial", TrackID: tracks[0].ID, BlockKind: "commercial"}}); len(commercial) != 1 {
		t.Fatal("locution inserted into commercial block")
	}
	if otherTime := autoLocutionEntries(&s.state, now.Add(time.Hour), base); len(otherTime) != 2 {
		t.Fatal("recorded voice played at wrong time")
	}
	for _, suffix := range []string{"A", "B"} {
		if err := os.Remove(filepath.Join(voiceFolder, "27102100"+suffix+".mp3")); err != nil {
			t.Fatal(err)
		}
	}
	middle := autoLocutionEntries(&s.state, now, base)
	if len(middle) != 3 || middle[0].TrackID != base[0].TrackID || middle[2].TrackID != base[1].TrackID || !strings.HasSuffix(middle[1].Source, "27102100.mp3") {
		t.Fatalf("unlettered voice should play between songs: %+v", middle)
	}
}

func TestV48BatchTransitionsKeepIndividualUnlessAuthorized(t *testing.T) {
	a, tracks := testApp(t)
	owner := "transition-batch-v48"
	if r := request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	custom := 10.0
	if err := a.store.update(func(st *State) error { st.Tracks[0].Edit = &AudioEdit{Gain: 1, TransitionSeconds: &custom}; return nil }); err != nil {
		t.Fatal(err)
	}
	r := request(t, a, "POST", "/api/transition-batch", map[string]any{"seconds": 5, "all": true, "replace": false}, "", owner, true)
	if r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	for _, track := range a.store.state.Tracks {
		if track.ID == tracks[0].ID && *track.Edit.TransitionSeconds != 10 {
			t.Fatal("individual 10s transition overwritten")
		}
	}
	r = request(t, a, "POST", "/api/transition-batch", map[string]any{"seconds": 4, "all": false, "trackIds": []string{tracks[0].ID}, "replace": true}, "", owner, true)
	if r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	for _, track := range a.store.state.Tracks {
		if track.ID == tracks[0].ID && *track.Edit.TransitionSeconds != 4 {
			t.Fatal("explicit individual replacement failed")
		}
	}
}

func TestV48NotepadUTF16AndPortableReadingFolder(t *testing.T) {
	root := t.TempDir()
	if err := os.Mkdir(filepath.Join(root, "LEITURAS"), 0700); err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(filepath.Join(root, "LEITURAS", "ABERTURA.txt"), []byte("Migrado com segurança"), 0600); err != nil {
		t.Fatal(err)
	}
	s, err := openStore(root)
	if err != nil {
		t.Fatal(err)
	}
	if filepath.Base(readingDir(s)) != "Textos" {
		t.Fatalf("wrong reading folder: %s", readingDir(s))
	}
	if data, err := os.ReadFile(filepath.Join(readingDir(s), "ABERTURA.txt")); err != nil || string(data) != "Migrado com segurança" {
		t.Fatal("failed to preserve previous TXT", err)
	}
	utf16 := []byte{0xff, 0xfe}
	for _, r := range "Boa noite!" {
		b := make([]byte, 2)
		binary.LittleEndian.PutUint16(b, uint16(r))
		utf16 = append(utf16, b...)
	}
	if err := os.WriteFile(filepath.Join(readingDir(s), "ABERTURA.txt"), utf16, 0600); err != nil {
		t.Fatal(err)
	}
	result, err := s.loadReading(&s.state, "ABERTURA")
	if err != nil || result.ReadingText != "Boa noite!" {
		t.Fatal("notepad UTF-16 reading failed", result.ReadingText, err)
	}
	if err := s.update(func(st *State) error {
		st.Settings.StampAutomation = StampAutomation{Mode: "random", At: 10, Gain: 1, Duck: .5}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	reloaded, err := openStore(root)
	if err != nil {
		t.Fatal(err)
	}
	if reloaded.state.Settings.StampAutomation.Mode != "random" {
		t.Fatal("carimbo preference not preserved")
	}
	encoded, _ := json.Marshal(reloaded.state.Settings)
	if !strings.Contains(string(encoded), "stampAutomation") {
		t.Fatal("missing stamp settings in JSON")
	}
}
