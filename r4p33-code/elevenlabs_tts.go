package main

import (
	"bytes"
	"context"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net/http"
	"net/url"
	"os"
	"regexp"
	"strings"
	"time"
)

var elevenVoiceID = regexp.MustCompile(`^[A-Za-z0-9_-]{10,128}$`)

type elevenVoice struct {
	ID       string `json:"voice_id"`
	Name     string `json:"name"`
	Category string `json:"category"`
}

// elevenLabsSpeech synthesizes through ElevenLabs without exposing its API key
// to the browser. Preset instructions are never added to the words spoken.
func elevenLabsSpeech(ctx context.Context, q SpeechRequest, path, baseURL string, client *http.Client) error {
	if len(q.Key) < 15 || strings.ContainsAny(q.Key, "\r\n") {
		return errors.New("salve sua chave ElevenLabs em Ajustes de TTS")
	}
	if !elevenVoiceID.MatchString(q.Voice) {
		return errors.New("selecione uma voz ElevenLabs válida")
	}
	if strings.TrimSpace(q.Text) == "" || len(q.Text) > 25000 {
		return errors.New("texto ElevenLabs vazio ou muito longo")
	}
	speed := q.Speed
	if speed < 0.7 { speed = 0.7 }
	if speed > 1.2 { speed = 1.2 }
	body, _ := json.Marshal(map[string]any{
		"text": q.Text,
		"model_id": "eleven_multilingual_v2",
		"voice_settings": map[string]any{"stability": 0.5, "similarity_boost": 0.75, "speed": speed},
	})
	endpoint := strings.TrimRight(baseURL, "/") + "/v1/text-to-speech/" + url.PathEscape(q.Voice) + "?output_format=mp3_44100_128"
	req, err := http.NewRequestWithContext(ctx, http.MethodPost, endpoint, bytes.NewReader(body))
	if err != nil { return err }
	req.Header.Set("xi-api-key", q.Key)
	req.Header.Set("Content-Type", "application/json")
	resp, err := client.Do(req)
	if err != nil { return errors.New("não foi possível acessar o ElevenLabs; confira a internet") }
	defer resp.Body.Close()
	if resp.StatusCode < 200 || resp.StatusCode >= 300 {
		return fmt.Errorf("ElevenLabs respondeu HTTP %d; confira a chave, créditos, voz e permissões", resp.StatusCode)
	}
	audio, err := io.ReadAll(io.LimitReader(resp.Body, (25<<20)+1))
	if err != nil || len(audio) == 0 || len(audio) > 25<<20 {
		return errors.New("o ElevenLabs retornou um áudio vazio ou incompleto")
	}
	if len(audio) < 3 || !(string(audio[:3]) == "ID3" || (audio[0] == 0xff && audio[1]&0xe0 == 0xe0)) {
		return errors.New("o ElevenLabs não retornou áudio MP3 válido")
	}
	return os.WriteFile(path, audio, 0600)
}

func (a *App) elevenLabsVoices(w http.ResponseWriter, r *http.Request) {
	key, err := a.store.loadCredential("elevenlabs")
	if err != nil || key == "" {
		fail(w, errors.New("salve sua chave ElevenLabs para listar as vozes"), 400)
		return
	}
	ctx, cancel := context.WithTimeout(r.Context(), 20*time.Second)
	defer cancel()
	client := &http.Client{Timeout: 15 * time.Second}
	all := make([]elevenVoice, 0, 100)
	token := ""
	for page := 0; page < 10; page++ {
		query := url.Values{"page_size": {"100"}}
		if token != "" { query.Set("next_page_token", token) }
		req, err := http.NewRequestWithContext(ctx, http.MethodGet, "https://api.elevenlabs.io/v2/voices?"+query.Encode(), nil)
		if err != nil { fail(w, err, 400); return }
		req.Header.Set("xi-api-key", key)
		resp, err := client.Do(req)
		if err != nil { fail(w, errors.New("falha ao carregar vozes do ElevenLabs"), 502); return }
		if resp.StatusCode < 200 || resp.StatusCode >= 300 {
			resp.Body.Close()
			fail(w, fmt.Errorf("ElevenLabs respondeu HTTP %d ao listar vozes", resp.StatusCode), 502)
			return
		}
		var data struct {
			Voices []elevenVoice `json:"voices"`
			HasMore bool `json:"has_more"`
			NextPageToken string `json:"next_page_token"`
		}
		err = json.NewDecoder(io.LimitReader(resp.Body, 3<<20)).Decode(&data)
		resp.Body.Close()
		if err != nil { fail(w, errors.New("resposta de vozes ElevenLabs inválida"), 502); return }
		for _, voice := range data.Voices {
			if elevenVoiceID.MatchString(voice.ID) { all = append(all, voice) }
		}
		if !data.HasMore || data.NextPageToken == "" { break }
		token = data.NextPageToken
	}
	send(w, map[string]any{"voices": all})
}
