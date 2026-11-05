package main

import (
	"bytes"
	"context"
	"encoding/base64"
	"encoding/binary"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net/http"
	"os"
	"regexp"
	"strings"
)

const googleTTSModel = "gemini-3.8-flash-tts"

var voiceIdentifier = regexp.MustCompile(`^[A-Za-z][A-Za-z0-9_-]{0,255}$`)

func googleSpeech(ctx context.Context, q SpeechRequest, path, endpoint string, client *http.Client) error {
	if len(q.Key) < 15 || strings.ContainsAny(q.Key, "\r\n") {
		return errors.New("informe a chave Gemini API do Google AI Studio")
	}
	if !voiceIdentifier.MatchString(q.Voice) {
		return errors.New("selecione uma voz Google ou informe seu ID de voz")
	}
	if len(q.Scene) > 3000 || len(q.Context) > 3000 {
		return errors.New("SCENE e SAMPLE CONTEXT devem ter até 3.000 caracteres cada")
	}
	directions := []string{"Fale em português brasileiro. Leia somente a transcrição fornecida, preservando os números e o conteúdo."}
	if q.Instruction != "" {
		directions = append(directions, q.Instruction)
	} else {
		if q.Scene != "" {
			directions = append(directions, "Cena: "+q.Scene)
		}
		if q.Context != "" {
			directions = append(directions, "Contexto de atuação: "+q.Context)
		}
		if q.Style != "" {
			directions = append(directions, q.Style)
		}
	}
	if q.Speed < 1 {
		directions = append(directions, "Ritmo mais lento, sem alterar o texto.")
	} else if q.Speed > 1 {
		directions = append(directions, "Ritmo mais rápido, com boa dicção, sem alterar o texto.")
	}
	payload := map[string]any{"model": googleTTSModel, "input": []any{map[string]any{"type": "user_input", "content": []any{map[string]any{"type": "text", "text": q.Text, "annotations": []any{map[string]string{"type": "speech_metadata", "style": strings.Join(directions, "\n")}}}}}}, "response_format": map[string]string{"type": "audio", "mime_type": "audio/wav"}, "generation_config": map[string]any{"speech_config": []any{map[string]string{"voice": q.Voice}}}}
	b, _ := json.Marshal(payload)
	req, e := http.NewRequestWithContext(ctx, http.MethodPost, endpoint, bytes.NewReader(b))
	if e != nil {
		return e
	}
	req.Header.Set("x-goog-api-key", q.Key)
	req.Header.Set("Content-Type", "application/json")
	resp, e := client.Do(req)
	if e != nil {
		return errors.New("não foi possível acessar o TTS Google; confira a internet")
	}
	defer resp.Body.Close()
	if resp.StatusCode < 200 || resp.StatusCode > 299 {
		return fmt.Errorf("Google TTS respondeu HTTP %d para %s. Confira chave, acesso ao modelo e limites da conta; nenhum outro modelo foi usado", resp.StatusCode, googleTTSModel)
	}
	data, e := io.ReadAll(io.LimitReader(resp.Body, (36<<20)+1))
	if e != nil || len(data) > 36<<20 {
		return errors.New("resposta Google incompleta ou maior que o limite")
	}
	var result struct {
		Steps []struct {
			Type    string `json:"type"`
			Content []struct {
				Type     string `json:"type"`
				Data     string `json:"data"`
				MimeType string `json:"mime_type"`
			} `json:"content"`
		} `json:"steps"`
	}
	if json.Unmarshal(data, &result) != nil {
		return errors.New("resposta Google TTS inválida")
	}
	encoded := ""
	for _, s := range result.Steps {
		if s.Type != "model_output" {
			continue
		}
		for _, c := range s.Content {
			if c.Type == "audio" {
				encoded = c.Data
			}
		}
	}
	audio, e := base64.StdEncoding.DecodeString(encoded)
	if e != nil || len(audio) < 44 || len(audio) > 25<<20 || string(audio[:4]) != "RIFF" || string(audio[8:12]) != "WAVE" || int64(binary.LittleEndian.Uint32(audio[4:8]))+8 > int64(len(audio)) {
		return errors.New("Google não retornou um WAV íntegro; nenhum áudio foi cadastrado")
	}
	return os.WriteFile(path, audio, 0600)
}
