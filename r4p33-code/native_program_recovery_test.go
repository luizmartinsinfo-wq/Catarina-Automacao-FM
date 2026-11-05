package main

import "testing"

func TestNativeProgramRecoveryKeepsCurrentAndNext(t *testing.T) {
	var r nativeProgramRecovery
	first := nativeTakenTrack{entry: Entry{ID: "grade-1"}, track: Track{ID: "musica-1", Title: "Música atual"}}
	next := nativeTakenTrack{entry: Entry{ID: "grade-2"}, track: Track{ID: "vinheta-2", Title: "Vinheta seguinte"}}
	r.remember("sessao-1", first)
	r.remember("sessao-1", next)
	if got := r.lookup("sessao-1", "grade-1"); got == nil || got.Track.ID != "musica-1" {
		t.Fatalf("áudio atual perdeu identidade: %+v", got)
	}
	if got := r.lookup("sessao-1", "grade-2"); got == nil || got.Track.ID != "vinheta-2" {
		t.Fatalf("próximo áudio preparado não pode ser recuperado: %+v", got)
	}
	if r.lookup("sessao-antiga", "grade-1") != nil {
		t.Fatal("a interface não pode recuperar uma sessão WASAPI antiga")
	}
	r.reset("sessao-2")
	if r.lookup("sessao-2", "grade-1") != nil {
		t.Fatal("a sessão anterior não pode vazar para o novo PLAY")
	}
}

func TestNativeProgramRecoveryBoundsHistory(t *testing.T) {
	var r nativeProgramRecovery
	for i := 0; i < 30; i++ {
		id := string(rune('A' + i))
		r.remember("sessao-a", nativeTakenTrack{entry: Entry{ID: "entrada-" + id}, track: Track{ID: "audio-" + id}})
	}
	if len(r.order) != 16 || len(r.items) != 16 {
		t.Fatalf("histórico nativo sem limite: %d %d", len(r.order), len(r.items))
	}
	if r.lookup("sessao-a", "entrada-A") != nil {
		t.Fatal("itens antigos não foram descartados")
	}
	if r.lookup("sessao-a", "entrada-^") == nil {
		t.Fatal("último áudio não foi preservado")
	}
}
