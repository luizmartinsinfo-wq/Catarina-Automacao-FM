package main

import "errors"

type AudioEdit struct {
	Gain              float64  `json:"gain"`
	In                float64  `json:"in"`
	Out               float64  `json:"out"`
	Segue             float64  `json:"segue,omitempty"`
	TransitionSeconds *float64 `json:"transitionSeconds,omitempty"`
	FadeIn            *float64 `json:"fadeIn,omitempty"`
	FadeOut           *float64 `json:"fadeOut,omitempty"`
}

type AudioChorus struct {
	Start  float64 `json:"start"`
	Length float64 `json:"length"`
}

func validateAudioChorus(chorus *AudioChorus, duration float64) error {
	if chorus == nil {
		return nil
	}
	if !finite(chorus.Start) || !finite(chorus.Length) || chorus.Start < 0 || chorus.Length < 3 || chorus.Length > 90 || (duration > 0 && chorus.Start+chorus.Length > duration+.001) {
		return errors.New("refrão inválido: marque um trecho de 3 a 90 segundos dentro do áudio")
	}
	return nil
}

func validateAudioEdit(edit *AudioEdit, duration float64) error {
	if edit == nil {
		return nil
	}
	if !finite(edit.Gain) || !finite(edit.In) || !finite(edit.Out) || !finite(edit.Segue) || edit.Gain < 0 || edit.Gain > 2 || edit.In < 0 || edit.Out < 0 || edit.Segue < 0 || edit.In > 7*86400 || edit.Out > 7*86400 || edit.Segue > 7*86400 {
		return errors.New("edição inválida: volume de 0 a 200% e marcações não negativas")
	}
	if edit.Out > 0 && edit.Out-edit.In < 0.05-1e-6 {
		return errors.New("o fim deve estar depois do início, com pelo menos 0,05 segundo de áudio")
	}
	if duration > 0 && (edit.In >= duration || edit.Out > duration+0.001 || (edit.Out == 0 && duration-edit.In < 0.05-1e-6)) {
		return errors.New("as marcações precisam estar dentro da duração original do áudio")
	}
	if edit.Segue > 0 && (edit.Segue <= edit.In || (edit.Out > 0 && edit.Segue >= edit.Out) || (duration > 0 && edit.Segue >= duration)) {
		return errors.New("a transição deve ficar depois do início e antes do fim do áudio")
	}
	for _, sec := range []*float64{edit.FadeIn, edit.FadeOut} {
		if sec != nil && (!finite(*sec) || *sec < 0 || *sec > 20) {
			return errors.New("fade individual deve ficar entre 0 e 20 segundos")
		}
	}
	if edit.TransitionSeconds != nil && (!finite(*edit.TransitionSeconds) || *edit.TransitionSeconds < 0 || *edit.TransitionSeconds > 15) {
		return errors.New("transição individual deve ficar entre 0 e 15 segundos")
	}
	return nil
}
func effectiveDuration(t Track) float64 {
	if t.Edit == nil {
		return t.Duration
	}
	end := t.Edit.Out
	if end == 0 || (t.Duration > 0 && end > t.Duration) {
		end = t.Duration
	}
	if end <= t.Edit.In {
		return 0
	}
	return end - t.Edit.In
}
