package main

import (
	"bytes"
	"encoding/base64"
	"encoding/json"
	"io"
	"mime"
	"net/http"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
	"unicode/utf8"
)

func presetForTest(name, provider, voice string, auto bool) TTSPreset {
	return TTSPreset{Name: name, Provider: provider, Voice: voice, Instruction: "Fale com energia e naturalidade, em português brasileiro.", Speed: 1.2, AutoLoad: auto}
}
func savePresetForTest(t *testing.T, a *App, p TTSPreset) TTSPreset {
	t.Helper()
	r := request(t, a, "POST", "/api/tts-preset", map[string]any{"preset": p}, "", "", true)
	if r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	var result TTSPreset
	if e := json.Unmarshal(r.Body.Bytes(), &result); e != nil {
		t.Fatal(e)
	}
	return result
}
func TestNamedInstructionsPersistAndDefaultIsScopedToVoiceAndProvider(t *testing.T) {
	a, _ := testApp(t)
	first := savePresetForTest(t, a, presetForTest("Apresentação animada", "google", "Kore", true))
	second := savePresetForTest(t, a, presetForTest("Noticiário", "google", "Kore", false))
	savePresetForTest(t, a, presetForTest("Apresentação animada", "google", "Zephyr", true))
	savePresetForTest(t, a, presetForTest("Noticiário", "openai", "coral", true))
	second.AutoLoad = true
	second.Instruction = "Leia o noticiário com sobriedade."
	second = savePresetForTest(t, a, second)
	again, e := openStore(a.store.dir)
	if e != nil || len(again.state.TTSPresets) != 4 {
		t.Fatal("presets lost", e)
	}
	for _, p := range again.state.TTSPresets {
		if p.ID == first.ID && p.AutoLoad {
			t.Fatal("two automatic instructions for Kore")
		}
		if p.ID == second.ID && (p.Instruction != second.Instruction || p.Speed != 1.2 || !p.AutoLoad) {
			t.Fatal("saved instruction changed")
		}
		if p.Voice != "Kore" && !p.AutoLoad {
			t.Fatal("other voice default changed")
		}
	}
	r := request(t, a, "POST", "/api/tts-preset", map[string]any{"preset": map[string]string{"id": second.ID}, "remove": true}, "", "", true)
	if r.Code != 200 || len(a.store.state.TTSPresets) != 3 {
		t.Fatal("delete failed", r.Body.String())
	}
}
func TestInstructionValidationRejectsDuplicatesAndRollsBackInvalidEdits(t *testing.T) {
	a, _ := testApp(t)
	first := savePresetForTest(t, a, presetForTest("Locução", "google", "Kore", true))
	bad := []TTSPreset{presetForTest("locução", "google", "Kore", false), presetForTest("", "google", "Kore", true), presetForTest("Nome", "google", "invalid/voice", true), presetForTest("Nome", "openai", "Kore", true), presetForTest("Nome", "windows", "Microsoft", true)}
	p := presetForTest("Muito longa", "google", "Kore", true)
	p.Instruction = strings.Repeat("a", 6001)
	bad = append(bad, p)
	p = presetForTest("ID removido", "google", "Kore", true)
	p.ID = "does-not-exist"
	bad = append(bad, p)
	for _, p := range bad {
		r := request(t, a, "POST", "/api/tts-preset", map[string]any{"preset": p}, "", "", true)
		if r.Code != 400 || len(a.store.state.TTSPresets) != 1 || a.store.state.TTSPresets[0].ID != first.ID || !a.store.state.TTSPresets[0].AutoLoad {
			t.Fatal("invalid preset changed store", r.Body.String())
		}
	}
}
func TestLegacyStateAcceptsInstructionLibraryWithoutChangingQueue(t *testing.T) {
	s, tr := fixture(t)
	s.update(func(st *State) error {
		st.Queue = []Entry{{ID: "keep", TrackID: tr[0].ID}}
		st.PauseHold = true
		return nil
	})
	path := filepath.Join(s.dir, "cadastro.json")
	b, _ := os.ReadFile(path)
	var data map[string]any
	json.Unmarshal(b, &data)
	delete(data, "ttsPresets")
	b, _ = json.Marshal(data)
	os.WriteFile(path, b, 0600)
	again, e := openStore(s.dir)
	if e != nil || again.state.TTSPresets == nil || len(again.state.TTSPresets) != 0 || again.state.Queue[0].ID != "keep" || !again.state.PauseHold {
		t.Fatal("upgrade changed programming", e)
	}
}
func TestSpeechTitleAndFilenameAreMeaningfulSafeAndUnique(t *testing.T) {
	text := "Bom dia, Catarina FM! Confira as notícias de São João do Sul nesta manhã."
	title := speechTitle("", text)
	if !strings.Contains(title, "São João do Sul") {
		t.Fatal("generic generated title", title)
	}
	if got := speechTitle("  Abertura do\nBom Dia 87 ", text); got != "Abertura do Bom Dia 87" {
		t.Fatal("manual title changed", got)
	}
	if utf8.RuneCountInString(speechTitle("", strings.Repeat("á", 400))) > 90 {
		t.Fatal("title exceeds bound")
	}
	dir := t.TempDir()
	now := time.Date(2026, 10, 24, 8, 0, 0, 0, time.Local)
	q := SpeechRequest{Title: title, Voice: "Kore", Provider: "google"}
	first := speechPath(dir, q, now)
	second := speechPath(dir, q, now)
	if first == second || !strings.Contains(filepath.Base(first), "Bom-dia-Catarina-FM") || !strings.Contains(filepath.Base(first), "Kore") || !strings.HasSuffix(first, ".wav") {
		t.Fatal("unrecognizable filename", first)
	}
	q.Title = `../../CON : "<>|?* ` + strings.Repeat("á", 200)
	q.Voice = "voice_" + strings.Repeat("v", 240)
	q.Provider = "openai"
	path := speechPath(dir, q, now)
	name := filepath.Base(path)
	if filepath.Dir(path) != filepath.Join(dir, "media") || strings.ContainsAny(name, `\/:*?"<>|`) || len(name) > 170 || !strings.HasSuffix(name, ".mp3") {
		t.Fatal("unsafe filename", path)
	}
}
func TestSavedInstructionResolutionUsesCorrectVoiceAndKeepsTypedOverride(t *testing.T) {
	a, _ := testApp(t)
	p := savePresetForTest(t, a, presetForTest("Kore animada", "google", "Kore", true))
	q := SpeechRequest{PresetID: p.ID}
	if e := a.store.resolveSpeechPreset(&q); e != nil || q.Voice != "Kore" || q.Provider != "google" || q.Speed != p.Speed || q.Instruction != p.Instruction || q.presetName != p.Name {
		t.Fatal("preset not applied", q, e)
	}
	q = SpeechRequest{PresetID: p.ID, Provider: "google", Voice: "Kore", Instruction: "Versão ajustada só para este áudio", Speed: 1}
	if e := a.store.resolveSpeechPreset(&q); e != nil || q.Instruction == p.Instruction || q.Speed != 1 {
		t.Fatal("typed override lost")
	}
	for _, q := range []SpeechRequest{{PresetID: p.ID, Provider: "openai"}, {PresetID: p.ID, Voice: "Zephyr"}, {PresetID: "deleted"}} {
		if a.store.resolveSpeechPreset(&q) == nil {
			t.Fatal("wrong instruction association accepted")
		}
	}
}

type speechRoundTrip func(*http.Request) (*http.Response, error)

func (fn speechRoundTrip) RoundTrip(r *http.Request) (*http.Response, error) { return fn(r) }
func TestTTSGeneratesNamedFileAndDownloadWithPresetWithoutExternalCall(t *testing.T) {
	a, tr := testApp(t)
	p := savePresetForTest(t, a, presetForTest("Kore no rádio", "google", "Kore", true))
	wav, _ := os.ReadFile(tr[0].Path)
	original := http.DefaultTransport
	t.Cleanup(func() { http.DefaultTransport = original })
	calls := 0
	reject := false
	http.DefaultTransport = speechRoundTrip(func(r *http.Request) (*http.Response, error) {
		calls++
		if r.URL.Host != "generativelanguage.googleapis.com" {
			t.Fatal("unexpected external host")
		}
		var payload map[string]any
		json.NewDecoder(r.Body).Decode(&payload)
		encoded, _ := json.Marshal(payload)
		if !bytes.Contains(encoded, []byte("Kore")) || !bytes.Contains(encoded, []byte(p.Instruction)) {
			t.Fatal("saved instruction/voice missing", string(encoded))
		}
		status := 200
		body, _ := json.Marshal(map[string]any{"steps": []any{map[string]any{"type": "model_output", "content": []any{map[string]string{"type": "audio", "mime_type": "audio/wav", "data": base64.StdEncoding.EncodeToString(wav)}}}}})
		if reject {
			status = 403
			body = []byte(`{}`)
		}
		return &http.Response{StatusCode: status, Header: http.Header{"Content-Type": []string{"application/json"}}, Body: io.NopCloser(bytes.NewReader(body)), Request: r}, nil
	})
	text := "Bom dia, Catarina FM! Confira as notícias de São João do Sul."
	body := map[string]any{"presetId": p.ID, "text": text, "key": fakeGoogleCredential}
	r := request(t, a, "POST", "/api/tts", body, "", "", true)
	if r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	var got Track
	json.Unmarshal(r.Body.Bytes(), &got)
	if got.Title != speechTitle("", text) || got.Code != "L0001" || got.Speech == nil || got.Speech.Voice != "Kore" || got.Speech.PresetName != p.Name || !strings.Contains(filepath.Base(got.Path), "Bom-dia-Catarina-FM") || !strings.Contains(filepath.Base(got.Path), "Kore") {
		t.Fatal("generic or incomplete saved speech", got)
	}
	b, e := os.ReadFile(got.Path)
	if e != nil || len(b) != len(wav) || !bytes.Equal(b[:44], wav[:44]) || bytes.Equal(b, wav) {
		t.Fatal("generated WAV should be peak-normalized without changing its header/duration", e)
	}
	r = request(t, a, "GET", "/api/media/"+got.ID+"?download=1", nil, "", "", true)
	_, params, e := mime.ParseMediaType(r.Header().Get("Content-Disposition"))
	if r.Code != 200 || e != nil || params["filename"] != filepath.Base(got.Path) || !bytes.Equal(r.Body.Bytes(), b) {
		t.Fatal("download name/data wrong", r.Header(), e)
	}
	body["title"] = "Abertura Bom Dia 87"
	r = request(t, a, "POST", "/api/tts", body, "", "", true)
	if r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	json.Unmarshal(r.Body.Bytes(), &got)
	if got.Title != "Abertura Bom Dia 87" || !strings.Contains(filepath.Base(got.Path), "Abertura-Bom-Dia-87") {
		t.Fatal("manual name ignored")
	}
	reject = true
	r = request(t, a, "POST", "/api/tts", body, "", "", true)
	files, _ := os.ReadDir(filepath.Join(a.store.dir, "media"))
	if r.Code != 400 || len(a.store.state.Tracks) != 5 || len(files) != 2 || calls != 3 {
		t.Fatal("failed synthesis saved a false file", r.Code, len(files), calls)
	}
	data, _ := os.ReadFile(filepath.Join(a.store.dir, "cadastro.json"))
	if bytes.Contains(data, []byte(fakeGoogleCredential)) {
		t.Fatal("key leaked into speech metadata")
	}
}
