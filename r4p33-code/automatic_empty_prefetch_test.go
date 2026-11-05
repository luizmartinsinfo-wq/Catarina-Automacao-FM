package main

import (
	"testing"
)

func TestEmptyAutoOverlapRejectedEvenWithLegacyAutoFill(t *testing.T) {
	st := State{}
	st.Settings.AutoFill = true
	if err := validateOverlapTake(&st, true, true, true, ""); err == nil {
		t.Fatal("fila vazia não deve mais autorizar sorteio automático antecipado")
	}
	tests := []struct {
		name                string
		change              func(*State)
		overlap, auto, nat  bool
		expected            string
	}{
		{"outro motor", nil, true, true, false, ""},
		{"sem sobreposicao", nil, false, true, true, ""},
		{"identidade de fila", nil, true, true, true, "outra"},
		{"grade alterada", func(s *State) { s.Queue = []Entry{{ID: "inserida"}} }, true, true, true, ""},
		{"autofill desativado", func(s *State) { s.Settings.AutoFill = false }, true, true, true, ""},
		{"pausa", func(s *State) { s.PauseHold = true }, true, true, true, ""},
	}
	for _, tc := range tests {
		t.Run(tc.name, func(t *testing.T) {
			copy := st
			if tc.change != nil {
				tc.change(&copy)
			}
			if err := validateOverlapTake(&copy, tc.overlap, tc.auto, tc.nat, tc.expected); err == nil {
				t.Fatal("uma transicao automatica insegura foi aceita")
			}
		})
	}
	st.Queue = []Entry{{ID: "previsto"}}
	if err := validateOverlapTake(&st, true, false, true, "previsto"); err != nil {
		t.Fatalf("reserva antiga por identidade deve continuar funcionando: %v", err)
	}
	if err := validateOverlapTake(&st, true, false, true, "outra"); err == nil {
		t.Fatal("item antigo diferente foi aceito")
	}
}

func TestEmptyAutoAPIRefusesWhenNoWindowsWASAPIIsRunning(t *testing.T) {
	a, _ := testApp(t)
	if got := request(t, a, "POST", "/api/lease", map[string]any{"owner": "qt-catarina-auto-teste"}, "", "", true); got.Code != 200 {
		t.Fatal(got.Code)
	}
	initial := len(a.store.state.Queue)
	got := request(t, a, "POST", "/api/take", map[string]any{
		"allowOverlap": true, "nativeOfficial": true, "autoEmpty": true,
	}, "", "qt-catarina-auto-teste", true)
	if got.Code != 409 || len(a.store.state.Queue) != initial {
		t.Fatalf("TAKE antecipado sem WASAPI ativo: %d, fila=%d", got.Code, len(a.store.state.Queue))
	}
}
