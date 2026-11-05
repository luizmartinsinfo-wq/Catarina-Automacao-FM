package main

import (
	"context"
	"errors"
	"fmt"
	"net"
	"net/http"
	"os"
	"strings"
	"testing"
	"time"
)

// An opt-in test executable, never part of Catarina-Automacao.exe. Exercises
// production handlers and the real mixer without credentials or paid TTS calls.
func TestSpeechUIHarness(t *testing.T) {
	dir := os.Getenv("CATARINA_UI_TEST_PROFILE")
	if dir == "" {
		t.Skip("UI harness is opt-in")
	}
	s, e := openStore(dir)
	if e != nil {
		t.Fatal(e)
	}
	a := &App{store: s, host: "127.0.0.1:18794", token: uid() + uid(), shutdown: make(chan struct{}, 1)}
	a.synthesize = func(ctx context.Context, q SpeechRequest, path string) error {
		if strings.Contains(q.Text, "SIMULAR_FALHA") {
			return errors.New("Google TTS indisponível (simulação de teste)")
		}
		if strings.Contains(q.Text, "GERACAO_LENTA") {
			select {
			case <-time.After(800 * time.Millisecond):
			case <-ctx.Done():
				return ctx.Err()
			}
		}
		return writeTone(path, 1.8, 440)
	}
	a.weather.client = &http.Client{Transport: weatherTransport(func(r *http.Request) (*http.Response, error) {
		return weatherResponse(200, weatherFixture(time.Now())), nil
	})}
	a.speech.newsClient = &http.Client{Transport: weatherTransport(func(r *http.Request) (*http.Response, error) {
		return weatherResponse(200, fmt.Sprintf(`<rss><channel><item><title>Boletim comunitário da Catarina</title><link>https://example.com/noticia</link><pubDate>%s</pubDate></item></channel></rss>`, time.Now().Add(-time.Minute).Format(time.RFC1123Z))), nil
	})}
	l, e := net.Listen("tcp4", a.host)
	if e != nil {
		t.Fatal(e)
	}
	server := &http.Server{Handler: a.handler(), ReadHeaderTimeout: 5 * time.Second}
	defer server.Close()
	go server.Serve(l)
	fmt.Printf("http://%s/?token=%s\n", a.host, a.token)
	<-a.shutdown
	time.Sleep(250 * time.Millisecond) // Same graceful response window as the production server.
}
