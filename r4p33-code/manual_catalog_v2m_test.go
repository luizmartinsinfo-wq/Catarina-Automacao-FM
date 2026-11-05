package main

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func TestV2MStartsWithNoAutomaticRadioCatalog(t *testing.T) {
	dir := t.TempDir()
	s, err := openStore(filepath.Join(dir, "dados"))
	if err != nil {
		t.Fatal(err)
	}
	cleanManualProfile(&s.state)
	if len(s.state.Roots) != 0 || len(s.state.AudioFolders) != 0 || len(s.state.SmartScripts) != 0 || len(s.state.SpeechCommands) != 0 || s.state.Settings.MediaRoot != "" {
		t.Fatalf("o perfil novo não está limpo: %+v", s.state)
	}
	for _, name := range []string{"MUSICAS", "VINHETAS", "COMERCIAIS", "GRADE", "MAPA", "CARIMBOS", "LOCUCOES", "TRILHAS_LOCUCAO"} {
		if _, err := os.Stat(filepath.Join(dir, name)); !os.IsNotExist(err) {
			t.Fatalf("criou uma pasta externa sem pedido: %s", name)
		}
	}
	if !strings.HasPrefix(s.rdsRoot, s.dir+string(filepath.Separator)) || !strings.HasPrefix(s.readingRoot, s.dir+string(filepath.Separator)) {
		t.Fatal("RDS ou LEITURA vazaram para a pasta do EXE")
	}
	if err := s.update(func(st *State) error {
		cleanManualProfile(st)
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	reopened, err := openStore(filepath.Join(dir, "dados"))
	if err != nil {
		t.Fatal(err)
	}
	if !reopened.state.ManualCodesOnly || len(reopened.state.SpeechCommands) != 0 || len(reopened.state.SmartScripts) != 0 {
		t.Fatal("os cadastros automáticos voltaram após reiniciar")
	}
}

func TestV2MSelectRootWithoutGeneratingFoldersButAudioGetsCodes(t *testing.T) {
	a, tracks := testApp(t)
	root := t.TempDir()
	before, err := os.ReadDir(root)
	if err != nil || len(before) != 0 {
		t.Fatal(err)
	}
	response := request(t, a, "POST", "/api/media-root", map[string]string{"path": root}, "", "", true)
	if response.Code != 200 || a.store.state.Settings.MediaRoot != root || len(a.store.state.AudioFolders) != 0 || len(a.store.state.Roots) != 0 {
		t.Fatalf("registrar raiz alterou o catálogo: %s", response.Body.String())
	}
	after, err := os.ReadDir(root)
	if err != nil || len(after) != 0 {
		t.Fatal("a raiz não ficou vazia", err)
	}
	invalid := filepath.Join(root, "NaoExiste")
	response = request(t, a, "POST", "/api/media-root", map[string]string{"path": invalid}, "", "", true)
	if response.Code != 400 || a.store.state.Settings.MediaRoot != root {
		t.Fatal("criou pasta raiz inexistente ou sobrescreveu a anterior")
	}
	if _, err := os.Stat(invalid); !os.IsNotExist(err) {
		t.Fatal("pasta inexistente foi criada")
	}
	// The root stays untouched, but existing audio files always have codes.
	if err := a.store.update(func(st *State) error {
		st.ManualCodesOnly = true
		for i := range st.Tracks {
			st.Tracks[i].Code = ""
		}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	for _, tr := range a.store.state.Tracks {
		if tr.Kind != "commercial" && tr.Code == "" {
			t.Fatalf("áudio sem código para %s", tr.Title)
		}
	}
	if len(tracks) == 0 {
		t.Fatal("fixture inválida")
	}
}

func TestV2MUnifiedFolderReceivesUniqueCodeAndNoDuplicates(t *testing.T) {
	a, tracks := testApp(t)
	path := filepath.Dir(tracks[0].Path)
	if err := a.store.update(func(st *State) error {
		st.ManualCodesOnly = true
		st.Settings.MediaRoot = path
		for i := range st.Tracks {
			st.Tracks[i].Code = ""
		}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	create := map[string]any{"folder": map[string]any{"name": "Músicas", "code": "", "path": path, "kind": "music", "recursive": false, "showInStudio": true}}
	r := request(t, a, "POST", "/api/audio-folder", create, "", "", true)
	if r.Code != 200 || len(a.store.state.AudioFolders) != 1 || !strings.HasPrefix(a.store.state.AudioFolders[0].Code, "P") {
		t.Fatalf("código automático da pasta ausente: %s", r.Body.String())
	}
	r = request(t, a, "POST", "/api/audio-folder", create, "", "", true)
	if r.Code != 400 || len(a.store.state.AudioFolders) != 1 {
		t.Fatal("pasta duplicada foi cadastrada", r.Body.String())
	}
	outside := filepath.Join(t.TempDir(), "fora")
	if err := os.Mkdir(outside, 0700); err != nil {
		t.Fatal(err)
	}
	r = request(t, a, "POST", "/api/audio-folder", map[string]any{"folder": map[string]any{"name": "Fora da raiz", "path": outside, "kind": "music"}}, "", "", true)
	if r.Code != 400 {
		t.Fatal("permitiu cadastro fora da raiz", r.Body.String())
	}
	for _, track := range a.store.state.Tracks {
		if track.Kind != "commercial" && track.Code == "" {
			t.Fatalf("faltou código para arquivo: %s", track.Title)
		}
	}
	id := a.store.state.AudioFolders[0].ID
	r = request(t, a, "POST", "/api/audio-folder", map[string]any{"folder": map[string]any{"id": id, "name": "Músicas", "code": "GAUCHA", "path": path, "kind": "music", "showInStudio": true}}, "", "", true)
	if r.Code != 200 || a.store.state.AudioFolders[0].Code != "GAUCHA" {
		t.Fatal("código manual não foi salvo", r.Body.String())
	}
}

func TestV2MClearCartAssignmentWithoutDeletingAudio(t *testing.T) {
	a, tracks := testApp(t)
	fill := map[string]any{"index": 0, "trackId": tracks[0].ID, "label": "Abertura", "shortcut": "F1", "loop": true, "color": "#aabbcc"}
	if r := request(t, a, "POST", "/api/carts", fill, "", "", true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	clear := map[string]any{"index": 0, "trackId": "", "label": "", "shortcut": "", "loop": false, "color": "", "next": "", "outputDevice": ""}
	if r := request(t, a, "POST", "/api/carts", clear, "", "", true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	if a.store.state.Carts[0] != "" || a.store.state.CartOptions[0].Label != "" || a.store.state.CartOptions[0].Shortcut != "" || a.store.state.CartOptions[0].Loop || a.store.state.CartOptions[0].Color != "" || len(a.store.state.Tracks) == 0 {
		t.Fatal("limpeza do botão apagou áudio ou deixou personalização residual")
	}
}
