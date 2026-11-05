package main

import (
	"encoding/json"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

const qtReadingCode = "LEITURA_QT_87"

func qtReadingFixture(t *testing.T) (*App, Entry, automationHealthResult, string) {
	t.Helper()
	a, _, _, health := detachedCommitFixture(t)
	path := filepath.Join(a.store.readingRoot, qtReadingCode+".txt")
	if err := os.WriteFile(path, []byte("Bom dia, ouvintes da Catarina FM!"), 0600); err != nil {
		t.Fatal(err)
	}
	entry := Entry{ID: "leitura-qt", TrackID: readingPrefix + qtReadingCode, Source: "TXT"}
	if err := a.store.update(func(st *State) error {
		st.Queue[0] = entry
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	armQtContinuityForTest(a)
	health.Mode = "interface_ativa"
	health.RemainingSec = 5
	health.NextCandidate = nextAudioCandidate{EntryID: entry.ID, TrackID: entry.TrackID, Status: "requer_resolucao_do_motor"}
	health.schedulerFingerprint = schedulerFingerprint(&a.store.state)
	return a, entry, health, path
}

func TestQtReadingHoldsNextMusicWithoutStoppingPlayingTrack(t *testing.T) {
	a, entry, health, _ := qtReadingFixture(t)
	mixer := simulatedOfficialMixer()
	before := mixer.programProgress()
	if err := a.holdQtReadingAtEnd(health, qtTestSession, time.Now()); err != nil {
		t.Fatal(err)
	}
	if !a.store.state.PauseHold || a.store.state.HoldEntry == nil ||
		a.store.state.HoldEntry.ID != entry.ID || len(a.store.state.Queue) != 1 ||
		a.store.state.Queue[0].ID != "depois" {
		t.Fatal("leitura Qt consumiu entrada errada ou perdeu a espera")
	}
	if after := mixer.programProgress(); after.CurrentEntry != before.CurrentEntry || after.Paused {
		t.Fatal("leitura de grade interrompeu a musica no ar")
	}
	if err := a.holdQtReadingAtEnd(health, qtTestSession, time.Now()); err == nil {
		t.Fatal("mesma leitura foi consumida duas vezes")
	}
	reopened, err := openStore(a.store.dir)
	if err != nil || !reopened.state.PauseHold || reopened.state.HoldEntry == nil ||
		reopened.state.HoldEntry.ID != entry.ID || len(reopened.state.Queue) != 1 {
		t.Fatalf("leitura nao persistiu: %v", err)
	}
}

func TestQtReadingRejectsMissingInvalidBedFutureAndLostControl(t *testing.T) {
	tests := []struct {
		name   string
		change func(*App, *automationHealthResult, string)
	}{
		{"arquivo sumiu", func(_ *App, _ *automationHealthResult, path string) { os.Remove(path) }},
		{"arquivo vazio", func(_ *App, _ *automationHealthResult, path string) { os.WriteFile(path, []byte(""), 0600) }},
		{"UTF invalido", func(_ *App, _ *automationHealthResult, path string) {
			os.WriteFile(path, []byte{0xff, 0xff, 0xff}, 0600)
		}},
		{"trilha vinculada", func(a *App, _ *automationHealthResult, _ string) {
			a.store.state.Readings = append(a.store.state.Readings, LiveReading{Code: qtReadingCode, Title: "Leitura", BedID: "trilha"})
		}},
		{"muito cedo", func(_ *App, h *automationHealthResult, _ string) { h.RemainingSec = 20 }},
		{"prioridade MAPA", func(_ *App, h *automationHealthResult, _ string) {
			h.UpcomingClock = &UpcomingBlock{Kind: "commercial"}
		}},
		{"controle perdido", func(a *App, _ *automationHealthResult, _ string) { a.store.lease = "outro" }},
		{"cabeça mudou", func(a *App, _ *automationHealthResult, _ string) { a.store.state.Queue[0].ID = "novo" }},
		{"leitura futura", func(a *App, _ *automationHealthResult, _ string) {
			a.store.state.Queue[0].ScheduledAt = time.Now().Add(time.Hour).Format(time.RFC3339)
		}},
	}
	for _, tc := range tests {
		t.Run(tc.name, func(t *testing.T) {
			a, _, health, path := qtReadingFixture(t)
			a.store.mu.Lock()
			tc.change(a, &health, path)
			id := a.store.state.Queue[0].ID
			a.store.mu.Unlock()
			if err := a.holdQtReadingAtEnd(health, qtTestSession, time.Now()); err == nil {
				t.Fatal("leitura invalida foi consumida")
			}
			if a.store.state.PauseHold || len(a.store.state.Queue) != 2 || a.store.state.Queue[0].ID != id {
				t.Fatal("falha da leitura alterou a fila")
			}
		})
	}
}

func TestQtReadingHTTPDisplaysCurrentTXTAndOnlyFinishesExactHold(t *testing.T) {
	a, entry, _, path := qtReadingFixture(t)
	owner := qtTestOwner
	// The fixture already armed the exact Qt owner and physical session. The
	// idle handler is tested with the synthetic platform (no WASAPI device).
	if got := request(t, a, "GET", "/api/native-qt/held-reading", nil, "", owner, true); got.Code != 409 {
		t.Fatal("leitura nao retida foi exposta")
	}
	if got := request(t, a, "POST", "/api/native-qt/grade-reading", map[string]string{"expectedEntryId": "antiga"}, "", owner, true); got.Code != 409 {
		t.Fatal("entrada desatualizada foi aceita")
	}
	if got := request(t, a, "POST", "/api/native-qt/grade-reading", map[string]string{"expectedEntryId": entry.ID}, "", owner, true); got.Code != 200 {
		t.Fatalf("leitura nao entrou em espera: %s", got.Body.String())
	}
	newText := "Texto atualizado pelo locutor, sem reiniciar a automação."
	if err := os.WriteFile(path, []byte(newText), 0600); err != nil {
		t.Fatal(err)
	}
	got := request(t, a, "GET", "/api/native-qt/held-reading", nil, "", owner, true)
	var payload struct {
		EntryID string `json:"entryId"`
		Text    string `json:"text"`
	}
	if got.Code != 200 || json.Unmarshal(got.Body.Bytes(), &payload) != nil ||
		payload.EntryID != entry.ID || payload.Text != newText {
		t.Fatalf("texto live TXT incorreto: %d %s", got.Code, got.Body.String())
	}
	if got := request(t, a, "POST", "/api/native-qt/finish-reading", map[string]string{"expectedEntryId": "errada"}, "", owner, true); got.Code != 409 {
		t.Fatal("conclusao de leitura errada liberou grade")
	}
	if !a.store.state.PauseHold || len(a.store.state.Queue) != 1 {
		t.Fatal("conclusao recusada retirou espera")
	}
	if got := request(t, a, "POST", "/api/native-qt/finish-reading", map[string]string{"expectedEntryId": entry.ID}, "", owner, true); got.Code != 200 {
		t.Fatalf("conclusao valida recusada: %s", got.Body.String())
	}
	if a.store.state.PauseHold || a.store.state.HoldEntry != nil || len(a.store.state.Queue) != 1 ||
		a.store.state.Queue[0].ID != "depois" {
		t.Fatal("leitura concluida nao devolveu controle da proxima musica")
	}
	if got := request(t, a, "GET", "/api/native-qt/held-reading", nil, "", owner, true); got.Code != 409 {
		t.Fatal("leitura concluida ainda foi exposta")
	}
	if len(strings.TrimSpace(newText)) == 0 {
		t.Fatal("teste de TXT vazio")
	}
}
