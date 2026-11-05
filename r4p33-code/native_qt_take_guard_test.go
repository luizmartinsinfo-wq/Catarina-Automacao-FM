package main

import (
	"encoding/json"
	"testing"
)

func TestQtTakeGuardDoesNotConsumeCommands(t *testing.T) {
	a, tracks := testApp(t)
	owner := "qt-studio-exclusive-123456"
	if got := request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true); got.Code != 200 {
		t.Fatalf("lease: %s", got.Body.String())
	}
	entry := Entry{ID: uid(), TrackID: "@PAUSA", Source: "teste"}
	if err := a.store.update(func(s *State) error { s.Queue = []Entry{entry}; return nil }); err != nil {
		t.Fatal(err)
	}
	qtTake := func(expected string) int {
		t.Helper()
		got := request(t, a, "POST", "/api/take", map[string]any{
			"nativeQt": true, "nativeOfficial": true, "expectedEntryId": expected,
		}, "", owner, true)
		return got.Code
	}
	if code := qtTake(entry.ID); code != 409 {
		t.Fatalf("PAUSA foi consumida pelo Qt: %d", code)
	}
	a.store.mu.Lock()
	if len(a.store.state.Queue) != 1 || a.store.state.Queue[0].ID != entry.ID || a.store.state.PauseHold {
		a.store.mu.Unlock()
		t.Fatal("PAUSA alterada pelo PLAY Qt")
	}
	a.store.mu.Unlock()
	if err := a.store.update(func(s *State) error {
		s.Queue[0].TrackID = tracks[0].ID
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	if code := qtTake("entrada-antiga"); code != 409 {
		t.Fatalf("entrada antiga aceita: %d", code)
	}
	if code := qtTake(entry.ID); code != 200 {
		t.Fatalf("audio real nao foi selecionado: %d", code)
	}
	a.store.mu.Lock()
	remaining := len(a.store.state.Queue)
	a.store.mu.Unlock()
	if remaining != 0 {
		t.Fatalf("fila nao progrediu apos TAKE valido: %d", remaining)
	}
}

func TestQtTakeGuardRejectsReadingAndUnownedPlayback(t *testing.T) {
	a, tracks := testApp(t)
	entry := Entry{ID: uid(), TrackID: tracks[0].ID, Source: "teste"}
	if err := a.store.update(func(s *State) error { s.Queue = []Entry{entry}; return nil }); err != nil {
		t.Fatal(err)
	}
	owner := "qt-studio-exclusive-123456"
	if got := request(t, a, "POST", "/api/take", map[string]any{
		"nativeQt": true, "nativeOfficial": true, "expectedEntryId": entry.ID,
	}, "", owner, true); got.Code != 409 {
		t.Fatalf("PLAY Qt sem controle permitido: %d", got.Code)
	}
	if got := request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true); got.Code != 200 {
		t.Fatal(got.Body.String())
	}
	if err := a.store.update(func(s *State) error {
		for i := range s.Tracks {
			if s.Tracks[i].ID == tracks[0].ID {
				s.Tracks[i].Kind = "reading"
			}
		}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	got := request(t, a, "POST", "/api/take", map[string]any{
		"nativeQt": true, "nativeOfficial": true, "expectedEntryId": entry.ID,
	}, "", owner, true)
	if got.Code != 409 {
		t.Fatalf("leitura manual consumida: %d: %s", got.Code, got.Body.String())
	}
	var response map[string]any
	if err := json.Unmarshal(got.Body.Bytes(), &response); err != nil || response["error"] == "" {
		t.Fatal("erro de leitura manual nao explicado")
	}
	a.store.mu.Lock()
	defer a.store.mu.Unlock()
	if len(a.store.state.Queue) != 1 || a.store.state.Queue[0].ID != entry.ID {
		t.Fatal("entrada de leitura perdida")
	}
}

func TestQtTakeGuardRejectsOtherCommandsAndChangedQueue(t *testing.T) {
	for _, ref := range []string{"@HC", "@TTS:teste", "@LEITURA:teste", "@SMART:teste", "@CODIGO:aguardando"} {
		t.Run(ref, func(t *testing.T) {
			st := State{Queue: []Entry{{ID: "entrada-qt", TrackID: ref}}}
			if err := validateQtTakeHead(&st, "entrada-qt"); err == nil {
				t.Fatal("comando exigindo interface completa foi liberado")
			}
			if err := validateQtTakeHead(&st, "entrada-mudou"); err == nil {
				t.Fatal("fila reordenada foi aceita")
			}
		})
	}
	st := State{Queue: []Entry{{ID: "entrada-qt", TrackID: folderPrefix + "pasta-teste"}}}
	if err := validateQtTakeHead(&st, "entrada-qt"); err != nil {
		t.Fatalf("pasta com sorteio nao deveria ser bloqueada antes da resolucao: %v", err)
	}
}
