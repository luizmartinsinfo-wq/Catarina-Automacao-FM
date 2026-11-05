package main

import (
	"context"
	"crypto/sha256"
	"encoding/hex"
	"errors"
	"fmt"
	"net/http"
	"os"
	"path/filepath"
	"time"
)

func clockPhrase(t time.Time) string {
	h, m := t.Hour(), t.Minute()
	start := fmt.Sprintf("Agora são %d horas", h)
	if h == 1 {
		start = "Agora é 1 hora"
	}
	if h == 0 {
		start = "Agora é meia-noite"
	}
	if h == 12 {
		start = "Agora é meio-dia"
	}
	if m == 0 {
		return start + " em ponto."
	}
	unit := "minutos"
	if m == 1 {
		unit = "minuto"
	}
	return fmt.Sprintf("%s e %d %s.", start, m, unit)
}
func prepareClockWAV(ctx context.Context, dir, voice string, now func() time.Time, speak func(context.Context, SpeechRequest, string) error) ([]byte, time.Time, error) {
	cache := filepath.Join(dir, "hc-cache")
	if e := os.MkdirAll(cache, 0700); e != nil {
		return nil, time.Time{}, e
	}
	for attempt := 0; attempt < 2; attempt++ {
		t := now()
		sum := sha256.Sum256([]byte("hc-v1/" + voice + "/" + t.Format("15:04")))
		path := filepath.Join(cache, hex.EncodeToString(sum[:12])+".wav")
		audio, e := os.ReadFile(path)
		if errors.Is(e, os.ErrNotExist) {
			tmp, e := os.CreateTemp(cache, "hc-*.wav")
			if e != nil {
				return nil, t, e
			}
			name := tmp.Name()
			tmp.Close()
			e = speak(ctx, SpeechRequest{Provider: "windows", Voice: voice, Text: clockPhrase(t), Speed: 1}, name)
			if e != nil {
				os.Remove(name)
				return nil, t, e
			}
			audio, e = os.ReadFile(name)
			if e == nil {
				e = os.Rename(name, path)
			}
			os.Remove(name)
			if e != nil {
				return nil, t, e
			}
		} else if e != nil {
			return nil, t, e
		}
		if len(audio) < 44 || string(audio[:4]) != "RIFF" || string(audio[8:12]) != "WAVE" {
			return nil, t, errors.New("a hora certa não retornou um WAV válido")
		}
		if t.Unix()/60 == now().Unix()/60 {
			return audio, t, nil
		}
	}
	return nil, time.Time{}, errors.New("o minuto mudou durante a geração da hora certa; tente novamente")
}
func (a *App) prepareClock(w http.ResponseWriter, r *http.Request) {
	if !a.requireLease(w, r) {
		return
	}
	ctx, cancel := context.WithTimeout(r.Context(), 125*time.Second)
	defer cancel()
	result, e := a.clockMedia(ctx, time.Now)
	if e != nil {
		fail(w, fmt.Errorf("hora certa: %w", e), 400)
		return
	}
	send(w, result)
}
