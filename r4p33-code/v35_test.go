package main

import (
	"context"
	"encoding/json"
	"net/http"
	"net/http/httptest"
	"strings"
	"testing"
)

func TestV35ChatGPTSearchWritesTextWhileGoogleKeyStaysForVoice(t *testing.T) {
	a, _ := testApp(t)
	if e := a.store.saveCredential("openai", "sk-openai-text-for-testing-123", false); e != nil {
		t.Fatal(e)
	}
	if e := a.store.saveCredential("google", "AIza-Google-voice-for-testing-456", false); e != nil {
		t.Fatal(e)
	}
	server := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		if r.URL.Path != "/v1/responses" || r.Header.Get("Authorization") != "Bearer sk-openai-text-for-testing-123" {
			t.Errorf("wrong endpoint or API key: %s", r.URL.Path)
		}
		var payload struct {
			Model string `json:"model"`
			Store bool   `json:"store"`
			Tools []struct {
				Type string `json:"type"`
			} `json:"tools"`
			ToolChoice string `json:"tool_choice"`
		}
		if e := json.NewDecoder(r.Body).Decode(&payload); e != nil {
			t.Error(e)
		}
		if payload.Model != smartOpenAIModel || payload.Store || len(payload.Tools) != 1 || payload.Tools[0].Type != "web_search" || payload.ToolChoice != "required" {
			t.Errorf("web search was not requested: %+v", payload)
		}
		w.Header().Set("Content-Type", "application/json")
		_, _ = w.Write([]byte(`{"status":"completed","output":[{"type":"web_search_call","action":{"sources":[{"url":"https://example.com/noticia"}]}},{"type":"message","content":[{"type":"output_text","text":"Notícia confirmada em 26 de outubro. [Fonte](https://example.com/noticia)","annotations":[{"type":"url_citation","url":"https://example.com/noticia"}]}]}]}`))
	}))
	defer server.Close()
	oldEndpoint := smartOpenAIResponsesEndpoint
	smartOpenAIResponsesEndpoint = server.URL + "/v1/responses"
	defer func() { smartOpenAIResponsesEndpoint = oldEndpoint }()

	spoken, sources, err := a.smartPrompt(context.Background(), "Busque a notícia confirmada e prepare uma locução.", true)
	if err != nil {
		t.Fatal(err)
	}
	if strings.Contains(spoken, "https://") || strings.Contains(spoken, "[Fonte]") || !strings.Contains(spoken, "Notícia confirmada") || sources != "https://example.com/noticia" {
		t.Fatalf("wrong spoken text or source: %q / %q", spoken, sources)
	}
	if key, err := a.store.loadCredential("google"); err != nil || key != "AIza-Google-voice-for-testing-456" {
		t.Fatal("changing text provider modified the Google TTS credential")
	}
}

func TestV35SearchNeverSendsUnsourcedCurrentNewsToTTS(t *testing.T) {
	a, _ := testApp(t)
	if e := a.store.saveCredential("openai", "sk-openai-text-for-testing-123", false); e != nil {
		t.Fatal(e)
	}
	server := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		w.Header().Set("Content-Type", "application/json")
		_, _ = w.Write([]byte(`{"status":"completed","output":[{"type":"message","content":[{"type":"output_text","text":"Uma notícia sem fontes."}]}]}`))
	}))
	defer server.Close()
	oldEndpoint := smartOpenAIResponsesEndpoint
	smartOpenAIResponsesEndpoint = server.URL
	defer func() { smartOpenAIResponsesEndpoint = oldEndpoint }()
	if spoken, _, err := a.smartPrompt(context.Background(), "Notícias atuais", true); err == nil || spoken != "" {
		t.Fatalf("unsourced news reached TTS: %q / %v", spoken, err)
	}
}

func TestV35PlainChatGPTPromptDoesNotCallWebSearch(t *testing.T) {
	a, _ := testApp(t)
	if e := a.store.saveCredential("openai", "sk-openai-text-for-testing-123", false); e != nil {
		t.Fatal(e)
	}
	server := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		var payload map[string]json.RawMessage
		_ = json.NewDecoder(r.Body).Decode(&payload)
		if _, hasWeb := payload["tools"]; hasWeb {
			t.Error("web search ran although not enabled")
		}
		w.Header().Set("Content-Type", "application/json")
		_, _ = w.Write([]byte(`{"status":"completed","output":[{"type":"message","content":[{"type":"output_text","text":"Bom dia na Catarina FM, 87,9!"}]}]}`))
	}))
	defer server.Close()
	oldEndpoint := smartOpenAIResponsesEndpoint
	smartOpenAIResponsesEndpoint = server.URL
	defer func() { smartOpenAIResponsesEndpoint = oldEndpoint }()
	spoken, sources, err := a.smartPrompt(context.Background(), "Saudação atemporal", false)
	if err != nil || sources != "" || !strings.Contains(spoken, "Catarina FM") {
		t.Fatalf("plain text failed: %q %q %v", spoken, sources, err)
	}
}

func TestV35ChatGPTRequiresItsOwnCredential(t *testing.T) {
	a, _ := testApp(t)
	t.Setenv("OPENAI_API_KEY", "")
	if e := a.store.saveCredential("google", "AIza-Google-only-for-test-123", false); e != nil {
		t.Fatal(e)
	}
	if _, _, err := a.smartPrompt(context.Background(), "Gere uma notícia", true); err == nil || !strings.Contains(err.Error(), "OpenAI") {
		t.Fatalf("the Google voice key must not authorize ChatGPT text generation: %v", err)
	}
}
