package main

import (
	"context"
	"encoding/json"
	"errors"
	"strings"
	"testing"
)

func TestV97AutomaticTTSFailureSkipsOnlyVoice(t *testing.T) {
	a, owner, ref := smartFixture(t, "fresh")
	const reason = "serviço de voz temporariamente indisponível"
	a.synthesize = func(context.Context, SpeechRequest, string) error { return errors.New(reason) }
	if err := a.store.update(func(st *State) error {
		st.Queue = []Entry{
			{ID: "drop-erro", TrackID: ref, Source: "Manual"},
			{ID: "refrao", TrackID: "@REFRAO", Source: "Manual", BlockKind: "musical"},
			{ID: "musica", TrackID: st.Tracks[0].ID, Source: "Manual", BlockKind: "musical"},
		}
		return nil
	}); err != nil {
		t.Fatal(err)
	}

	// Manual mode keeps the failed speech in place for a real retry.
	r := request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
	if r.Code != 409 || len(a.store.state.Queue) != 3 || a.store.state.Queue[0].ID != "drop-erro" {
		t.Fatal("falha manual não deve consumir o drop", r.Code, r.Body.String())
	}

	// Only automatic playout may remove the specific failed head.
	r = request(t, a, "POST", "/api/take", map[string]bool{"skipFailedSpeech": true}, "", owner, true)
	var skipped struct {
		SkippedSpeech bool   `json:"skippedSpeech"`
		Entry         Entry  `json:"entry"`
		Reason        string `json:"reason"`
	}
	if r.Code != 200 || json.Unmarshal(r.Body.Bytes(), &skipped) != nil || !skipped.SkippedSpeech || skipped.Entry.ID != "drop-erro" || !strings.Contains(skipped.Reason, reason) {
		t.Fatal("falha automática não foi sinalizada", r.Code, r.Body.String())
	}
	if len(a.store.state.Queue) != 2 || a.store.state.Queue[0].TrackID != "@REFRAO" || a.store.state.Queue[1].ID != "musica" {
		t.Fatal("refrao e musica devem permanecer na ordem original")
	}

	r = request(t, a, "POST", "/api/take", map[string]bool{"skipFailedSpeech": true}, "", owner, true)
	if r.Code != 200 || len(a.store.state.Queue) != 1 || a.store.state.Queue[0].ID != "musica" {
		t.Fatal("a execução deve seguir para o refrão", r.Code, r.Body.String())
	}
	r = request(t, a, "POST", "/api/take", map[string]bool{"skipFailedSpeech": true}, "", owner, true)
	if r.Code != 200 || len(a.store.state.Queue) != 0 {
		t.Fatal("a música seguinte deve continuar normalmente", r.Code, r.Body.String())
	}
}

func TestV97FailedSpeechSkipRejectsMovedItemAndPause(t *testing.T) {
	a, _, ref := smartFixture(t, "fresh")
	if err := a.store.update(func(st *State) error {
		st.Queue = []Entry{{ID: "pausa", TrackID: "@PAUSA"}, {ID: "drop", TrackID: ref}}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	if _, err := a.skipFailedSpeechHead("drop"); err == nil || len(a.store.state.Queue) != 2 {
		t.Fatal("TTS mudou de posição e foi removido")
	}
	if _, err := a.skipFailedSpeechHead("pausa"); err == nil || len(a.store.state.Queue) != 2 {
		t.Fatal("PAUSA do operador foi removida")
	}
	if err := a.store.update(func(st *State) error { st.Queue = st.Queue[1:]; st.PauseHold = true; return nil }); err != nil {
		t.Fatal(err)
	}
	if _, err := a.skipFailedSpeechHead("drop"); err == nil || len(a.store.state.Queue) != 1 {
		t.Fatal("PAUSA ativa não foi respeitada")
	}
}
