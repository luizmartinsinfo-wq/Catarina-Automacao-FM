package main

import "errors"

type AudioStamp struct {
	TrackID string  `json:"trackId"`
	At      float64 `json:"at"`
	Gain    float64 `json:"gain"`
	Duck    float64 `json:"duck"`
}

// No automatic overlay is enabled unless the presenter explicitly chooses it.
type StampAutomation struct {
	Mode    string  `json:"mode"` // off, fixed, random, artist
	TrackID string  `json:"trackId"`
	At      float64 `json:"at"`
	Gain    float64 `json:"gain"`
	Duck    float64 `json:"duck"`
}

func validateAudioStamp(st *State, t Track, checkDuration bool) error {
	s := t.Stamp
	if s == nil {
		return nil
	}
	if s.TrackID == "" || s.TrackID == t.ID || !finite(s.At) || !finite(s.Gain) || !finite(s.Duck) || s.At < 0 || s.At > 7*86400 || s.Gain < 0 || s.Gain > 2 || s.Duck < 0 || s.Duck > 1 {
		return errors.New("carimbo inválido: escolha a vinheta, ponto não negativo, volume de 0 a 200% e volume do áudio de 0 a 100%")
	}
	found := false
	for _, source := range st.Tracks {
		if source.ID == s.TrackID && source.Kind == "jingle" {
			found = true
			break
		}
	}
	if !found {
		return errors.New("a vinheta escolhida como carimbo não está disponível")
	}
	if checkDuration && effectiveDuration(t) > 0 && s.At >= effectiveDuration(t) {
		return errors.New("o ponto do carimbo precisa ficar dentro do trecho de reprodução")
	}
	return nil
}

func stampReference(st *State, id string) bool {
	for _, t := range st.Tracks {
		if t.Stamp != nil && t.Stamp.TrackID == id {
			return true
		}
	}
	return false
}
