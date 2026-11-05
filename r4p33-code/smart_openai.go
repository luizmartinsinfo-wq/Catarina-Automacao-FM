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

// Text generation runs through OpenAI Responses. Speech synthesis remains
// wholly separate and uses the saved voice preset (normally Google AI Studio).
const smartOpenAIModel = "gpt-5-mini"

var smartOpenAIResponsesEndpoint = "https://api.openai.com/v1/responses"

type openAITextResponse struct {
	Status string `json:"status"`
	Error  struct {
		Message string `json:"message"`
	} `json:"error"`
	OutputText string `json:"output_text"`
	Output     []struct {
		Type   string `json:"type"`
		Action struct {
			Sources []struct {
				URL string `json:"url"`
			} `json:"sources"`
		} `json:"action"`
		Content []struct {
			Type        string `json:"type"`
			Text        string `json:"text"`
			Annotations []struct {
				Type string `json:"type"`
				URL  string `json:"url"`
			} `json:"annotations"`
		} `json:"content"`
	} `json:"output"`
}

var smartSourceLink = regexp.MustCompile(`\[([^\]]+)\]\(https?://[^\s)]+\)`)
var smartBareURL = regexp.MustCompile(`https?://[^\s]+`)
var smartCitationToken = regexp.MustCompile(`cite[^]+`)

func spokenOpenAIText(value string) string {
	value = smartSourceLink.ReplaceAllString(value, "$1")
	value = smartBareURL.ReplaceAllString(value, "")
	value = smartCitationToken.ReplaceAllString(value, "")
	return cleanRadioText(value)
}

func usableSourceURL(value string) bool {
	parsed, err := url.Parse(value)
	return err == nil && (parsed.Scheme == "https" || parsed.Scheme == "http") && parsed.Hostname() != "" && parsed.User == nil
}

func parseOpenAIRadioResponse(resp openAITextResponse, searched bool) (string, string, error) {
	if resp.Status != "" && resp.Status != "completed" {
		return "", "", errors.New("o ChatGPT não concluiu a preparação do texto; tente novamente")
	}
	texts := make([]string, 0, 2)
	sources := make([]string, 0, 6)
	seen := map[string]bool{}
	addSource := func(value string) {
		if len(sources) >= 6 || !usableSourceURL(value) || seen[value] {
			return
		}
		seen[value] = true
		sources = append(sources, value)
	}
	usedSearch := false
	for _, item := range resp.Output {
		if item.Type == "web_search_call" {
			usedSearch = true
			for _, src := range item.Action.Sources {
				addSource(src.URL)
			}
		}
		if item.Type != "message" {
			continue
		}
		for _, part := range item.Content {
			if part.Type != "output_text" {
				continue
			}
			texts = append(texts, part.Text)
			for _, annotation := range part.Annotations {
				if annotation.Type == "url_citation" {
					addSource(annotation.URL)
				}
			}
		}
	}
	if len(texts) == 0 {
		texts = append(texts, resp.OutputText)
	}
	spoken := spokenOpenAIText(strings.Join(texts, " "))
	if spoken == "" {
		return "", "", errors.New("o ChatGPT retornou um roteiro vazio; nenhuma voz foi gerada")
	}
	if searched && (!usedSearch || len(sources) == 0) {
		return "", "", errors.New("a pesquisa do ChatGPT não trouxe fontes verificáveis; áudio não gerado")
	}
	return spoken, strings.Join(sources, " · "), nil
}

func (a *App) smartPrompt(ctx context.Context, prompt string, search bool) (string, string, error) {
	key, err := a.store.loadCredential("openai")
	if err != nil {
		return "", "", err
	}
	if key == "" {
		key = os.Getenv("OPENAI_API_KEY")
	}
	if key == "" {
		return "", "", errors.New("salve sua chave OpenAI em Locutor Inteligente; a chave do Google continua exclusiva da locução TTS")
	}
	input := map[string]any{
		"model":             smartOpenAIModel,
		"store":             false,
		"max_output_tokens": 1600,
		"instructions":      "Você redige apenas o texto final de uma locução de rádio brasileira, concisa (em geral até 100 palavras). Dados atuais devem ser fundamentados em fontes consultadas nesta execução ou em dados concretos já fornecidos. Não invente notícias, fontes, datas, números, trânsito, tragédias nem anos de lançamento. Se não houver informação suficiente para confirmar um fato atual, diga que não há dados confirmados, sem especular. Separe pesquisa do texto de locução: devolva APENAS as palavras a serem faladas, sem Markdown, URLs, notas editoriais ou referências entre parênteses. Preserve os números em algarismos.",
		"input":             prompt,
	}
	if search {
		input["tools"] = []any{map[string]any{"type": "web_search", "search_context_size": "medium"}}
		input["tool_choice"] = "required"
		input["include"] = []string{"web_search_call.action.sources"}
	}
	body, _ := json.Marshal(input)
	req, err := http.NewRequestWithContext(ctx, http.MethodPost, smartOpenAIResponsesEndpoint, bytes.NewReader(body))
	if err != nil {
		return "", "", err
	}
	req.Header.Set("Authorization", "Bearer "+key)
	req.Header.Set("Content-Type", "application/json")
	resp, err := (&http.Client{Timeout: 90 * time.Second}).Do(req)
	if err != nil {
		return "", "", errors.New("não foi possível pesquisar ou redigir com o ChatGPT; confira a conexão e tente novamente")
	}
	defer resp.Body.Close()
	if resp.StatusCode != http.StatusOK {
		switch resp.StatusCode {
		case http.StatusUnauthorized:
			return "", "", errors.New("a chave OpenAI não foi aceita; confira a chave salva em Locutor Inteligente")
		case http.StatusTooManyRequests:
			return "", "", errors.New("limite/cota de uso da API OpenAI atingido; consulte sua conta")
		default:
			return "", "", fmt.Errorf("ChatGPT não preparou o texto (HTTP %d); verifique sua conta OpenAI e o modelo", resp.StatusCode)
		}
	}
	var parsed openAITextResponse
	if json.NewDecoder(io.LimitReader(resp.Body, 2<<20)).Decode(&parsed) != nil {
		return "", "", errors.New("a API OpenAI devolveu uma resposta ilegível")
	}
	return parseOpenAIRadioResponse(parsed, search)
}
