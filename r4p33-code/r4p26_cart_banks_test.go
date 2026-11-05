package main

import (
	"encoding/json"
	"os"
	"path/filepath"
	"reflect"
	"testing"
)

func TestR4P26SecondCartBankPersistsWithoutReplacingOriginal(t *testing.T) {
	a, tracks := testApp(t)
	first := map[string]any{"bank": 0, "index": 0, "trackId": tracks[0].ID, "shortcut": "F1", "color": "#33aa77"}
	second := map[string]any{"bank": 1, "index": 0, "trackId": tracks[1].ID, "loop": true, "color": "#bb6622"}
	for _, q := range []map[string]any{first, second} {
		if r := request(t, a, "POST", "/api/carts", q, "", "", true); r.Code != 200 {
			t.Fatalf("cart bank edit rejected: %s", r.Body.String())
		}
	}
	if r := request(t, a, "POST", "/api/carts", map[string]any{"bank": 0, "tabName": "VINHETAS"}, "", "", true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	if r := request(t, a, "POST", "/api/carts", map[string]any{"bank": 1, "tabName": "TRILHAS"}, "", "", true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	again, err := openStore(a.store.dir)
	if err != nil { t.Fatal(err) }
	if again.state.Carts[0] != tracks[0].ID || again.state.CartOptions[0].Color != "#33aa77" || again.state.CartOptions[0].Shortcut != "F1" {
		t.Fatal("first bank lost its original assignment/options")
	}
	if again.state.Carts2[0] != tracks[1].ID || !again.state.CartOptions2[0].Loop || again.state.CartOptions2[0].Color != "#bb6622" || again.state.CartOptions2[0].Shortcut != "" {
		t.Fatal("second bank did not save its independent silent-key assignments")
	}
	if !reflect.DeepEqual(again.state.CartTabNames, []string{"VINHETAS", "TRILHAS"}) {
		t.Fatal("tab names were not saved", again.state.CartTabNames)
	}
}

func TestR4P26OldStationMigratesWithBlankSecondBank(t *testing.T) {
	a, tracks := testApp(t)
	if err := a.store.update(func(st *State) error { st.Carts[0] = tracks[0].ID; return nil }); err != nil { t.Fatal(err) }
	data, err := json.Marshal(a.store.state)
	if err != nil { t.Fatal(err) }
	old := map[string]json.RawMessage{}
	if err := json.Unmarshal(data, &old); err != nil { t.Fatal(err) }
	delete(old, "carts2"); delete(old, "cartOptions2"); delete(old, "cartTabNames")
	data, err = json.Marshal(old)
	if err != nil { t.Fatal(err) }
	if err := os.WriteFile(filepath.Join(a.store.dir, "cadastro.json"), data, 0600); err != nil { t.Fatal(err) }
	again, err := openStore(a.store.dir)
	if err != nil { t.Fatal(err) }
	if again.state.Carts[0] != tracks[0].ID || len(again.state.Carts2) != 12 || len(again.state.CartOptions2) != 12 {
		t.Fatal("migration lost original buttons or did not create the second bank")
	}
	for _, option := range again.state.CartOptions2 {
		if option.Shortcut != "" { t.Fatal("new buttons must not get automatic shortcuts") }
	}
}

func TestR4P26InvalidTabAndShortcutCannotMutateButtons(t *testing.T) {
	a, tracks := testApp(t)
	before, _ := json.Marshal(a.store.state)
	for _, q := range []map[string]any{
		{"bank": -1, "index": 0, "trackId": tracks[0].ID},
		{"bank": 2, "index": 0, "trackId": tracks[0].ID},
		{"bank": 1, "index": 12, "trackId": tracks[0].ID},
		{"bank": 1, "index": 0, "shortcut": "T"}, // reserved for GRADE
		{"bank": 0, "tabName": ""},
	} {
		r := request(t, a, "POST", "/api/carts", q, "", "", true)
		after, _ := json.Marshal(a.store.state)
		if r.Code != 400 || string(before) != string(after) { t.Fatalf("invalid request mutated state: %#v (%d)", q, r.Code) }
	}
}
