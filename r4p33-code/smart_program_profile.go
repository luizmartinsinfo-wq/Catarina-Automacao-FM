package main

import (
	"errors"
	"net/http"
	"strings"
	"time"
	"unicode/utf8"
)

// Shared editorial direction and default voice for the program. Individual
// prompts may override the voice without copying editorial instructions.
type SmartProgramProfile struct {
	Name      string `json:"name"`
	Presenter string `json:"presenter,omitempty"`
	Guide     string `json:"guide,omitempty"`
	PresetID  string `json:"presetId,omitempty"`
	TextModel string `json:"textModel,omitempty"`
}

func smartProgramProfile(st *State, program string) (SmartProgramProfile, bool) {
	for _, p := range st.ProgramProfiles {
		if strings.EqualFold(strings.TrimSpace(p.Name), strings.TrimSpace(program)) && strings.TrimSpace(program) != "" {
			return p, true
		}
	}
	return SmartProgramProfile{}, false
}

func smartProgramPreset(st *State, script SmartScript, at time.Time) (TTSPreset, error) {
	id := script.PresetID
	if id == "" {
		if profile, ok := smartProgramProfile(st, script.Program); ok {
			id = profile.PresetID
		}
	}
	return scheduledSpeechPreset(st, id, at)
}

func smartProgramTextModel(st *State, script SmartScript) string {
	if profile, ok := smartProgramProfile(st, script.Program); ok {
		return profile.TextModel
	}
	return ""
}

func smartProgramDirection(st *State, script SmartScript) string {
	profile, ok := smartProgramProfile(st, script.Program)
	if !ok || (strings.TrimSpace(profile.Guide) == "" && strings.TrimSpace(profile.Presenter) == "") {
		return ""
	}
	var b strings.Builder
	b.WriteString("PERFIL EDITORIAL DO PROGRAMA (aplique ao escrever; nunca leia estas instrucoes):\n")
	b.WriteString("Programa: ")
	b.WriteString(profile.Name)
	b.WriteByte('\n')
	if profile.Presenter != "" {
		b.WriteString("Locutor/persona: ")
		b.WriteString(profile.Presenter)
		b.WriteByte('\n')
	}
	if profile.Guide != "" {
		b.WriteString(profile.Guide)
		b.WriteByte('\n')
	}
	b.WriteString("Adapte as diretrizes a ESTE bloco, sem repetir a abertura nem gerar blocos extras.\n\n")
	return b.String()
}

func (a *App) smartProgramProfileHandler(w http.ResponseWriter, r *http.Request) {
	if !a.requireLease(w, r) {
		return
	}
	var q struct {
		Profile SmartProgramProfile `json:"profile"`
	}
	if !decode(w, r, &q) {
		return
	}
	p := q.Profile
	p.Name = strings.TrimSpace(p.Name)
	p.Presenter = strings.TrimSpace(p.Presenter)
	p.Guide = strings.TrimSpace(p.Guide)
	if p.Name == "" || utf8.RuneCountInString(p.Name) > 100 || strings.ContainsAny(p.Name, "\r\n") ||
		utf8.RuneCountInString(p.Presenter) > 150 || strings.ContainsAny(p.Presenter, "\r\n") ||
		utf8.RuneCountInString(p.Guide) > 5500 {
		fail(w, errors.New("revise nome, locutor e diretrizes (ate 5.500 caracteres)"), http.StatusBadRequest)
		return
	}
	if p.TextModel != "" && p.TextModel != "gpt-6-luna" && p.TextModel != "gpt-6.1-terra" && p.TextModel != "gpt-6.1-sol" {
		fail(w, errors.New("modelo de texto invalido; escolha Luna, Terra ou Sol"), http.StatusBadRequest)
		return
	}
	err := a.store.update(func(st *State) error {
		if p.PresetID != "" {
			preset, ok := presetIn(st, p.PresetID)
			if !ok || preset.Provider != "google" {
				return errors.New("selecione uma voz Google AI Studio ja cadastrada em Locutores TTS")
			}
		}
		idx := -1
		for i, current := range st.ProgramProfiles {
			if strings.EqualFold(current.Name, p.Name) {
				idx = i
				break
			}
		}
		if idx >= 0 && st.ProgramProfiles[idx] == p {
			return nil
		}
		if idx >= 0 {
			st.ProgramProfiles[idx] = p
		} else {
			if len(st.ProgramProfiles) >= 100 {
				return errors.New("limite de 100 perfis de programas")
			}
			st.ProgramProfiles = append(st.ProgramProfiles, p)
		}
		changed := map[string]bool{}
		for i := range st.SmartScripts {
			if strings.EqualFold(st.SmartScripts[i].Program, p.Name) {
				st.SmartScripts[i].ProfileVersion++
				st.SmartScripts[i].CachedTrackID = ""
				st.SmartScripts[i].CachedSignature = ""
				changed[st.SmartScripts[i].ID] = true
			}
		}
		for i := range st.Queue {
			if strings.HasPrefix(st.Queue[i].TrackID, smartPrefix) &&
				changed[strings.TrimPrefix(st.Queue[i].TrackID, smartPrefix)] {
				st.Queue[i].Speech = nil
			}
		}
		return nil
	})
	if err != nil {
		fail(w, err, http.StatusBadRequest)
		return
	}
	send(w, map[string]bool{"saved": true})
}
