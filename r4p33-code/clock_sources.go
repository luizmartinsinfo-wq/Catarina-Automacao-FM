package main

import (
	"context"
	"crypto/sha256"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net/http"
	"os"
	"path/filepath"
	"strings"
	"time"
)

type ClockConfig struct {
	Source   string `json:"source"`
	PresetID string `json:"presetId"`
	Folder   string `json:"folder"`
	Voice    string `json:"voice"`
}
type ClockMedia struct {
	Audio     []byte `json:"audio"`
	MIME      string `json:"mimeType"`
	Minute    int64  `json:"minute"`
	Track     Track  `json:"track"`
	Signature string `json:"-"`
}

func clockConfig(s Settings) ClockConfig {
	source := s.ClockSource
	if source == "" {
		source = "windows"
	}
	return ClockConfig{Source: source, PresetID: s.ClockPresetID, Folder: s.ClockFolder, Voice: s.ClockVoice}
}
func validClockConfig(c ClockConfig) error {
	if c.Source != "windows" && c.Source != "tts" && c.Source != "files" {
		return errors.New("origem da hora certa inválida")
	}
	if len(c.Voice) > 500 || len(c.PresetID) > 128 || len(c.Folder) > 4096 || strings.ContainsAny(c.Folder, "\x00\r\n") {
		return errors.New("configuração da hora certa inválida")
	}
	if c.Folder != "" && !filepath.IsAbs(c.Folder) {
		return errors.New("informe o caminho completo da pasta do banco HC")
	}
	if c.Source == "files" && c.Folder == "" {
		return errors.New("escolha a pasta dos arquivos HHMM.mp3")
	}
	return nil
}
func scheduledSpeechPreset(st *State, id string, at time.Time) (TTSPreset, error) {
	if id == "" {
		id = st.SpeechAutomation.DefaultPresetID
		for _, rule := range st.SpeechAutomation.Rules {
			if voiceRuleApplies(rule, at) {
				id = rule.PresetID
				break
			}
		}
	}
	p, ok := presetIn(st, id)
	if !ok {
		return p, errors.New("escolha uma instrução/voz TTS salva ou configure o locutor padrão por horário em Locutores TTS")
	}
	return p, nil
}
func clockIdentity(st *State, at time.Time) (ClockConfig, TTSPreset, string, error) {
	c := clockConfig(st.Settings)
	var p TTSPreset
	if e := validClockConfig(c); e != nil {
		return c, p, "", e
	}
	if c.Source == "tts" {
		var e error
		p, e = scheduledSpeechPreset(st, c.PresetID, at)
		if e != nil {
			return c, p, "", e
		}
	}
	b, _ := json.Marshal(struct {
		Config ClockConfig
		Preset TTSPreset
	}{c, p})
	sum := sha256.Sum256(b)
	return c, p, hex.EncodeToString(sum[:]), nil
}
func validClockAudio(audio []byte, mime string) bool {
	if len(audio) > 25<<20 {
		return false
	}
	if mime == "audio/wav" {
		return len(audio) >= 44 && string(audio[:4]) == "RIFF" && string(audio[8:12]) == "WAVE"
	}
	if mime != "audio/mpeg" || len(audio) < 24 {
		return false
	}
	offset := 0
	if len(audio) >= 10 && string(audio[:3]) == "ID3" {
		size := 0
		for _, b := range audio[6:10] {
			if b > 127 {
				return false
			}
			size = (size << 7) | int(b)
		}
		offset = 10 + size
		if audio[5]&0x10 != 0 {
			offset += 10
		}
		if offset > len(audio)-4 {
			return false
		}
	}
	end := len(audio) - 4
	if end > offset+131072 {
		end = offset + 131072
	}
	for i := offset; i <= end; i++ {
		b := audio[i : i+4]
		if b[0] == 0xff && b[1]&0xe0 == 0xe0 && b[1]&0x18 != 0x08 && b[1]&6 != 0 && b[2]>>4 > 0 && b[2]>>4 < 15 && b[2]&0x0c != 0x0c {
			return true
		}
	}
	return false
}
func readClockAudio(path, mime string) ([]byte, error) {
	f, e := os.Open(path)
	if e != nil {
		return nil, e
	}
	defer f.Close()
	info, e := f.Stat()
	if e != nil || !info.Mode().IsRegular() || info.Size() > 25<<20 {
		return nil, errors.New("arquivo HC inválido ou maior que 25 MB")
	}
	b, e := io.ReadAll(io.LimitReader(f, (25<<20)+1))
	if e != nil || !validClockAudio(b, mime) {
		return nil, errors.New("o banco HC contém um áudio inválido ou incompleto")
	}
	return b, nil
}

type ClockBank struct {
	Count            int    `json:"count"`
	CurrentFile      string `json:"currentFile"`
	CurrentAvailable bool   `json:"currentAvailable"`
}

func clockBankFiles(folder string, at time.Time) (ClockBank, map[string]string, error) {
	report := ClockBank{CurrentFile: at.Format("1504") + ".mp3"}
	if !filepath.IsAbs(folder) {
		return report, nil, errors.New("escolha uma pasta com caminho completo")
	}
	entries, e := os.ReadDir(folder)
	if e != nil {
		return report, nil, errors.New("não foi possível abrir a pasta do banco HC")
	}
	if len(entries) > 20000 {
		return report, nil, errors.New("a pasta do banco HC tem mais de 20.000 itens")
	}
	files := map[string]string{}
	for _, f := range entries {
		if f.IsDir() || f.Type()&os.ModeSymlink != 0 {
			continue
		}
		name := strings.ToLower(f.Name())
		if len(name) != 8 || name[4:] != ".mp3" {
			continue
		}
		parsed, e := time.Parse("1504", name[:4])
		if e != nil || parsed.Format("1504") != name[:4] {
			continue
		}
		if _, exists := files[name]; exists {
			return report, nil, fmt.Errorf("há arquivos duplicados para %s; mantenha somente um", name)
		}
		files[name] = filepath.Join(folder, f.Name())
	}
	report.Count = len(files)
	_, report.CurrentAvailable = files[report.CurrentFile]
	return report, files, nil
}
func (a *App) checkClockBank(w http.ResponseWriter, r *http.Request) {
	var q struct {
		Path string `json:"path"`
	}
	if !decode(w, r, &q) {
		return
	}
	report, _, e := clockBankFiles(strings.TrimSpace(q.Path), time.Now())
	if e != nil {
		fail(w, e, 400)
		return
	}
	send(w, report)
}
func (a *App) clockSettings(w http.ResponseWriter, r *http.Request) {
	var c ClockConfig
	if !decode(w, r, &c) {
		return
	}
	c.Folder = strings.TrimSpace(c.Folder)
	if e := validClockConfig(c); e != nil {
		fail(w, e, 400)
		return
	}
	if c.Source == "files" {
		if _, _, e := clockBankFiles(c.Folder, time.Now()); e != nil {
			fail(w, e, 400)
			return
		}
	}
	done(w, a.store.update(func(st *State) error {
		if c.PresetID != "" {
			if _, ok := presetIn(st, c.PresetID); !ok {
				return errors.New("instrução/voz salva não encontrada")
			}
		}
		if c.Source == "tts" && c.PresetID == "" && st.SpeechAutomation.DefaultPresetID == "" && len(st.SpeechAutomation.Rules) == 0 {
			return errors.New("escolha uma voz TTS salva ou configure o locutor por horário")
		}
		st.Settings.ClockSource = c.Source
		st.Settings.ClockPresetID = c.PresetID
		st.Settings.ClockFolder = c.Folder
		st.Settings.ClockVoice = c.Voice
		return nil
	}))
}
func (a *App) aiClockAudio(ctx context.Context, q SpeechRequest) ([]byte, string, error) {
	mime, ext := "audio/wav", ".wav"
	if q.Provider == "openai" {
		mime, ext = "audio/mpeg", ".mp3"
	}
	b, _ := json.Marshal(q)
	sum := sha256.Sum256(append([]byte("hc-ai-v1/"), b...))
	dir := filepath.Join(a.store.dir, "hc-cache")
	if e := os.MkdirAll(dir, 0700); e != nil {
		return nil, mime, e
	}
	path := filepath.Join(dir, hex.EncodeToString(sum[:16])+ext)
	if audio, e := readClockAudio(path, mime); e == nil {
		return audio, mime, nil
	}
	f, e := os.CreateTemp(dir, "hc-ai-*"+ext)
	if e != nil {
		return nil, mime, e
	}
	temp := f.Name()
	f.Close()
	defer os.Remove(temp)
	if e = a.generateSpeech(ctx, q, temp); e != nil {
		return nil, mime, e
	}
	audio, e := readClockAudio(temp, mime)
	if e != nil {
		return nil, mime, e
	}
	if e = ctx.Err(); e != nil {
		return nil, mime, e
	}
	if e = os.Rename(temp, path); e != nil {
		return nil, mime, e
	}
	return audio, mime, nil
}
func (a *App) clockMedia(ctx context.Context, now func() time.Time) (*ClockMedia, error) {
	a.store.clockMu.Lock()
	defer a.store.clockMu.Unlock()
	for attempt := 0; attempt < 2; attempt++ {
		if e := ctx.Err(); e != nil {
			return nil, e
		}
		at := now()
		a.store.mu.Lock()
		config, preset, signature, e := clockIdentity(&a.store.state, at)
		a.store.mu.Unlock()
		if e != nil {
			return nil, e
		}
		tr := virtualTrack("@HC")
		tr.Title = "Hora certa · " + at.Format("15:04")
		mime := "audio/wav"
		var audio []byte
		switch config.Source {
		case "files":
			report, files, err := clockBankFiles(config.Folder, at)
			if err != nil {
				return nil, err
			}
			path := files[report.CurrentFile]
			if path == "" {
				return nil, fmt.Errorf("HC %s: arquivo %s ausente no banco", at.Format("15:04"), report.CurrentFile)
			}
			mime = "audio/mpeg"
			audio, e = readClockAudio(path, mime)
			tr.Artist = "Banco de hora certa · " + report.CurrentFile
		case "tts":
			q := SpeechRequest{Provider: preset.Provider, Voice: preset.Voice, Instruction: preset.Instruction, Speed: preset.Speed, PresetID: preset.ID, presetName: preset.Name, Title: tr.Title, Text: clockPhrase(at)}
			audio, mime, e = a.aiClockAudio(ctx, q)
			tr.Artist = "Voz sintética · " + preset.Provider + " · " + preset.Voice
			tr.Speech = &SpeechMetadata{Provider: preset.Provider, Voice: preset.Voice, PresetID: preset.ID, PresetName: preset.Name, Text: q.Text, CommandCode: "HC"}
		case "windows":
			speak := nativeSpeech
			if a.synthesize != nil {
				speak = a.generateSpeech
			}
			nativeCtx, cancel := context.WithTimeout(ctx, 20*time.Second)
			audio, at, e = prepareClockWAV(nativeCtx, a.store.dir, config.Voice, now, speak)
			cancel()
			tr.Title = "Hora certa · " + at.Format("15:04")
		}
		if e != nil {
			return nil, e
		}
		current := now()
		a.store.mu.Lock()
		_, _, currentSignature, err := clockIdentity(&a.store.state, current)
		a.store.mu.Unlock()
		if err != nil {
			return nil, err
		}
		if at.Unix()/60 != current.Unix()/60 || currentSignature != signature {
			continue
		}
		if e := ctx.Err(); e != nil {
			return nil, e
		}
		return &ClockMedia{Audio: audio, MIME: mime, Minute: at.Unix() / 60, Track: tr, Signature: signature}, nil
	}
	return nil, errors.New("o minuto ou locutor mudou durante a preparação do HC; tente novamente")
}
