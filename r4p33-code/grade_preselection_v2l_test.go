package main

import (
	"encoding/json"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

func TestV2LNewTXTFolderGetsExactTitleBeforePlayback(t *testing.T) {
	root := t.TempDir()
	media := filepath.Join(root, "sertanejo")
	if err := os.MkdirAll(media, 0700); err != nil {
		t.Fatal(err)
	}
	file := filepath.Join(media, "Banda - Musica Sorteada.mp3")
	if err := os.WriteFile(file, []byte("audio para catalogar"), 0600); err != nil {
		t.Fatal(err)
	}
	s, err := openStore(filepath.Join(root, "dados"))
	if err != nil {
		t.Fatal(err)
	}
	ref := folderPrefix + "sertanejo"
	if err := s.update(func(st *State) error {
		st.AudioFolders = append(st.AudioFolders, AudioFolder{ID: "sertanejo", Code: "TOP50", Name: "Top 50", Path: media, Kind: "music"})
		st.Queue = []Entry{{ID: "primeira", TrackID: ref, Source: "GRADE TXT", BlockID: "txt-grade-0800/2026-11-01", PlanLength: 1, PlanIndex: 0}}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	if s.state.Queue[0].SelectedTrackID != "" {
		t.Fatal("arquivo não catalogado já apareceu selecionado")
	}
	now := time.Date(2026, 11, 1, 8, 0, 0, 0, time.Local)
	s.refreshUnresolvedQueuedFolders(now)
	if len(s.state.Tracks) != 1 || s.state.Queue[0].SelectedTrackID != s.state.Tracks[0].ID {
		t.Fatalf("nome real não foi resolvido antes de PLAY: entradas=%+v faixas=%+v", s.state.Queue, s.state.Tracks)
	}
	if s.state.Tracks[0].Title == "" || s.state.Tracks[0].Path != file {
		t.Fatalf("arquivo errado após scan de GRADE: %+v", s.state.Tracks[0])
	}
	chosen := s.state.Queue[0].SelectedTrackID
	s.refreshUnresolvedQueuedFolders(now.Add(time.Minute))
	if s.state.Queue[0].SelectedTrackID != chosen {
		t.Fatal("música já escolhida foi sorteada novamente")
	}
}

func TestV2LLegacyAutoFillCannotStartMusicOutsideGrade(t *testing.T) {
	a, _ := testApp(t)
	owner := "v2l-owner-autoempty-123"
	if r := request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	if err := a.store.update(func(st *State) error {
		st.Queue = nil
		st.Settings.AutoFill = true // older Windows installations may still hold this preference
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	r := request(t, a, "POST", "/api/take", map[string]any{}, "", owner, true)
	if r.Code != 409 || !strings.Contains(r.Body.String(), "fila vazia") {
		t.Fatalf("escolheu faixa fora da grade: HTTP %d %s", r.Code, r.Body.String())
	}
	if len(a.store.state.Queue) != 0 {
		t.Fatal("fila vazia foi alterada")
	}
	r = request(t, a, "POST", "/api/take", map[string]any{"autoEmpty": true}, "", owner, true)
	if r.Code != 409 || !strings.Contains(r.Body.String(), "fora da GRADE") {
		t.Fatalf("atalho antigo de sorteio ainda funciona: HTTP %d %s", r.Code, r.Body.String())
	}
}

func TestV2LUnselectedFolderNeverDrawsAtPhysicalHandover(t *testing.T) {
	a, tracks := testApp(t)
	owner := "v2l-owner-no-late-draw"
	if r := request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	if err := a.store.update(func(st *State) error {
		st.AudioFolders = append(st.AudioFolders, AudioFolder{ID: "m", Code: "MIX", Kind: "music", Name: "Mix", Path: filepath.Dir(tracks[0].Path)})
		st.Queue = []Entry{{ID: "unselected", TrackID: folderPrefix + "m", Source: "GRADE TXT"}}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	r := request(t, a, "POST", "/api/take", map[string]any{}, "", owner, true)
	if r.Code != 200 {
		t.Fatalf("item sem escolha deve ser sinalizado, não bloquear motor: HTTP %d %s", r.Code, r.Body.String())
	}
	var response struct {
		Track Track `json:"track"`
	}
	if err := json.Unmarshal(r.Body.Bytes(), &response); err != nil {
		t.Fatal(err)
	}
	if response.Track.Kind != "missing" || response.Track.Path != "" {
		t.Fatalf("PLAY fez sorteio tardio: %+v", response.Track)
	}
	if len(a.store.state.Queue) != 0 {
		t.Fatal("item indisponível não foi consumido")
	}
}
