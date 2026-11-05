package main

import (
	"encoding/json"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

func TestR3EveryAudioExceptCommercialGetsUniquePersistentCode(t *testing.T) {
	st := defaults()
	st.ManualCodesOnly = true
	st.Tracks = []Track{
		{ID: "musica", Path: filepath.Join(t.TempDir(), "Um.mp3"), Kind: "music"},
		{ID: "vinheta", Path: filepath.Join(t.TempDir(), "Dois.mp3"), Kind: "jingle"},
		{ID: "voz", Path: filepath.Join(t.TempDir(), "Tres.mp3"), Kind: "voice"},
		{ID: "noticia", Path: filepath.Join(t.TempDir(), "Quatro.mp3"), Kind: "news"},
		{ID: "trilha", Path: filepath.Join(t.TempDir(), "Cinco.mp3"), Kind: "bed"},
		{ID: "comercial", Path: filepath.Join(t.TempDir(), "Sem prefixo.mp3"), Kind: "commercial"},
		{ID: "mapa", Path: filepath.Join(t.TempDir(), "C099 exemplo.mp3"), Kind: "commercial"},
	}
	if changed, err := ensureTrackCodes(&st); err != nil || !changed {
		t.Fatal(changed, err)
	}
	want := []string{"M0001", "V0001", "L0001", "N0001", "T0001", "", "C099"}
	for i, tr := range st.Tracks {
		if tr.Code != want[i] {
			t.Errorf("%s: %q, desejado %q", tr.ID, tr.Code, want[i])
		}
	}
	st.Tracks[0].Code = "MINHA_MUSICA"
	st.Tracks = append(st.Tracks, Track{ID: "nova", Path: filepath.Join(t.TempDir(), "Nova.mp3"), Kind: "music"})
	if _, err := ensureTrackCodes(&st); err != nil || st.Tracks[len(st.Tracks)-1].Code != "M0002" {
		t.Fatalf("código editado foi reciclado: %q, %v", st.Tracks[len(st.Tracks)-1].Code, err)
	}
	st.Tracks = append(st.Tracks, Track{ID: "tentativa", Path: filepath.Join(t.TempDir(), "Outra.mp3"), Kind: "jingle", Code: "M0002"})
	if _, err := ensureTrackCodes(&st); err == nil {
		t.Fatal("aceitou código duplicado entre categorias")
	}
}

func TestR3DeletedAudioCodeNeverReusedAfterRestart(t *testing.T) {
	dir := t.TempDir()
	s, err := openStore(filepath.Join(dir, "dados"))
	if err != nil {
		t.Fatal(err)
	}
	first := filepath.Join(dir, "primeira.mp3")
	if err := os.WriteFile(first, []byte("audio"), 0600); err != nil {
		t.Fatal(err)
	}
	if _, err := s.addFiles([]string{first}, "music", false); err != nil {
		t.Fatal(err)
	}
	code := s.state.Tracks[0].Code
	if err := s.update(func(st *State) error { st.Tracks = nil; st.Tracks = []Track{}; return nil }); err != nil {
		t.Fatal(err)
	}
	reopened, err := openStore(s.dir)
	if err != nil {
		t.Fatal(err)
	}
	second := filepath.Join(dir, "segunda.mp3")
	if err := os.WriteFile(second, []byte("audio"), 0600); err != nil {
		t.Fatal(err)
	}
	if _, err := reopened.addFiles([]string{second}, "music", false); err != nil {
		t.Fatal(err)
	}
	if next := reopened.state.Tracks[0].Code; next == code || next == "" {
		t.Fatalf("código %q foi reutilizado como %q", code, next)
	}
}

func TestR3NewFilesFromAllRegisteredAudioRootsAndReopen(t *testing.T) {
	dir := t.TempDir()
	s, err := openStore(filepath.Join(dir, "dados"))
	if err != nil {
		t.Fatal(err)
	}
	root := filepath.Join(dir, "midias")
	for _, kind := range []string{"music", "jingle", "voice", "news", "bed", "commercial"} {
		path := filepath.Join(root, kind)
		if err := os.MkdirAll(path, 0700); err != nil {
			t.Fatal(err)
		}
		name := "arquivo.mp3"
		if kind == "commercial" {
			name = "C055 anúncio.mp3"
		}
		if err := os.WriteFile(filepath.Join(path, name), []byte("teste"), 0600); err != nil {
			t.Fatal(err)
		}
		if err := s.update(func(st *State) error {
			st.Roots = append(st.Roots, FolderRoot{Path: path, Name: kind, Kind: kind})
			return nil
		}); err != nil {
			t.Fatal(err)
		}
	}
	s.refreshAudioFolderCatalog(time.Now())
	if len(s.state.Tracks) != 6 {
		t.Fatalf("faltaram arquivos: %d", len(s.state.Tracks))
	}
	codes := map[string]string{}
	for _, tr := range s.state.Tracks {
		if tr.Code == "" || codes[tr.Code] != "" {
			t.Fatalf("código vazio ou repetido: %+v", tr)
		}
		codes[tr.Code] = tr.Path
	}
	reopened, err := openStore(s.dir)
	if err != nil {
		t.Fatal(err)
	}
	for _, tr := range reopened.state.Tracks {
		if codes[tr.Code] != tr.Path {
			t.Fatalf("código mudou após reiniciar: %+v", tr)
		}
	}
	newFile := filepath.Join(root, "music", "mais uma.mp3")
	if err := os.WriteFile(newFile, []byte("teste"), 0600); err != nil {
		t.Fatal(err)
	}
	reopened.refreshAudioFolderCatalog(time.Now().Add(61 * time.Second))
	if len(reopened.state.Tracks) != 7 {
		t.Fatal("novo áudio não entrou automaticamente")
	}
	if tr := reopened.state.Tracks[6]; tr.Code == "" || codes[tr.Code] != "" {
		t.Fatalf("novo código duplicado: %+v", tr)
	}
}

func TestR3CodesForPromptTTSFolderAndReadingInTextos(t *testing.T) {
	a, _ := testApp(t)
	owner := "r3-code-owner-123456789"
	if res := request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true); res.Code != 200 {
		t.Fatal(res.Body.String())
	}
	root := t.TempDir()
	if err := os.WriteFile(filepath.Join(a.store.readingRoot, "ANTIGO.txt"), []byte("Preservar"), 0600); err != nil {
		t.Fatal(err)
	}
	if err := a.store.update(func(st *State) error { st.Settings.MediaRoot = root; return nil }); err != nil {
		t.Fatal(err)
	}
	media := filepath.Join(root, "VINHETAS")
	if err := os.Mkdir(media, 0700); err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(filepath.Join(media, "nova.mp3"), []byte("teste"), 0600); err != nil {
		t.Fatal(err)
	}
	created := request(t, a, "POST", "/api/audio-folder", map[string]any{"folder": AudioFolder{Name: "Vinhetas", Path: media, Kind: "jingle"}}, "", "", true)
	if created.Code != 200 || !strings.HasPrefix(a.store.state.AudioFolders[0].Code, "P") {
		t.Fatal("pasta sem código", created.Body.String())
	}
	cmd := SpeechCommand{Name: "Fala curta", Type: "texto", Text: "Olá, ouvintes!"}
	res := request(t, a, "POST", "/api/speech-command", map[string]any{"command": cmd}, "", "", true)
	if res.Code != 200 {
		t.Fatal("TTS:", res.Body.String())
	}
	var saved SpeechCommand
	if err := json.Unmarshal(res.Body.Bytes(), &saved); err != nil || !strings.HasPrefix(saved.Code, "Q") {
		t.Fatal("TTS sem código", err, saved)
	}
	script := SmartScript{ID: "roteiro-unico", Name: "Abertura", Mode: "prompt", Policy: "fresh", Text: "Crie uma abertura da rádio."}
	res = request(t, a, "POST", "/api/smart-script", map[string]any{"script": script}, "", owner, true)
	if res.Code != 200 {
		t.Fatal("prompt:", res.Body.String())
	}
	if got, _ := findSmartScript(&a.store.state, script.ID); !strings.HasPrefix(got.Code, "S") {
		t.Fatalf("prompt sem código: %+v", got)
	}
	res = request(t, a, "POST", "/api/reading", map[string]any{"title": "Texto novo", "text": "Bom dia, Catarina!"}, "", owner, true)
	if res.Code != 200 {
		t.Fatal("texto:", res.Body.String())
	}
	var reading struct {
		Code string `json:"code"`
	}
	if err := json.Unmarshal(res.Body.Bytes(), &reading); err != nil || !strings.HasPrefix(reading.Code, "R") {
		t.Fatal("leitura sem código", err, reading)
	}
	for _, filename := range []string{reading.Code + ".txt", "ANTIGO.txt"} {
		if _, err := os.Stat(filepath.Join(root, "Textos", filename)); err != nil {
			t.Fatalf("Textos/%s ausente: %v", filename, err)
		}
	}
	if _, err := os.Stat(filepath.Join(a.store.readingRoot, "ANTIGO.txt")); err != nil {
		t.Fatal("arquivo original foi perdido", err)
	}
	if _, err := openStore(a.store.dir); err != nil {
		t.Fatal("reinício falhou:", err)
	}
	used := map[string]bool{}
	for _, tr := range planTracks(&a.store.state) {
		if tr.Code == "" || used[tr.Code] {
			t.Fatalf("item da grade sem código exclusivo: %+v", tr)
		}
		used[tr.Code] = true
	}
}
