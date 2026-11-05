package main

import (
	"encoding/json"
	"testing"
	"time"
)

func TestDetachedClockOnlyTakesOverAfterLeaseExpires(t *testing.T) {
	now := time.Date(2026, 10, 31, 14, 0, 0, 0, time.UTC)
	checks := []struct {
		name    string
		lease   time.Time
		playing bool
		want    bool
	}{
		{"sem janela anterior", time.Time{}, true, false},
		{"navegador responsivo", now.Add(-3 * time.Second), true, false},
		{"limite ainda seguro", now.Add(-12 * time.Second), true, false},
		{"janela desconectada", now.Add(-13 * time.Second), true, true},
		{"audio encerrado", now.Add(-20 * time.Second), false, false},
	}
	for _, check := range checks {
		t.Run(check.name, func(t *testing.T) {
			got := shouldRunDetachedClock(check.lease, now, check.playing)
			if got != check.want {
				t.Fatalf("controle independente = %v, esperado %v", got, check.want)
			}
		})
	}
}

func TestAutomationTickResponseRetainsBrowserContract(t *testing.T) {
	b, err := json.Marshal(automationTickResult{Inserted: 2, ClockBlocks: 1, ContinuousBlocks: 1})
	if err != nil {
		t.Fatal(err)
	}
	var fields map[string]json.RawMessage
	if err = json.Unmarshal(b, &fields); err != nil {
		t.Fatal(err)
	}
	for _, name := range []string{"inserted", "clockBlocks", "continuousBlocks", "interrupt", "textError", "textFile", "mapError", "mapFile", "txtWatch", "readingsChanged"} {
		if _, ok := fields[name]; !ok {
			t.Errorf("/api/tick perdeu o campo %s", name)
		}
	}
}

func TestAutomationHealthDistinguishesLeasePauseAndMissingNext(t *testing.T) {
	now := time.Date(2026, 10, 31, 14, 0, 0, 0, time.UTC)
	checks := []struct {
		name     string
		lease    time.Time
		playing  bool
		progress nativeProgramProgress
		queue    int
		mode     string
		warning  bool
	}{
		{"interface presente", now.Add(-2 * time.Second), true, nativeProgramProgress{CurrentEntry: "A"}, 3, "interface_ativa", false},
		{"sem interface com proximo preparado", now.Add(-20 * time.Second), true, nativeProgramProgress{CurrentEntry: "A", NextEntry: "B"}, 3, "relogio_independente", false},
		{"sem interface nem proximo", now.Add(-20 * time.Second), true, nativeProgramProgress{CurrentEntry: "A"}, 3, "sem_proximo_preparado", true},
		{"pausa respeitada", now.Add(-20 * time.Second), true, nativeProgramProgress{Paused: true}, 3, "pausado", false},
		{"audio parado", now.Add(-20 * time.Second), false, nativeProgramProgress{}, 3, "sem_audio", false},
		{"grade vazia", now.Add(-20 * time.Second), true, nativeProgramProgress{CurrentEntry: "A"}, 0, "relogio_independente", false},
	}
	for _, check := range checks {
		t.Run(check.name, func(t *testing.T) {
			got := classifyAutomationHealth(check.lease, now, check.playing, check.progress, check.queue)
			if got.Mode != check.mode || got.NeedsAttention != check.warning {
				t.Fatalf("estado = %q / aviso %t; esperado %q / %t", got.Mode, got.NeedsAttention, check.mode, check.warning)
			}
		})
	}
}
