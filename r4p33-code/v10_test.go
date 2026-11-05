package main

import (
	"encoding/json"
	"os"
	"path/filepath"
	"reflect"
	"testing"
)

func TestLegacyCartsKeepAudioAndGainDefaultShortcuts(t *testing.T) {
	a, tracks := testApp(t)
	if err := a.store.update(func(st *State) error { st.Carts[0] = tracks[0].ID; return nil }); err != nil {
		t.Fatal(err)
	}
	b, _ := json.Marshal(a.store.state)
	var legacy map[string]any
	json.Unmarshal(b, &legacy)
	delete(legacy, "cartOptions")
	b, _ = json.Marshal(legacy)
	os.WriteFile(filepath.Join(a.store.dir, "cadastro.json"), b, 0600)
	again, err := openStore(a.store.dir)
	if err != nil || again.state.Carts[0] != tracks[0].ID || !reflect.DeepEqual(again.state.CartOptions, defaultCartOptions()) {
		t.Fatal("legacy assignment or default shortcuts lost", err)
	}
}

func TestCartShortcutAndLoopRemainIndependentForSameFile(t *testing.T) {
	a, tracks := testApp(t)
	for i := 0; i < 2; i++ {
		r := request(t, a, "POST", "/api/carts", map[string]any{"index": i, "trackId": tracks[0].ID, "loop": i == 0, "shortcut": []string{"shift+ctrl+a", "Alt+2"}[i]}, "", "", true)
		if r.Code != 200 {
			t.Fatal(r.Body.String())
		}
	}
	again, err := openStore(a.store.dir)
	if err != nil {
		t.Fatal(err)
	}
	if again.state.CartOptions[0] != (CartOption{Shortcut: "Ctrl+Shift+A", Loop: true}) || again.state.CartOptions[1] != (CartOption{Shortcut: "Alt+2", Loop: false}) || again.state.Carts[0] != again.state.Carts[1] {
		t.Fatal("per-button options were attached to the file or lost on restart")
	}
}

func TestCartPartialChangesAndDragAssignmentKeepOptions(t *testing.T) {
	a, tracks := testApp(t)
	for _, body := range []map[string]any{
		{"index": 0, "trackId": tracks[0].ID, "shortcut": "Ctrl+1", "loop": true},
		{"index": 0, "trackId": tracks[1].ID},
		{"index": 0, "loop": false},
	} {
		if r := request(t, a, "POST", "/api/carts", body, "", "", true); r.Code != 200 {
			t.Fatal(r.Body.String())
		}
	}
	if a.store.state.Carts[0] != tracks[1].ID || a.store.state.CartOptions[0] != (CartOption{Shortcut: "Ctrl+1", Loop: false}) {
		t.Fatal("partial option update changed assignment or drag cleared shortcut/loop")
	}
	request(t, a, "POST", "/api/carts", map[string]any{"index": 0, "shortcut": "", "loop": true}, "", "", true)
	if a.store.state.Carts[0] != tracks[1].ID || a.store.state.CartOptions[0].Shortcut != "" {
		t.Fatal("disabling shortcut cleared audio")
	}
	request(t, a, "POST", "/api/carts", map[string]any{"index": 0, "trackId": ""}, "", "", true)
	if a.store.state.Carts[0] != "" || !a.store.state.CartOptions[0].Loop {
		t.Fatal("clearing assignment cleared loop preference")
	}
}

func TestInvalidDuplicateAndReservedCartKeysAreAtomic(t *testing.T) {
	a, tracks := testApp(t)
	before, _ := json.Marshal(a.store.state)
	for _, body := range []map[string]any{
		{"trackId": tracks[0].ID},
		{"index": -1}, {"index": 12},
		{"index": 0, "trackId": tracks[1].ID, "shortcut": "F2", "loop": true},
		{"index": 0, "shortcut": "Ctrl+W"}, {"index": 0, "shortcut": "Alt+F4"},
		{"index": 0, "shortcut": "Ctrl+Ctrl+A"}, {"index": 0, "shortcut": "F13"},
		{"index": 0, "shortcut": "KEY_NOT_SUPPORTED"}, {"index": 0, "trackId": "absent"},
	} {
		r := request(t, a, "POST", "/api/carts", body, "", "", true)
		after, _ := json.Marshal(a.store.state)
		if r.Code != 400 || string(before) != string(after) {
			t.Fatal("invalid shortcut/index/reference changed saved button", body, r.Code)
		}
	}
	for raw, want := range map[string]string{"ctrl + shift + a": "Ctrl+Shift+A", "NUM1": "NUM1", "SPACE": "SPACE", "Alt+F2": "Alt+F2", "": ""} {
		if got, err := normalizedCartShortcut(raw); err != nil || got != want {
			t.Fatal("valid shortcut normalization", raw, got, err)
		}
	}
}

func TestCartUpdateSaveFailureRestoresAssignmentAndOptions(t *testing.T) {
	a, tracks := testApp(t)
	before, _ := json.Marshal(a.store.state)
	p := filepath.Join(a.store.dir, "not-a-directory")
	os.WriteFile(p, []byte("fixture"), 0600)
	a.store.dir = p
	r := request(t, a, "POST", "/api/carts", map[string]any{"index": 0, "trackId": tracks[0].ID, "shortcut": "Ctrl+2", "loop": true}, "", "", true)
	after, _ := json.Marshal(a.store.state)
	if r.Code != 400 || string(before) != string(after) {
		t.Fatal("failed save left partially modified live button")
	}
}

func TestSavedCartOptionsRejectAmbiguousOrIncompleteConfiguration(t *testing.T) {
	for _, mode := range []string{"duplicate", "incomplete"} {
		s, _ := fixture(t)
		if mode == "duplicate" {
			s.state.CartOptions[0].Shortcut = "F2"
		} else {
			s.state.CartOptions = s.state.CartOptions[:3]
		}
		b, _ := json.Marshal(s.state)
		os.WriteFile(filepath.Join(s.dir, "cadastro.json"), b, 0600)
		if _, err := openStore(s.dir); err == nil {
			t.Fatal("ambiguous or incomplete shortcut configuration accepted")
		}
	}
}
