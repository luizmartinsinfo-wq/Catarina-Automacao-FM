package main

import (
	"encoding/json"
	"os"
	"path/filepath"
	"testing"
	"time"
)

func v49Fixture(t *testing.T) (*App, []Track, string, string) {
	t.Helper()
	a, songs := testApp(t)
	normal := filepath.Join(a.store.dir, "VINHETAS")
	overlay := filepath.Join(a.store.dir, "CARIMBOS")
	for _, folder := range []string{normal, overlay} {
		if err := os.MkdirAll(folder, 0700); err != nil {
			t.Fatal(err)
		}
	}
	jingle := filepath.Join(normal, "Catarina - Passagem.wav")
	carimbo := filepath.Join(overlay, "Artista - Carimbo.wav")
	for _, path := range []string{jingle, carimbo} {
		if err := writeTone(path, .5, 220); err != nil {
			t.Fatal(err)
		}
		if _, err := a.store.addFiles([]string{path}, "jingle", false); err != nil {
			t.Fatal(err)
		}
	}
	owner := "deck-test-owner-123456789"
	if r := request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	var vinheta string
	for _, track := range a.store.state.Tracks {
		if track.Path == jingle {
			vinheta = track.ID
		}
	}
	if vinheta == "" {
		t.Fatal("vinheta de passagem não cadastrada")
	}
	return a, songs, vinheta, owner
}

func takeV49(t *testing.T, a *App, owner string) Track {
	t.Helper()
	r := request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
	if r.Code != 200 {
		t.Fatalf("take %d: %s", r.Code, r.Body.String())
	}
	var response struct {
		Track Track `json:"track"`
	}
	if err := json.Unmarshal(r.Body.Bytes(), &response); err != nil {
		t.Fatal(err)
	}
	return response.Track
}

func TestV49MusicVinhetaMusicWithSavedPassageAndNoStampLibrary(t *testing.T) {
	a, songs, vinheta, owner := v49Fixture(t)
	if !a.store.state.Settings.MusicJingles {
		t.Fatal("passagem entre músicas deve vir ativada por padrão")
	}
	edit := &AudioEdit{Gain: 0.82, In: 0.05, Out: 0.45}
	if err := a.store.update(func(st *State) error {
		for i := range st.Tracks {
			if st.Tracks[i].ID == vinheta {
				st.Tracks[i].Edit = edit
			}
		}
		for i := 0; i < 3; i++ {
			st.Queue = append(st.Queue, Entry{ID: uid(), TrackID: songs[i].ID, BlockID: "grade-21h", BlockKind: "musical", BlockName: "Musical das 21", ScheduledAt: time.Now().Format(time.RFC3339)})
		}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	if got := takeV49(t, a, owner); got.ID != songs[0].ID {
		t.Fatal("música A não iniciou", got.ID)
	}
	if len(a.store.state.Queue) != 3 || a.store.state.Queue[0].TrackID != vinheta || a.store.state.Queue[0].Source != passageJingleSource || a.store.state.Queue[1].TrackID != songs[1].ID {
		t.Fatalf("fila não ficou música-vinheta-música: %+v", a.store.state.Queue)
	}
	if got := takeV49(t, a, owner); got.ID != vinheta || got.Edit == nil || got.Edit.In != .05 || got.Edit.Out != .45 || got.Edit.Gain != .82 {
		t.Fatalf("vinheta não respeitou a edição salva: %+v", got)
	}
	if len(a.store.state.Queue) != 2 {
		t.Fatal("vinheta duplicada")
	}
	if got := takeV49(t, a, owner); got.ID != songs[1].ID {
		t.Fatal("música C não iniciou", got.ID)
	}
	if len(a.store.state.Queue) != 2 || a.store.state.Queue[0].TrackID != vinheta || a.store.state.Queue[1].TrackID != songs[2].ID {
		t.Fatal("segunda passagem não foi inserida")
	}
	if got := takeV49(t, a, owner); got.ID != vinheta {
		t.Fatal("segunda vinheta incorreta", got.ID)
	}
	if got := takeV49(t, a, owner); got.ID != songs[2].ID || len(a.store.state.Queue) != 0 {
		t.Fatal("fim da sequência incorreto")
	}
}

func TestV49CommercialAndExplicitVinhetaAreNeverDuplicated(t *testing.T) {
	a, songs, vinheta, owner := v49Fixture(t)
	if err := a.store.update(func(st *State) error {
		st.Queue = []Entry{
			{ID: uid(), TrackID: songs[0].ID, BlockID: "musical-a", BlockKind: "musical"},
			{ID: uid(), TrackID: vinheta, BlockID: "musical-a", BlockKind: "musical"},
			{ID: uid(), TrackID: songs[1].ID, BlockID: "musical-a", BlockKind: "musical"},
			{ID: uid(), TrackID: songs[2].ID, BlockID: "comercial-b", BlockKind: "commercial"},
			{ID: uid(), TrackID: songs[1].ID, BlockID: "comercial-b", BlockKind: "commercial"},
		}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	takeV49(t, a, owner)
	if len(a.store.state.Queue) != 4 || a.store.state.Queue[0].TrackID != vinheta {
		t.Fatal("vinheta existente duplicada")
	}
	takeV49(t, a, owner)
	takeV49(t, a, owner)
	if len(a.store.state.Queue) != 2 {
		t.Fatal("passagem inserida no início do comercial")
	}
	takeV49(t, a, owner)
	if len(a.store.state.Queue) != 1 || a.store.state.Queue[0].TrackID != songs[1].ID {
		t.Fatal("passagem inserida dentro do comercial")
	}
}

func TestV49NoJingleOrDisabledModeNeverStopsMusic(t *testing.T) {
	a, songs := testApp(t)
	block := []Entry{{ID: uid(), TrackID: songs[0].ID, BlockID: "m", BlockKind: "musical"}, {ID: uid(), TrackID: songs[1].ID, BlockID: "m", BlockKind: "musical"}}
	if err := a.store.update(func(st *State) error { st.Queue = append([]Entry{}, block[1]); return nil }); err != nil {
		t.Fatal(err)
	}
	if inserted := a.store.queuePassageJingle(&a.store.state, block[0], songs[0], time.Now()); inserted || len(a.store.state.Queue) != 1 {
		t.Fatal("sem vinhetas não deve criar silêncio")
	}
	path := filepath.Join(a.store.dir, "vinheta.wav")
	if err := writeTone(path, .2, 220); err != nil {
		t.Fatal(err)
	}
	if _, err := a.store.addFiles([]string{path}, "jingle", false); err != nil {
		t.Fatal(err)
	}
	a.store.state.Settings.MusicJingles = false
	if inserted := a.store.queuePassageJingle(&a.store.state, block[0], songs[0], time.Now()); inserted || len(a.store.state.Queue) != 1 {
		t.Fatal("opção desativada não deve adicionar vinheta")
	}
}

func TestV49MusicFolderAndAutomaticCodeAreValidNextSongs(t *testing.T) {
	a, songs, _, _ := v49Fixture(t)
	st := &a.store.state
	if !isQueuedMusic(st, Entry{TrackID: "@MUSICA"}) {
		t.Fatal("comando automático MUSICA deve contar como música")
	}
	if isQueuedMusic(st, Entry{TrackID: "@VINHETA"}) {
		t.Fatal("comando VINHETA não é música")
	}
	if isQueuedMusic(st, Entry{TrackID: "@PAUSA"}) {
		t.Fatal("PAUSA não deve disparar vinheta")
	}
	st.AudioFolders = append(st.AudioFolders, AudioFolder{ID: "m", Code: "MUSICAS_87", Name: "Músicas", Path: a.store.dir, Kind: "music"}, AudioFolder{ID: "j", Code: "VINHETAS_87", Name: "Vinhetas", Path: a.store.dir, Kind: "jingle"})
	if !isQueuedMusic(st, Entry{TrackID: folderPrefix + "m"}) || isQueuedMusic(st, Entry{TrackID: folderPrefix + "j"}) {
		t.Fatal("códigos de pasta classificados incorretamente")
	}
	if !isQueuedMusic(st, Entry{TrackID: songs[0].ID}) {
		t.Fatal("áudio musical não reconhecido")
	}
}
