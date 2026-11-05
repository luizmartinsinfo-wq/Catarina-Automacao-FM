package main

import (
	"reflect"
	"testing"
)

func TestV52CartOutputsInheritGlobalOrOverrideIndependently(t *testing.T) {
	a, tracks := testApp(t)
	for _, body := range []map[string]any{
		{"index": 0, "trackId": tracks[0].ID, "outputDevice": "sink-usb-1"},
		{"index": 1, "trackId": tracks[0].ID, "outputDevice": "@windows"},
		{"index": 2, "trackId": tracks[0].ID},
		{"index": 0, "trackId": tracks[1].ID},
	} {
		if r := request(t, a, "POST", "/api/carts", body, "", "", true); r.Code != 200 {
			t.Fatal("saída por botão não foi salva", r.Body.String())
		}
	}
	again, err := openStore(a.store.dir)
	if err != nil {
		t.Fatal(err)
	}
	got := again.state.CartOptions
	if got[0].OutputDevice != "sink-usb-1" || got[1].OutputDevice != "@windows" || got[2].OutputDevice != "" {
		t.Fatal("saída individual/padrão alterada", got[:3])
	}
	if again.state.Carts[0] != tracks[1].ID {
		t.Fatal("troca de arquivo apagou saída do botão")
	}
	if r := request(t, a, "POST", "/api/carts", map[string]any{"index": 0, "outputDevice": ""}, "", "", true); r.Code != 200 || a.store.state.CartOptions[0].OutputDevice != "" {
		t.Fatal("não foi possível voltar ao padrão geral")
	}
}

func TestV52InvalidCartDeviceIsRejected(t *testing.T) {
	a, _ := testApp(t)
	before := append([]CartOption(nil), a.store.state.CartOptions...)
	for _, device := range []string{"line\nbreak", "tab\tname", string(make([]byte, 513))} {
		if r := request(t, a, "POST", "/api/carts", map[string]any{"index": 0, "outputDevice": device}, "", "", true); r.Code != 400 || !reflect.DeepEqual(before, a.store.state.CartOptions) {
			t.Fatal("saída inválida aceita no cadastro", r.Code)
		}
	}
}
