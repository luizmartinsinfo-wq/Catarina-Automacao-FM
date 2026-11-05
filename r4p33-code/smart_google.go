package main

import (
	"bytes"
	"context"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net/http"
	"os"
	"strings"
	"time"
)

// Only the text-generation endpoint. The independently saved TTS preset still
// determines the voice, model, interpretation and sound output.
var smartGoogleTextEndpoint = "https://generativelanguage.googleapis.com/v1beta/models/gemini-3.5-flash-lite:generateContent"

func (a *App) smartGooglePrompt(ctx context.Context, prompt string, search bool) (string, string, error) {
	key, err := a.store.loadCredential("google")
	if err != nil {
		return "", "", err
	}
	if key == "" {
		key = os.Getenv("GEMINI_API_KEY")
	}
	if key == "" {
		key = os.Getenv("GOOGLE_API_KEY")
	}
	if key == "" {
		return "", "", errors.New("salve sua chave Google AI Studio em Locutores TTS para gerar texto com Google")
	}
	requestBody := map[string]any{
		"systemInstruction": map[string]any{"parts": []any{map[string]string{"text": "Crie somente o texto final de locução de rádio em português brasileiro, natural, objetivo (em geral até 100 palavras). Não invente notícias, datas, números, fontes ou fatos atuais. Se faltar confirmação, não especule. Sem títulos, Markdown, endereços web ou referências no texto falado. Preserve os números em algarismos."}}},
		"contents":          []any{map[string]any{"role": "user", "parts": []any{map[string]string{"text": prompt}}}},
		"generationConfig":  map[string]any{"temperature": 0.6, "maxOutputTokens": 1100},
	}
	if search {
		requestBody["tools"] = []any{map[string]any{"google_search": map[string]any{}}}
	}
	body, _ := json.Marshal(requestBody)
	req, err := http.NewRequestWithContext(ctx, http.MethodPost, smartGoogleTextEndpoint, bytes.NewReader(body))
	if err != nil {
		return "", "", err
	}
	req.Header.Set("x-goog-api-key", key)
	req.Header.Set("Content-Type", "application/json")
	resp, err := (&http.Client{Timeout: 90 * time.Second}).Do(req)
	if err != nil {
		return "", "", errors.New("não foi possível consultar o Google Gemini para gerar o texto; confira a conexão")
	}
	defer resp.Body.Close()
	if resp.StatusCode != http.StatusOK {
		return "", "", fmt.Errorf("Google Gemini não gerou o texto (HTTP %d); confira chave, modelo e cota", resp.StatusCode)
	}
	var parsed struct {
		Candidates []struct {
			Content struct {
				Parts []struct {
					Text string `json:"text"`
				} `json:"parts"`
			} `json:"content"`
			GroundingMetadata struct {
				GroundingChunks []struct {
					Web struct {
						URI string `json:"uri"`
					} `json:"web"`
				} `json:"groundingChunks"`
			} `json:"groundingMetadata"`
		} `json:"candidates"`
	}
	if json.NewDecoder(io.LimitReader(resp.Body, 2<<20)).Decode(&parsed) != nil || len(parsed.Candidates) == 0 {
		return "", "", errors.New("Google Gemini retornou resposta ilegível")
	}
	parts := []string{}
	for _, part := range parsed.Candidates[0].Content.Parts {
		parts = append(parts, part.Text)
	}
	spoken := spokenOpenAIText(strings.Join(parts, " "))
	if spoken == "" {
		return "", "", errors.New("Google Gemini retornou roteiro vazio")
	}
	sources := []string{}
	seen := map[string]bool{}
	if search {
		for _, chunk := range parsed.Candidates[0].GroundingMetadata.GroundingChunks {
			uri := chunk.Web.URI
			if usableSourceURL(uri) && !seen[uri] {
				seen[uri] = true
				sources = append(sources, uri)
			}
			if len(sources) >= 6 {
				break
			}
		}
		if len(sources) == 0 {
			return "", "", errors.New("a pesquisa Google não retornou fontes verificáveis; áudio não gerado")
		}
	}
	return spoken, strings.Join(sources, " · "), nil
}
