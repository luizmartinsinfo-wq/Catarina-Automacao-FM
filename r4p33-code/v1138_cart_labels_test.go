package main

import (
	"reflect"
	"strings"
	"testing"
)

func TestV1138CartCustomNamesPersistIndependentlyOfAudioTitles(t *testing.T) {
	a, tracks := testApp(t)
	for _, body := range []map[string]any{
		{"index": 0, "trackId": tracks[0].ID, "label": "Abertura Catarina"},
		{"index": 1, "trackId": tracks[0].ID, "label": "Vinheta do jornal"},
		{"index": 0, "trackId": tracks[1].ID},
	} {
		if response := request(t, a, "POST", "/api/carts", body, "", "", true); response.Code != 200 {
			t.Fatalf("falha ao salvar nome de botao: %s", response.Body.String())
		}
	}
	again, err := openStore(a.store.dir)
	if err != nil {
		t.Fatal(err)
	}
	if again.state.CartOptions[0].Label != "Abertura Catarina" || again.state.CartOptions[1].Label != "Vinheta do jornal" {
		t.Fatalf("nomes por botao nao foram preservados: %+v", again.state.CartOptions[:2])
	}
	if again.state.Carts[0] != tracks[1].ID || again.state.Carts[1] != tracks[0].ID {
		t.Fatal("personalizacao do botao nao deve alterar a referencia ao arquivo")
	}
	if response := request(t, a, "POST", "/api/carts", map[string]any{"index": 0, "label": ""}, "", "", true); response.Code != 200 || a.store.state.CartOptions[0].Label != "" {
		t.Fatal("limpar nome personalizado deve restaurar o titulo automatico do arquivo")
	}
}

func TestV1138CartCustomNamesRejectUnsafeValues(t *testing.T) {
	a, _ := testApp(t)
	before := append([]CartOption(nil), a.store.state.CartOptions...)
	for _, label := range []string{"Linha 1\nLinha 2", "Titulo\toculto", strings.Repeat("Á", 49)} {
		response := request(t, a, "POST", "/api/carts", map[string]any{"index": 0, "label": label}, "", "", true)
		if response.Code != 400 || !reflect.DeepEqual(before, a.store.state.CartOptions) {
			t.Fatalf("nome invalido alterou cadastro: %q (%d)", label, response.Code)
		}
	}
}
