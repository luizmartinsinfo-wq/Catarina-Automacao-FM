package main

import (
	"errors"
	"fmt"
	"net/http"
	"path/filepath"
	"strings"
	"time"
	"unicode"
	"unicode/utf8"
)

type TTSPreset struct {
	ID          string  `json:"id"`
	Name        string  `json:"name"`
	Provider    string  `json:"provider"`
	Voice       string  `json:"voice"`
	Instruction string  `json:"instruction"`
	Speed       float64 `json:"speed"`
	AutoLoad    bool    `json:"autoLoad"`
}
type SpeechMetadata struct {
	Text        string `json:"text,omitempty"`
	CommandID   string `json:"commandId,omitempty"`
	CommandCode string `json:"commandCode,omitempty"`
	Source      string `json:"source,omitempty"`
	Provider    string `json:"provider"`
	Voice       string `json:"voice"`
	PresetID    string `json:"presetId,omitempty"`
	PresetName  string `json:"presetName,omitempty"`
}

func (a *App) ttsPreset(w http.ResponseWriter, r *http.Request) {
	var q struct {
		Preset TTSPreset `json:"preset"`
		Remove bool      `json:"remove"`
	}
	if !decode(w, r, &q) {
		return
	}
	p := q.Preset
	p.Name = strings.TrimSpace(p.Name)
	p.Voice = strings.TrimSpace(p.Voice)
	p.Instruction = strings.TrimSpace(p.Instruction)
	e := a.store.update(func(st *State) error {
		index := -1
		for i, old := range st.TTSPresets {
			if old.ID == p.ID {
				index = i
				break
			}
		}
		if q.Remove {
			if index < 0 {
				return errors.New("instrução não encontrada")
			}
			if where := speechPresetReference(st, p.ID); where != "" {
				return errors.New("instrução em uso na " + where + "; altere a configuração primeiro")
			}
			st.TTSPresets = append(st.TTSPresets[:index], st.TTSPresets[index+1:]...)
			return nil
		}
		if p.Provider != "google" && p.Provider != "openai" && p.Provider != "elevenlabs" {
			return errors.New("selecione Google, OpenAI ou ElevenLabs para salvar a instrução")
		}
		if p.Name == "" || utf8.RuneCountInString(p.Name) > 80 || strings.ContainsFunc(p.Name, unicode.IsControl) {
			return errors.New("dê um nome à instrução, com até 80 caracteres")
		}
		if p.Voice == "" || len(p.Voice) > 256 || strings.ContainsFunc(p.Voice, unicode.IsControl) {
			return errors.New("selecione uma voz válida")
		}
		if (p.Provider == "google" && !voiceIdentifier.MatchString(p.Voice)) || (p.Provider == "openai" && !openAIVoiceAllowed(p.Voice)) || (p.Provider == "elevenlabs" && !voiceIdentifier.MatchString(p.Voice)) {
			return errors.New("voz incompatível com o serviço escolhido")
		}
		if p.Instruction == "" || utf8.RuneCountInString(p.Instruction) > 6000 {
			return errors.New("preencha a instrução com até 6.000 caracteres")
		}
		if !finite(p.Speed) || p.Speed < 0.5 || p.Speed > 2 {
			return errors.New("velocidade inválida")
		}
		if p.ID != "" && index < 0 {
			return errors.New("a instrução foi removida; crie uma nova")
		}
		for i, old := range st.TTSPresets {
			if i != index && old.Provider == p.Provider && old.Voice == p.Voice && strings.EqualFold(old.Name, p.Name) {
				return errors.New("já existe uma instrução com esse nome para esta voz")
			}
		}
		if p.AutoLoad {
			for i := range st.TTSPresets {
				old := &st.TTSPresets[i]
				if old.Provider == p.Provider && old.Voice == p.Voice {
					old.AutoLoad = false
				}
			}
		}
		if index >= 0 {
			st.TTSPresets[index] = p
		} else {
			if len(st.TTSPresets) >= 500 {
				return errors.New("limite de 500 instruções salvas")
			}
			p.ID = uid()
			st.TTSPresets = append(st.TTSPresets, p)
		}
		return nil
	})
	if e != nil {
		fail(w, e, 400)
		return
	}
	send(w, p)
}

func (s *Store) resolveSpeechPreset(q *SpeechRequest) error {
	if q.PresetID == "" {
		return nil
	}
	s.mu.Lock()
	defer s.mu.Unlock()
	for _, p := range s.state.TTSPresets {
		if p.ID != q.PresetID {
			continue
		}
		if (q.Provider != "" && q.Provider != p.Provider) || (q.Voice != "" && q.Voice != p.Voice) {
			return errors.New("a instrução salva pertence a outra voz ou serviço; selecione-a novamente")
		}
		q.Provider = p.Provider
		q.Voice = p.Voice
		q.presetName = p.Name
		if q.Instruction == "" {
			q.Instruction = p.Instruction
		}
		if q.Speed == 0 {
			q.Speed = p.Speed
		}
		return nil
	}
	return errors.New("a instrução salva foi removida; escolha outra ou crie uma nova")
}
func speechTitle(title, text string) string {
	title = strings.Join(strings.Fields(strings.Map(func(r rune) rune {
		if unicode.IsControl(r) {
			return ' '
		}
		return r
	}, title)), " ")
	if title != "" {
		return title
	}
	words := strings.Fields(strings.Map(func(r rune) rune {
		if unicode.IsControl(r) {
			return ' '
		}
		return r
	}, text))
	result := ""
	for _, word := range words {
		if utf8.RuneCountInString(result)+utf8.RuneCountInString(word)+1 > 90 {
			break
		}
		if result != "" {
			result += " "
		}
		result += word
	}
	if result == "" && len(words) > 0 {
		r := []rune(words[0])
		if len(r) > 90 {
			r = r[:90]
		}
		result = string(r)
	}
	result = strings.TrimRight(result, " .,:;!?–—-")
	if result == "" {
		result = "Locução TTS"
	}
	return result
}
func speechFileLabel(s string, limit int) string {
	var b strings.Builder
	sep := false
	for _, r := range s {
		if unicode.IsLetter(r) || unicode.IsNumber(r) {
			extra := utf8.RuneLen(r)
			if sep && b.Len() > 0 {
				extra++
			}
			if b.Len()+extra > limit {
				break
			}
			if sep && b.Len() > 0 {
				b.WriteByte('-')
			}
			b.WriteRune(r)
			sep = false
		} else {
			sep = true
		}
	}
	if b.Len() == 0 {
		return "audio"
	}
	return b.String()
}
func speechPath(dir string, q SpeechRequest, now time.Time) string {
	ext := ".wav"
	if q.Provider == "openai" || q.Provider == "elevenlabs" {
		ext = ".mp3"
	}
	return filepath.Join(dir, "media", fmt.Sprintf("TTS-%s-%s-%s-%s%s", speechFileLabel(q.Title, 80), speechFileLabel(q.Voice, 24), now.Format("20060102-150405"), uid()[:12], ext))
}
func (s *Store) saveSpeech(q SpeechRequest, path string) (Track, error) {
	t := trackFromPath(path, "voice")
	t.Title = q.Title
	t.Artist = "Voz sintética · " + q.Provider + " · " + q.Voice
	t.Speech = &SpeechMetadata{Text: q.Text, Provider: q.Provider, Voice: q.Voice, PresetID: q.PresetID, PresetName: q.presetName}
	e := s.update(func(st *State) error {
		for _, p := range st.TTSPresets {
			if p.ID == q.PresetID && t.Speech.PresetName == "" {
				t.Speech.PresetName = p.Name
				break
			}
		}
		st.Tracks = append(st.Tracks, t)
		return nil
	})
	if e == nil {
		s.mu.Lock()
		t, _ = s.trackLocked(t.ID)
		s.mu.Unlock()
	}
	return t, e
}
