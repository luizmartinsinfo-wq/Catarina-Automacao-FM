package main

import (
	"os"
	"path/filepath"
	"testing"
	"time"
)

func TestV1133CommercialCodeComesFromFilename(t *testing.T) {
	for _, tc := range []struct{ name, want string }{
		{"C000 Abertura.mp3", "C000"},
		{"C011 - Cresol.mp3", "C011"},
		{"C014_Dunet.MP3", "C014"},
		{"c999 ultima.wav", "C999"},
		{"C1000 indevido.mp3", ""},
		{"CRESOL.mp3", ""},
		{"Dunet.mp3", ""},
	} {
		if got := commercialFilenameCode(tc.name); got != tc.want {
			t.Errorf("%q: código %q, esperado %q", tc.name, got, tc.want)
		}
	}
	base := t.TempDir()
	st := defaults()
	st.Tracks = []Track{
		{ID: "cresol", Path: filepath.Join(base, "C011 Cresol.mp3"), Kind: "commercial", Code: "C0001"},
		{ID: "dunet", Path: filepath.Join(base, "C014 Dunet.mp3"), Kind: "commercial"},
		{ID: "no-code", Path: filepath.Join(base, "Outra loja.mp3"), Kind: "commercial", Code: "C0002"},
		{ID: "song", Path: filepath.Join(base, "Minha musica.mp3"), Kind: "music"},
	}
	if _, err := ensureTrackCodes(&st); err != nil {
		t.Fatal(err)
	}
	for idx, code := range []string{"C011", "C014", "", "M0001"} {
		if st.Tracks[idx].Code != code {
			t.Fatalf("item %d, código %q esperado %q", idx, st.Tracks[idx].Code, code)
		}
	}
	if st.Tracks[0].LegacyCode != "C0001" || st.Tracks[2].LegacyCode != "C0002" {
		t.Fatal("códigos anteriores precisam continuar funcionando no MAPA")
	}
	if referenceForTXTCode(&st, "C0001") != "cresol" || referenceForTXTCode(&st, "C011") != "cresol" {
		t.Fatal("MAPA antigo ou novo não reconhece a Cresol")
	}
	if _, err := ensureTrackCodes(&st); err != nil {
		t.Fatal("segunda atualização alterou os códigos", err)
	}
}

func TestV1133FolderAudioPreselectedBeforePlayback(t *testing.T) {
	dir := t.TempDir()
	media := filepath.Join(dir, "TOP50")
	if err := os.MkdirAll(media, 0700); err != nil {
		t.Fatal(err)
	}
	song := filepath.Join(media, "Artista - Musica da vez.mp3")
	if err := os.WriteFile(song, []byte("teste do catálogo"), 0600); err != nil {
		t.Fatal(err)
	}
	s, err := openStore(filepath.Join(dir, "dados"))
	if err != nil {
		t.Fatal(err)
	}
	ref := folderPrefix + "sertanejo"
	if err := s.update(func(st *State) error {
		st.AudioFolders = append(st.AudioFolders, AudioFolder{ID: "sertanejo", Code: "TOP50", Name: "Top 50", Path: media, Kind: "music"})
		st.Queue = append(st.Queue, Entry{ID: "na-fila", TrackID: ref, PlanLength: 1, PlanIndex: 0, BlockID: "grade-1320/2026-10-30"})
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	if s.state.Queue[0].SelectedTrackID != "" {
		t.Fatal("pré-seleção aconteceu antes de escanear a pasta")
	}
	s.refreshAudioFolderCatalog(time.Date(2026, 10, 30, 13, 10, 0, 0, time.Local))
	if len(s.state.Tracks) == 0 || s.state.Queue[0].SelectedTrackID != s.state.Tracks[0].ID {
		t.Fatalf("a grade ainda mostra pasta genérica em vez da música: %+v", s.state.Queue)
	}
	first := s.state.Queue[0].SelectedTrackID
	s.refreshAudioFolderCatalog(time.Date(2026, 10, 30, 13, 11, 0, 0, time.Local))
	if s.state.Queue[0].SelectedTrackID != first {
		t.Fatal("a faixa escolhida mudou sem alteração na programação")
	}
}

func TestV1133CommercialCopiedToStandardRootRegistersItsCode(t *testing.T) {
	dir := t.TempDir()
	media := filepath.Join(dir, "COMERCIAIS")
	if err := os.MkdirAll(media, 0700); err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(filepath.Join(media, "C011 Cresol.mp3"), []byte("commercial"), 0600); err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(filepath.Join(media, "Sem codigo.mp3"), []byte("commercial"), 0600); err != nil {
		t.Fatal(err)
	}
	s, err := openStore(filepath.Join(dir, "cadastro"))
	if err != nil {
		t.Fatal(err)
	}
	if err := s.update(func(st *State) error {
		st.Roots = append(st.Roots, FolderRoot{Path: media, Name: "Comerciais", Kind: "commercial"})
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	s.refreshAudioFolderCatalog(time.Now())
	codes := map[string]string{}
	for _, track := range s.state.Tracks {
		codes[filepath.Base(track.Path)] = track.Code
	}
	if codes["C011 Cresol.mp3"] != "C011" || codes["Sem codigo.mp3"] != "" {
		t.Fatalf("arquivo comercial não foi reconhecido pelo nome: %+v", codes)
	}
}
