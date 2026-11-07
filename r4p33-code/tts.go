package main

import (
	"bytes"
	"context"
	"encoding/binary"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"math"
	"net/http"
	"os"
	"path/filepath"
	"strings"
	"sync"
	"time"
	"unicode/utf8"
)

var ttsLock sync.Mutex

type Voice struct {
	Name    string `json:"name"`
	Culture string `json:"culture"`
}

func (a *App) voices(w http.ResponseWriter, r *http.Request) {
	if !isWindows() {
		send(w, map[string]any{"voices": []Voice{}, "localAvailable": false})
		return
	}
	ctx, cancel := context.WithTimeout(r.Context(), 20*time.Second)
	defer cancel()
	out, e := runPS(ctx, `$ErrorActionPreference='Stop'; [Console]::OutputEncoding=[Text.Encoding]::UTF8; Add-Type -AssemblyName System.Speech; $s=New-Object System.Speech.Synthesis.SpeechSynthesizer; $v=@($s.GetInstalledVoices() | Where-Object {$_.Enabled} | ForEach-Object { @{name=$_.VoiceInfo.Name; culture=$_.VoiceInfo.Culture.Name} }); ConvertTo-Json -InputObject $v -Compress; $s.Dispose()`, nil)
	if e != nil {
		fail(w, e, 400)
		return
	}
	voices := []Voice{}
	if e = json.Unmarshal(bytes.TrimPrefix(bytes.TrimSpace(out), []byte{239, 187, 191}), &voices); e != nil {
		fail(w, errors.New("não foi possível ler as vozes instaladas"), 400)
		return
	}
	send(w, map[string]any{"voices": voices, "localAvailable": len(voices) > 0})
}

type SpeechRequest struct {
	Provider    string  `json:"provider"`
	Title       string  `json:"title"`
	Text        string  `json:"text"`
	Voice       string  `json:"voice"`
	Style       string  `json:"style"`
	Speed       float64 `json:"speed"`
	Key         string  `json:"key"`
	Scene       string  `json:"scene"`
	Context     string  `json:"context"`
	Instruction string  `json:"instruction"`
	PresetID    string  `json:"presetId,omitempty"`
	presetName  string
}

func (a *App) tts(w http.ResponseWriter, r *http.Request) {
	var q SpeechRequest
	if !decode(w, r, &q) {
		return
	}
	if e := a.store.resolveSpeechPreset(&q); e != nil {
		fail(w, e, 400)
		return
	}
	if strings.TrimSpace(q.Text) == "" || utf8.RuneCountInString(q.Text) > 4000 || utf8.RuneCountInString(q.Title) > 200 || q.Speed < 0.5 || q.Speed > 2 || !finite(q.Speed) || len(q.Style) > 2000 || utf8.RuneCountInString(q.Instruction) > 6000 {
		fail(w, errors.New("use até 4.000 caracteres no texto, 200 no título e velocidade entre 0,5 e 2"), 400)
		return
	}
	q.Title = speechTitle(q.Title, q.Text)
	ctx, cancel := context.WithTimeout(r.Context(), 120*time.Second)
	defer cancel()
	path := speechPath(a.store.dir, q, time.Now())
	if e := a.generateSpeech(ctx, q, path); e != nil {
		os.Remove(path)
		fail(w, e, 400)
		return
	}
	t, e := a.store.saveSpeech(q, path)
	if e != nil {
		os.Remove(path)
		fail(w, e, 500)
		return
	}
	send(w, t)
}

// All callers use the same synthesis lock and saved credentials. Tests inject
// a real WAV writer; production never changes provider or model on failure.
func (a *App) generateSpeech(ctx context.Context, q SpeechRequest, path string) error {
	if !ttsLock.TryLock() {
		return errors.New("já existe uma locução sendo gerada; aguarde")
	}
	defer ttsLock.Unlock()
	if a.synthesize != nil {
		return a.synthesize(ctx, q, path)
	}
	if q.Key == "" && credentialProvider(q.Provider) {
		key, e := a.store.loadCredential(q.Provider)
		if e != nil {
			return e
		}
		q.Key = key
	}
	var err error
	switch q.Provider {
	case "windows":
		err = nativeSpeech(ctx, q, path)
	case "google":
		if q.Key == "" {
			q.Key = os.Getenv("GEMINI_API_KEY")
		}
		if q.Key == "" {
			q.Key = os.Getenv("GOOGLE_API_KEY")
		}
		err = googleSpeech(ctx, q, path, "https://generativelanguage.googleapis.com/v1beta/interactions", &http.Client{Timeout: 110 * time.Second})
	case "elevenlabs":
		if q.Key == "" { q.Key = os.Getenv("ELEVENLABS_API_KEY") }
		err = elevenLabsSpeech(ctx, q, path, "https://api.elevenlabs.io", &http.Client{Timeout: 110 * time.Second})
	case "openai":
		if q.Instruction != "" {
			q.Style = q.Instruction
		}
		if q.Key == "" {
			q.Key = os.Getenv("OPENAI_API_KEY")
		}
		err = cloudSpeech(ctx, q, path, "https://api.openai.com/v1/audio/speech", &http.Client{Timeout: 110 * time.Second})
	default:
		return errors.New("serviço de voz inválido")
	}
	if err != nil {
		return err
	}
	// Normalization is applied to the newly synthesized recording, before it
	// enters the library. Imported music, commercials and other audio are intact.
	return normalizeGeneratedSpeech(path)
}
func nativeSpeech(ctx context.Context, q SpeechRequest, path string) error {
	input := strings.TrimSuffix(path, filepath.Ext(path)) + ".json"
	b, _ := json.Marshal(map[string]any{"text": q.Text, "voice": q.Voice, "rate": int(math.Round((q.Speed - 1) * 6)), "output": path})
	if e := os.WriteFile(input, b, 0600); e != nil {
		return e
	}
	defer os.Remove(input)
	_, e := runPS(ctx, `$ErrorActionPreference='Stop'; Add-Type -AssemblyName System.Speech; $q=[IO.File]::ReadAllText($env:CATARINA_SPEECH_INPUT,[Text.Encoding]::UTF8) | ConvertFrom-Json; $s=New-Object System.Speech.Synthesis.SpeechSynthesizer; try {if($q.voice){$s.SelectVoice($q.voice)}; $s.Rate=[int]$q.rate; $s.SetOutputToWaveFile($q.output); $s.Speak([string]$q.text)} finally {$s.Dispose()}`, []string{"CATARINA_SPEECH_INPUT=" + input})
	return e
}
func openAIVoiceAllowed(voice string) bool {
	for _, v := range []string{"alloy", "ash", "ballad", "coral", "echo", "fable", "nova", "onyx", "sage", "shimmer", "verse", "marin", "cedar"} {
		if voice == v {
			return true
		}
	}
	return false
}
func cloudSpeech(ctx context.Context, q SpeechRequest, path, endpoint string, client *http.Client) error {
	if len(q.Key) < 15 || strings.ContainsAny(q.Key, "\r\n") {
		return errors.New("informe uma chave válida da API OpenAI")
	}
	if !openAIVoiceAllowed(q.Voice) {
		return errors.New("voz OpenAI inválida")
	}
	body, _ := json.Marshal(map[string]any{"model": "gpt-4o-mini-tts", "input": q.Text, "voice": q.Voice, "instructions": q.Style, "response_format": "mp3", "speed": q.Speed})
	req, e := http.NewRequestWithContext(ctx, http.MethodPost, endpoint, bytes.NewReader(body))
	if e != nil {
		return e
	}
	req.Header.Set("Authorization", "Bearer "+q.Key)
	req.Header.Set("Content-Type", "application/json")
	resp, e := client.Do(req)
	if e != nil {
		return errors.New("falha ao acessar o serviço TTS; confira a conexão")
	}
	defer resp.Body.Close()
	if resp.StatusCode < 200 || resp.StatusCode > 299 {
		return fmt.Errorf("o serviço TTS respondeu HTTP %d; confira chave, saldo, permissões e limites da API", resp.StatusCode)
	}
	audio, e := io.ReadAll(io.LimitReader(resp.Body, (25<<20)+1))
	if e != nil || len(audio) == 0 || len(audio) > 25<<20 {
		return errors.New("arquivo TTS vazio, incompleto ou maior que 25 MB")
	}
	// A successful JSON error/proxy page must never be saved as an MP3.
	isMP3 := len(audio) >= 3 && (string(audio[:3]) == "ID3" || (audio[0] == 0xff && audio[1]&0xe0 == 0xe0))
	if !isMP3 {
		return errors.New("o serviço não retornou um MP3 reconhecível")
	}
	return os.WriteFile(path, audio, 0600)
}

func (a *App) demo(w http.ResponseWriter, r *http.Request) {
	type spec struct {
		title, kind   string
		seconds, freq float64
	}
	specs := []spec{{"Teste musical A — sinal sintético", "music", 12, 220}, {"Teste musical B — sinal sintético", "music", 10, 330}, {"Vinheta de teste — sinal sintético", "jingle", 1.6, 660}, {"Trilha de teste — sinal sintético", "bed", 8, 165}, {"Comercial de teste — sinal sintético", "commercial", 4, 440}}
	tracks := []Track{}
	for _, sp := range specs {
		path := filepath.Join(a.store.dir, "media", "teste-"+uid()+".wav")
		if e := writeTone(path, sp.seconds, sp.freq); e != nil {
			fail(w, e, 500)
			return
		}
		t := trackFromPath(path, sp.kind)
		t.Title = sp.title
		t.Artist = "Áudio de demonstração"
		t.Duration = sp.seconds
		tracks = append(tracks, t)
	}
	e := a.store.update(func(st *State) error {
		st.Tracks = append(st.Tracks, tracks...)
		for _, t := range tracks[:2] {
			st.Queue = append(st.Queue, Entry{ID: uid(), TrackID: t.ID, Source: "Teste"})
		}
		st.Carts[0] = tracks[2].ID
		return nil
	})
	done(w, e)
}
func writeTone(path string, seconds, freq float64) error {
	const rate = 22050
	n := int(seconds * rate)
	f, e := os.Create(path)
	if e != nil {
		return e
	}
	defer f.Close()
	header := new(bytes.Buffer)
	header.WriteString("RIFF")
	binary.Write(header, binary.LittleEndian, uint32(36+n*2))
	header.WriteString("WAVEfmt ")
	binary.Write(header, binary.LittleEndian, uint32(16))
	for _, v := range []any{uint16(1), uint16(1), uint32(rate), uint32(rate * 2), uint16(2), uint16(16)} {
		binary.Write(header, binary.LittleEndian, v)
	}
	header.WriteString("data")
	binary.Write(header, binary.LittleEndian, uint32(n*2))
	if _, e = f.Write(header.Bytes()); e != nil {
		return e
	}
	b := make([]byte, n*2)
	for i := 0; i < n; i++ {
		t := float64(i) / rate
		env := math.Min(1, math.Min(t/0.07, (seconds-t)/0.15))
		pulse := 0.65 + 0.35*math.Sin(t*math.Pi*2*2)
		v := int16(2400 * env * pulse * (math.Sin(t*2*math.Pi*freq) + 0.2*math.Sin(t*2*math.Pi*freq*1.5)))
		binary.LittleEndian.PutUint16(b[i*2:], uint16(v))
	}
	_, e = f.Write(b)
	return e
}
