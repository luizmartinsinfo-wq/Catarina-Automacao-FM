package main

import (
	"testing"
	"time"
)

const qtTestOwner = "qt-catarina-laboratorio-2c-test"
const qtTestSession = "sessao-wasapi-2c"

func armQtContinuityForTest(a *App) {
	a.nativeShell = true
	a.store.mu.Lock()
	a.store.lease = qtTestOwner
	a.store.leaseAt = time.Now()
	a.qtMu.Lock()
	a.qtAuto = qtContinuityState{Owner: qtTestOwner, Session: qtTestSession, Armed: true}
	a.qtMu.Unlock()
	a.store.mu.Unlock()
}

func TestQtPCMQueuesTheExactNextTrackWithActiveLease(t *testing.T) {
	a, entry, track, health := detachedCommitFixture(t)
	armQtContinuityForTest(a)
	health.Mode = "interface_ativa"
	decoded, err := prepareDetachedPCM(entry, track)
	if err != nil {
		t.Fatal(err)
	}
	mixer := simulatedOfficialMixer()
	if err := a.queueQtPCM(health, time.Now(), qtTestSession, entry, track, decoded, mixer); err != nil {
		t.Fatalf("Qt nao preparou a transicao: %v", err)
	}
	if got := mixer.programProgress().NextEntry; got != entry.ID {
		t.Fatalf("proximo PCM incorreto: %q", got)
	}
	if len(a.store.state.Queue) != 1 || a.store.state.Queue[0].ID != "depois" {
		t.Fatalf("a fila da grade foi consumida incorretamente: %+v", a.store.state.Queue)
	}
	format := pcmFormat{sampleRate: 100, channels: 2, bits: 16, validBits: 16, blockAlign: 4}
	buffer := make([]byte, 100*4)
	for step := 0; step < 25; step++ {
		if _, err := mixer.renderAudio(buffer, format); err != nil {
			t.Fatal(err)
		}
		if got := mixer.programProgress(); got.CurrentEntry == entry.ID {
			if got.Transitions < 1 {
				t.Fatal("mixer nao registrou transicao Qt")
			}
			return
		}
	}
	t.Fatal("o mixer nao trocou de musica sem o navegador")
}

func TestQtPCMCompletesTwoConsecutiveTransitionsWithoutBrowser(t *testing.T) {
	a, first, firstTrack, health := detachedCommitFixture(t)
	armQtContinuityForTest(a)
	health.Mode = "interface_ativa"
	mixer := simulatedOfficialMixer()
	pcm := func(entry Entry) *mediaTrack {
		return &mediaTrack{token: entry.ID, name: entry.ID, kind: "music", sampleRate: 100,
			pcm16: make([]int16, 20*100*2)}
	}
	if err := a.queueQtPCM(health, time.Now(), qtTestSession, first, firstTrack, pcm(first), mixer); err != nil {
		t.Fatal(err)
	}
	format := pcmFormat{sampleRate: 100, channels: 2, bits: 16, validBits: 16, blockAlign: 4}
	buffer := make([]byte, 100*4)
	renderUntil := func(want string) {
		t.Helper()
		for step := 0; step < 25; step++ {
			if _, err := mixer.renderAudio(buffer, format); err != nil {
				t.Fatal(err)
			}
			if mixer.programProgress().CurrentEntry == want {
				return
			}
		}
		t.Fatalf("motor Qt nao trocou para %s", want)
	}
	renderUntil(first.ID)

	second := a.store.state.Queue[0]
	secondTrack, exists := a.store.trackLocked(second.TrackID)
	if !exists {
		t.Fatal("segunda musica desapareceu da biblioteca")
	}
	health.CurrentEntry = first.ID
	health.NextCandidate = nextAudioCandidate{EntryID: second.ID, TrackID: second.TrackID, Status: "arquivo_direto"}
	health.schedulerFingerprint = schedulerFingerprint(&a.store.state)
	if err := a.queueQtPCM(health, time.Now(), qtTestSession, second, secondTrack, pcm(second), mixer); err != nil {
		t.Fatalf("segunda troca Qt falhou: %v", err)
	}
	renderUntil(second.ID)
	if got := mixer.programProgress().Transitions; got < 2 {
		t.Fatalf("motor Qt registrou apenas %d transicoes", got)
	}
	if len(a.store.state.Queue) != 0 {
		t.Fatal("a grade nao concluiu exatamente as duas entradas preparadas")
	}
}

func TestQtPCMRejectsChangedQueueLeaseScheduleOrHold(t *testing.T) {
	tests := []struct {
		name   string
		change func(*App, *automationHealthResult)
	}{
		{"outro operador", func(a *App, _ *automationHealthResult) { a.store.lease = "browser-outro-123456" }},
		{"cabeca alterada", func(a *App, _ *automationHealthResult) { a.store.state.Queue[0].ID = "mudou" }},
		{"MAPA alterado", func(a *App, _ *automationHealthResult) { a.store.state.Settings.MapPlanEnabled = true }},
		{"grade em PAUSA", func(a *App, _ *automationHealthResult) { a.store.state.PauseHold = true }},
		{"arquivo removido", func(a *App, _ *automationHealthResult) { a.store.state.Tracks[0].Title = "alterado" }},
		{"comando especial", func(_ *App, h *automationHealthResult) { h.NextCandidate.Status = "comando_pausa" }},
		{"bloco comercial iminente", func(_ *App, h *automationHealthResult) {
			h.UpcomingClock = &UpcomingBlock{Source: "MAPA", Kind: "commercial"}
		}},
	}
	for _, tc := range tests {
		t.Run(tc.name, func(t *testing.T) {
			a, entry, track, health := detachedCommitFixture(t)
			armQtContinuityForTest(a)
			health.Mode = "interface_ativa"
			decoded, err := prepareDetachedPCM(entry, track)
			if err != nil {
				t.Fatal(err)
			}
			mixer := simulatedOfficialMixer()
			a.store.mu.Lock()
			tc.change(a, &health)
			a.store.mu.Unlock()
			if err := a.queueQtPCM(health, time.Now(), qtTestSession, entry, track, decoded, mixer); err == nil {
				t.Fatal("transicao Qt nao respeitou a condicao alterada")
			}
			if mixer.programProgress().NextEntry != "" || len(a.store.state.Queue) != 2 {
				t.Fatal("transicao recusada modificou o mixer ou a grade")
			}
		})
	}
}

func TestQtContinuationKeepsDueMAPABeforeMusicalGRADE(t *testing.T) {
	a, _, _, health := detachedCommitFixture(t)
	armQtContinuityForTest(a)
	health.Mode = "interface_ativa"
	now := time.Now()
	due := now.Add(-time.Minute).Format(time.RFC3339)
	mapEntry := Entry{ID: "comercial-mapa", TrackID: a.store.state.Tracks[0].ID, BlockID: "mapa", BlockKind: "commercial", ScheduledAt: due}
	musicEntry := Entry{ID: "musica-grade", TrackID: a.store.state.Tracks[1].ID, BlockID: "grade", BlockKind: "music", ScheduledAt: due}
	if err := a.store.update(func(st *State) error {
		st.Settings.MapPlanEnabled = true
		st.Settings.TextPlanEnabled = true
		st.Tracks[0].Kind = "commercial"
		st.Queue = []Entry{mapEntry, musicEntry}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	health.NextCandidate = nextAudioCandidate{EntryID: musicEntry.ID, TrackID: musicEntry.TrackID, Status: "arquivo_direto"}
	health.schedulerFingerprint = schedulerFingerprint(&a.store.state)
	if shouldQtEnqueueAt(health, &a.store.state, now) {
		t.Fatal("Qt permitiria iniciar GRADE musical antes de MAPA comercial")
	}
	health.NextCandidate = nextAudioCandidate{EntryID: mapEntry.ID, TrackID: mapEntry.TrackID, Status: "arquivo_direto"}
	if !shouldQtEnqueueAt(health, &a.store.state, now) {
		t.Fatal("Qt bloqueou MAPA que ja estava a frente da GRADE")
	}
}

func TestQtContinuityDisarmsOnBrowserLeaseAndRelease(t *testing.T) {
	a, _ := testApp(t)
	armQtContinuityForTest(a)
	if !a.qtContinuityAllows(qtTestSession) {
		t.Fatal("sessao Qt valida nao foi autorizada")
	}
	if r := request(t, a, "POST", "/api/lease/release", nil, "", qtTestOwner, true); r.Code != 200 {
		t.Fatalf("handoff de lease Qt: %s", r.Body.String())
	}
	if a.qtContinuityEnabled() {
		t.Fatal("Qt continuou automatizando apos transferir ao navegador")
	}
	armQtContinuityForTest(a)
	a.store.mu.Lock()
	a.store.leaseAt = time.Now().Add(-25 * time.Second)
	a.store.mu.Unlock()
	if r := request(t, a, "POST", "/api/lease", map[string]string{"owner": "browser-operador-123456"}, "", "", true); r.Code != 200 {
		t.Fatalf("browser nao recuperou controle: %s", r.Body.String())
	}
	if a.qtContinuityEnabled() || a.qtContinuityAllows(qtTestSession) {
		t.Fatal("Qt continuou automatizando apos tomada por outra janela")
	}
}

func TestQtContinuityAPIDoesNotArmWithoutPhysicalPlayback(t *testing.T) {
	a, _ := testApp(t)
	a.nativeShell = true
	if got := request(t, a, "GET", "/api/native-qt/continuity", nil, "", "", true); got.Code != 200 {
		t.Fatal(got.Code)
	}
	if got := request(t, a, "POST", "/api/native-qt/continuity", map[string]string{"action": "arm", "session": qtTestSession}, "", qtTestOwner, false); got.Code != 401 {
		t.Fatal("sessao nao autenticada armou a continuidade")
	}
	if got := request(t, a, "POST", "/api/lease", map[string]string{"owner": qtTestOwner}, "", "", true); got.Code != 200 {
		t.Fatal(got.Code)
	}
	if got := request(t, a, "POST", "/api/native-qt/continuity", map[string]string{"action": "arm", "session": qtTestSession}, "", qtTestOwner, true); got.Code != 409 {
		t.Fatal("motor sem PCM fisico foi autorizado: ", got.Code)
	}
}
