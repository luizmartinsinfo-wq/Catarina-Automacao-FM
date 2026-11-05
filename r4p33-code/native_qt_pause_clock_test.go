package main

import (
	"context"
	"os"
	"path/filepath"
	"testing"
	"time"
)

func qtPauseFixture(t *testing.T) (*App, Entry, automationHealthResult) {
	t.Helper()
	a, _, _, health := detachedCommitFixture(t)
	entry := Entry{ID: "pausa-grade", TrackID: "@PAUSA", Source: "grade"}
	if err := a.store.update(func(st *State) error {
		st.Queue[0] = entry
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	armQtContinuityForTest(a)
	health.Mode = "interface_ativa"
	health.RemainingSec = 5
	health.NextCandidate = nextAudioCandidate{EntryID: entry.ID, TrackID: entry.TrackID, Status: "comando_pausa"}
	health.schedulerFingerprint = schedulerFingerprint(&a.store.state)
	return a, entry, health
}

func TestQtGradePauseKeepsPlayingAudioAndHoldsFollowingQueue(t *testing.T) {
	a, entry, health := qtPauseFixture(t)
	mixer := simulatedOfficialMixer()
	before := mixer.programProgress()
	if err := a.holdQtGradeAtEnd(health, qtTestSession, time.Now()); err != nil {
		t.Fatal(err)
	}
	if !a.store.state.PauseHold || a.store.state.HoldEntry == nil ||
		a.store.state.HoldEntry.ID != entry.ID || a.store.state.HoldEntry.TrackID != "@PAUSA" {
		t.Fatal("PAUSA nao marcou o estado da grade")
	}
	if len(a.store.state.Queue) != 1 || a.store.state.Queue[0].ID != "depois" {
		t.Fatal("PAUSA apagou ou reordenou a proxima musica")
	}
	if after := mixer.programProgress(); after.CurrentEntry != before.CurrentEntry || after.Paused {
		t.Fatal("PAUSA da grade interrompeu o audio atual")
	}
	if err := a.holdQtGradeAtEnd(health, qtTestSession, time.Now()); err == nil {
		t.Fatal("PAUSA duplicada deveria ser recusada")
	}
	store, err := openStore(a.store.dir)
	if err != nil || !store.state.PauseHold || store.state.HoldEntry.ID != entry.ID {
		t.Fatalf("PAUSA nao persistiu: %v", err)
	}
}

func TestQtGradePauseRejectsEarlyStaleOrUnauthorizedHold(t *testing.T) {
	cases := []struct {
		name   string
		change func(*App, *automationHealthResult)
	}{
		{"muito cedo", func(_ *App, h *automationHealthResult) { h.RemainingSec = 20 }},
		{"pausa do mixer", func(_ *App, h *automationHealthResult) { h.AudioPaused = true }},
		{"sem reproducao", func(_ *App, h *automationHealthResult) { h.AudioPlaying = false }},
		{"bloco comercial", func(_ *App, h *automationHealthResult) { h.UpcomingClock = &UpcomingBlock{Kind: "commercial"} }},
		{"outra sessao", func(a *App, _ *automationHealthResult) { a.store.lease = "outro-operador" }},
		{"cabeca mudou", func(a *App, _ *automationHealthResult) { a.store.state.Queue[0].ID = "outra" }},
		{"TXT atualizado", func(a *App, _ *automationHealthResult) { a.store.state.Settings.TextPlanEnabled = true }},
		{"PAUSA futura", func(a *App, _ *automationHealthResult) {
			a.store.state.Queue[0].ScheduledAt = time.Now().Add(time.Hour).Format(time.RFC3339)
		}},
	}
	for _, tc := range cases {
		t.Run(tc.name, func(t *testing.T) {
			a, _, health := qtPauseFixture(t)
			a.store.mu.Lock()
			tc.change(a, &health)
			expected := a.store.state.Queue[0].ID
			a.store.mu.Unlock()
			if err := a.holdQtGradeAtEnd(health, qtTestSession, time.Now()); err == nil {
				t.Fatal("PAUSA mudou durante transicao e foi consumida")
			}
			if a.store.state.PauseHold || len(a.store.state.Queue) != 2 || a.store.state.Queue[0].ID != expected {
				t.Fatal("PAUSA recusada modificou fila")
			}
		})
	}
}

func TestQtManualGradePauseAndResumeOnlyWithLease(t *testing.T) {
	a, _ := testApp(t)
	a.nativeShell = true
	entry := Entry{ID: "comando-pausa", TrackID: "@PAUSA"}
	if err := a.store.update(func(st *State) error {
		st.Queue = []Entry{entry, {ID: "musica-depois", TrackID: st.Tracks[0].ID}}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	owner := "qt-catarina-pausa-operador"
	if got := request(t, a, "POST", "/api/native-qt/grade-pause", map[string]string{"expectedEntryId": entry.ID}, "", owner, true); got.Code != 409 {
		t.Fatal("PAUSA executada sem controle Qt")
	}
	if got := request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true); got.Code != 200 {
		t.Fatal(got.Body.String())
	}
	if got := request(t, a, "POST", "/api/native-qt/grade-pause", map[string]string{"expectedEntryId": "desatualizada"}, "", owner, true); got.Code != 409 {
		t.Fatal("PAUSA antiga foi aceita")
	}
	if got := request(t, a, "POST", "/api/native-qt/grade-pause", map[string]string{"expectedEntryId": entry.ID}, "", owner, true); got.Code != 200 {
		t.Fatalf("PAUSA Qt recusada: %s", got.Body.String())
	}
	if !a.store.state.PauseHold || len(a.store.state.Queue) != 1 {
		t.Fatal("PAUSA manual nao manteve a proxima musica")
	}
	if got := request(t, a, "POST", "/api/resume", map[string]any{}, "", owner, true); got.Code != 200 {
		t.Fatalf("retomada de grade recusada: %s", got.Body.String())
	}
	if a.store.state.PauseHold || a.store.state.HoldEntry != nil || a.store.state.Queue[0].ID != "musica-depois" {
		t.Fatal("retomada Qt alterou indevidamente a grade")
	}
}

func TestQtClockBankUsesExactHHMMAndNeverAnotherMinute(t *testing.T) {
	a, _, _, health := detachedCommitFixture(t)
	armQtContinuityForTest(a)
	folder := t.TempDir()
	playAt := time.Now().Add(20 * time.Second)
	name := playAt.Format("1504") + ".mp3"
	if err := os.WriteFile(filepath.Join(folder, name), mp3Fixture(), 0600); err != nil {
		t.Fatal(err)
	}
	entry := Entry{ID: "hc-do-banco", TrackID: "@HC"}
	if err := a.store.update(func(st *State) error {
		st.Settings.ClockSource = "files"
		st.Settings.ClockFolder = folder
		st.Queue[0] = entry
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	health.Mode = "interface_ativa"
	health.NextCandidate = nextAudioCandidate{EntryID: entry.ID, TrackID: "@HC", Status: "requer_resolucao_do_motor"}
	health.schedulerFingerprint = schedulerFingerprint(&a.store.state)
	track, ok := a.qtResolvedTrackAtLocked(entry, playAt)
	if !ok || track.Code != "HC" || track.Path != filepath.Join(folder, name) || track.Title != "Hora certa · "+playAt.Format("15:04") {
		t.Fatal("Qt escolheu banco HC incorreto")
	}
	if !a.canQtEnqueue(health, qtTestSession, time.Now()) {
		t.Fatal("HC do banco correto nao foi liberado para continuidade")
	}
	decoded, err := prepareDetachedPCM(entry, track)
	if err != nil {
		t.Fatal(err)
	}
	mixer := simulatedOfficialMixer()
	if err := a.queueQtPCM(health, time.Now(), qtTestSession, entry, track, decoded, mixer); err != nil {
		t.Fatal(err)
	}
	if mixer.programProgress().NextEntry != entry.ID || len(a.store.state.Queue) != 1 || a.store.state.Queue[0].ID != "depois" {
		t.Fatal("HC nao reservou no mixer ou alterou a fila")
	}
	if _, ok := qtFileClockTrack(&a.store.state, playAt.Add(time.Minute)); ok {
		t.Fatal("HC reutilizou arquivo do minuto anterior")
	}
}

func TestQtClockBankRejectsMissingInvalidAndNonFileSources(t *testing.T) {
	a, _, _, _ := detachedCommitFixture(t)
	folder := t.TempDir()
	at := time.Now()
	a.store.state.Settings.ClockSource = "tts"
	a.store.state.Settings.ClockFolder = folder
	if _, ok := qtFileClockTrack(&a.store.state, at); ok {
		t.Fatal("HC TTS foi tratado como arquivo pronto")
	}
	a.store.state.Settings.ClockSource = "files"
	if _, ok := qtFileClockTrack(&a.store.state, at); ok {
		t.Fatal("HC inexistente foi liberado")
	}
	if err := os.WriteFile(filepath.Join(folder, at.Format("1504")+".mp3"), []byte("arquivo-invalido"), 0600); err != nil {
		t.Fatal(err)
	}
	if _, ok := qtFileClockTrack(&a.store.state, at); ok {
		t.Fatal("HC invalido foi liberado para Qt")
	}
}

func TestQtTakeHCFileDoesNotCallCloudAndPreservesNextMusic(t *testing.T) {
	a, tracks := testApp(t)
	a.nativeShell = true
	folder := t.TempDir()
	file := filepath.Join(folder, time.Now().Format("1504")+".mp3")
	if err := os.WriteFile(file, mp3Fixture(), 0600); err != nil {
		t.Fatal(err)
	}
	entry := Entry{ID: "hc-play-qt", TrackID: "@HC"}
	if err := a.store.update(func(st *State) error {
		st.Settings.ClockSource = "files"
		st.Settings.ClockFolder = folder
		st.Queue = []Entry{entry, {ID: "depois-hc", TrackID: tracks[0].ID}}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	owner := "qt-catarina-hc-operador"
	if got := request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true); got.Code != 200 {
		t.Fatal(got.Body.String())
	}
	a.synthesize = func(context.Context, SpeechRequest, string) error {
		t.Fatal("HC em arquivo fez sintese de voz inesperada")
		return nil
	}
	q := map[string]any{"nativeQt": true, "nativeOfficial": true, "expectedEntryId": entry.ID}
	if got := request(t, a, "POST", "/api/take", q, "", owner, true); got.Code != 200 {
		t.Fatalf("HC de arquivo nao iniciou via TAKE Qt: %d %s", got.Code, got.Body.String())
	}
	if len(a.store.state.Queue) != 1 || a.store.state.Queue[0].ID != "depois-hc" {
		t.Fatal("TAKE do HC consumiu audio posterior")
	}
}
