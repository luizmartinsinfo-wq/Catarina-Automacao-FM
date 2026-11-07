package main

import (
	"context"
	"testing"
	"time"
)

func qtPreparedVoiceFixture(t *testing.T) (*App, Entry, Track) {
	t.Helper()
	a, command, _ := speechFixture(t)
	entry := queueSpeech(t, a, command)
	track, _, err := a.prepareSpeechEntry(context.Background(), entry.ID, time.Now())
	if err != nil {
		t.Fatal(err)
	}
	entry = a.store.state.Queue[0]
	return a, entry, track
}

func TestQtPreparedTTSCanTransitionWithoutGeneratingAgain(t *testing.T) {
	a, entry, track := qtPreparedVoiceFixture(t)
	armQtContinuityForTest(a)
	a.synthesize = func(context.Context, SpeechRequest, string) error {
		t.Fatal("Qt nao pode chamar o provedor TTS durante a transicao")
		return nil
	}
	now := time.Now()
	health := automationHealthResult{
		Mode: "interface_ativa", AudioPlaying: true, CurrentEntry: "tocando", RemainingSec: 20,
		NextCandidate: nextAudioCandidate{EntryID: entry.ID, TrackID: entry.TrackID, Status: "requer_resolucao_do_motor"},
	}
	health.schedulerFingerprint = schedulerFingerprint(&a.store.state)
	if !a.canQtEnqueue(health, qtTestSession, now) {
		t.Fatal("TTS preparado e validado nao ficou disponivel para Qt")
	}
	decoded, err := prepareDetachedPCM(entry, track)
	if err != nil {
		t.Fatal(err)
	}
	mixer := simulatedOfficialMixer()
	if err := a.queueQtPCM(health, now, qtTestSession, entry, track, decoded, mixer); err != nil {
		t.Fatal(err)
	}
	if mixer.programProgress().NextEntry != entry.ID || len(a.store.state.Queue) != 0 {
		t.Fatal("Qt nao reservou exatamente o TTS ja preparado")
	}
}

func TestQtPreparedTTSGuardsExpiryBedAndLiveReading(t *testing.T) {
	tests := []struct {
		name   string
		change func(*State)
	}{
		{"expirou", func(st *State) { st.Queue[0].Speech.ValidUntil = time.Now().Add(-time.Second).Format(time.RFC3339Nano) }},
		{"vence antes de ir ao ar", func(st *State) {
			st.Queue[0].Speech.ValidUntil = time.Now().Add(5 * time.Second).Format(time.RFC3339Nano)
		}},
		{"leitura ao vivo", func(st *State) { st.SpeechCommands[speechIndex(st, st.Queue[0].TrackID)].DeliveryMode = "text" }},
		{"arquivo nao cadastrado", func(st *State) { st.Queue[0].Speech.TrackID = "outro-arquivo" }},
	}
	for _, tc := range tests {
		t.Run(tc.name, func(t *testing.T) {
			a, _, _ := qtPreparedVoiceFixture(t)
			if err := a.store.update(func(st *State) error { tc.change(st); return nil }); err != nil {
				t.Fatal(err)
			}
			a.store.mu.Lock()
			entry := a.store.state.Queue[0]
			_, safe := a.qtResolvedTrackAtLocked(entry, time.Now().Add(20*time.Second))
			a.store.mu.Unlock()
			if safe {
				t.Fatal("Qt liberou locucao que requer outra preparacao ou mixagem")
			}
			if len(a.store.state.Queue) != 1 {
				t.Fatal("checagem do TTS consumiu a fila")
			}
		})
	}
}

func TestQtPreparedTTSWithBedCanBeResolvedWithoutRegeneration(t *testing.T) {
	a, entry, _ := qtPreparedVoiceFixture(t)
	if err := a.store.update(func(st *State) error {
		st.Tracks[len(st.Tracks)-1].BedID = "trilha"
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	a.store.mu.Lock()
	got, ready := a.qtResolvedTrackAtLocked(a.store.state.Queue[0], time.Now().Add(20*time.Second))
	a.store.mu.Unlock()
	if !ready || got.BedID != "trilha" || got.ID != entry.Speech.TrackID {
		t.Fatal("TTS ja sintetizado com trilha deveria permanecer pronto para o mixer nativo")
	}
}

func TestQtTakePreparedTTSDoesNotInvokeProvider(t *testing.T) {
	a, entry, _ := qtPreparedVoiceFixture(t)
	a.nativeShell = true
	owner := "qt-catarina-prepared-tts-test"
	a.store.mu.Lock()
	a.store.leaseAt = time.Now().Add(-25 * time.Second)
	a.store.mu.Unlock()
	if got := request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true); got.Code != 200 {
		t.Fatal(got.Body.String())
	}
	a.synthesize = func(context.Context, SpeechRequest, string) error {
		t.Fatal("TAKE Qt nao pode regenerar TTS")
		return nil
	}
	q := map[string]any{"nativeQt": true, "nativeOfficial": true, "expectedEntryId": entry.ID}
	if got := request(t, a, "POST", "/api/take", q, "", owner, true); got.Code != 200 {
		t.Fatalf("TAKE TTS valido: %d %s", got.Code, got.Body.String())
	}
	if len(a.store.state.Queue) != 0 {
		t.Fatal("TAKE TTS duplicou ou manteve a entrada consumida")
	}

	// No prepared speech: preserve the queue and NEVER synthesize on PLAY Qt.
	b, pending, _ := speechFixture(t)
	b.nativeShell = true
	toTake := queueSpeech(t, b, pending)
	b.store.mu.Lock()
	b.store.leaseAt = time.Now().Add(-25 * time.Second)
	b.store.mu.Unlock()
	request(t, b, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true)
	b.synthesize = func(context.Context, SpeechRequest, string) error {
		t.Fatal("TTS nao preparado disparou geracao automatica no PLAY Qt")
		return nil
	}
	q["expectedEntryId"] = toTake.ID
	if got := request(t, b, "POST", "/api/take", q, "", owner, true); got.Code != 409 || len(b.store.state.Queue) != 1 {
		t.Fatalf("TTS nao preparado nao foi preservado: %d %s", got.Code, got.Body.String())
	}
}
