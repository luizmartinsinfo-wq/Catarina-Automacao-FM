package main

import (
	"reflect"
	"testing"
)

func TestV51PerButtonColorsAndFinishActionsPersist(t *testing.T) {
	a, tracks := testApp(t)
	for _, body := range []map[string]any{
		{"index": 0, "trackId": tracks[0].ID, "color": "#40a9cc", "next": "down"},
		{"index": 1, "trackId": tracks[0].ID, "color": "#a56bcc", "next": "program"},
		{"index": 0, "trackId": tracks[1].ID},
	} {
		if r := request(t, a, "POST", "/api/carts", body, "", "", true); r.Code != 200 {
			t.Fatal("failed to configure cart", body, r.Body.String())
		}
	}
	again, err := openStore(a.store.dir)
	if err != nil {
		t.Fatal(err)
	}
	if got := again.state.CartOptions[0]; got.Color != "#40a9cc" || got.Next != "down" {
		t.Fatal("lost color or finish action when reassigning audio", got)
	}
	if got := again.state.CartOptions[1]; got.Color != "#a56bcc" || got.Next != "program" {
		t.Fatal("lost second cart options", got)
	}
	if again.state.Carts[0] != tracks[1].ID || again.state.Carts[1] != tracks[0].ID {
		t.Fatal("cart actions must be saved per button, not per audio")
	}
}

func TestV51InvalidColorsAndFinishActionsRejectedAtomically(t *testing.T) {
	a, _ := testApp(t)
	before := append([]CartOption(nil), a.store.state.CartOptions...)
	for _, body := range []map[string]any{
		{"index": 0, "color": "red"},
		{"index": 0, "color": "#ff0000;opacity:0"},
		{"index": 0, "next": "diagonal"},
		{"index": 0, "next": "down", "loop": true},
	} {
		if r := request(t, a, "POST", "/api/carts", body, "", "", true); r.Code != 400 || !reflect.DeepEqual(before, a.store.state.CartOptions) {
			t.Fatal("invalid cart configuration changed state", body, r.Code)
		}
	}
	if r := request(t, a, "POST", "/api/carts", map[string]any{"index": 0, "color": "", "next": "", "loop": true}, "", "", true); r.Code != 200 {
		t.Fatal("loop without finish action should remain valid")
	}
}
