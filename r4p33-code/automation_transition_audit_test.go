package main

import (
	"testing"
	"time"
)

func TestDetachedBroadcastAuditOnlyAfterRealPCMTransition(t *testing.T) {
	a, entry, track, health := detachedCommitFixture(t)
	mixer := simulatedOfficialMixer()
	decoded, err := prepareDetachedPCM(entry, track)
	if err != nil {
		t.Fatal(err)
	}
	if err := a.queueDetachedPCM(health, time.Now(), entry, track, decoded, mixer); err != nil {
		t.Fatal(err)
	}
	var history detachedPlaybackHistory
	history.remember("sessao-a", entry, track)
	if events := history.observe("sessao-a", mixer.programProgress()); len(events) != 0 {
		t.Fatal("reserva de audio nao prova transmissao")
	}
	format := pcmFormat{sampleRate: 100, channels: 2, bits: 16, validBits: 16, blockAlign: 4}
	buffer := make([]byte, 100*4)
	for step := 0; step < 25 && mixer.programProgress().CurrentEntry != entry.ID; step++ {
		if _, err = mixer.renderAudio(buffer, format); err != nil {
			t.Fatal(err)
		}
	}
	if mixer.programProgress().CurrentEntry != entry.ID {
		t.Fatal("WASAPI simulado nao comutou")
	}
	events := history.observe("sessao-a", mixer.programProgress())
	if len(events) != 1 || events[0].Action != "inicio" || events[0].EntryID != entry.ID {
		t.Fatalf("inicio nao observado no token do mixer: %+v", events)
	}
	if err := a.applyDetachedPlaybackAudit(events); err != nil {
		t.Fatal(err)
	}
	if events := history.observe("sessao-a", mixer.programProgress()); len(events) != 0 {
		t.Fatal("o mesmo PCM nao pode produzir dois inicios")
	}
	if _, active := a.store.state.ActivePlaybacks[entry.ID]; !active {
		t.Fatal("inicio real nao entrou no historico persistente")
	}
	end := history.observe("sessao-a", nativeProgramProgress{CurrentEntry: "faixa-operador"})
	if len(end) != 1 || end[0].Action != "transicao" || end[0].EntryID != entry.ID {
		t.Fatalf("termino nao observado: %+v", end)
	}
	if err := a.applyDetachedPlaybackAudit(end); err != nil {
		t.Fatal(err)
	}
	if err := a.applyDetachedPlaybackAudit(append(events, end...)); err != nil {
		t.Fatal(err)
	}
	if len(a.store.state.Played) != 1 || a.store.state.Played[0].EntryID != entry.ID || len(a.store.state.ActivePlaybacks) != 0 {
		t.Fatalf("historico duplicado ou sem termino: %+v", a.store.state.Played)
	}
	logged, err := a.store.eventsLocked(200)
	if err != nil {
		t.Fatal(err)
	}
	if len(logged) != 2 || logged[0].Action != "inicio" || logged[1].Action != "transicao" {
		t.Fatalf("JSONL duplicado: %+v", logged)
	}
}

func TestDetachedAuditHandlesBrowserReturnAndRendererStop(t *testing.T) {
	a, entry, track, _ := detachedCommitFixture(t)
	var h detachedPlaybackHistory
	h.remember("sessao-a", entry, track)
	begin := h.observe("sessao-a", nativeProgramProgress{CurrentEntry: entry.ID, ElapsedSec: 2})
	// Returning UI logs exactly the same queue entry before the observer does.
	a.store.mu.Lock()
	err := a.store.eventLocked(begin[0])
	a.store.mu.Unlock()
	if err != nil {
		t.Fatal(err)
	}
	if err := a.applyDetachedPlaybackAudit(begin); err != nil {
		t.Fatal(err)
	}
	end := h.observe("", nativeProgramProgress{})
	if len(end) != 1 || end[0].Action != "interrompido" || end[0].PlayedSeconds != 2 {
		t.Fatalf("encerramento fisico sem inferir conclusao: %+v", end)
	}
	if err := a.applyDetachedPlaybackAudit(end); err != nil {
		t.Fatal(err)
	}
	if len(a.store.state.Played) != 1 || a.store.state.Played[0].Status != "interrompido" {
		t.Fatal("auditoria nao encerrou a entrada do browser ao perder dispositivo")
	}
}
