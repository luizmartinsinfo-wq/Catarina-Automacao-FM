package main

import (
	"testing"
	"time"
)

func simulatedOfficialMixer() *mediaMixer {
	// No physical device and no browser. The same mixer callback is driven
	// with synthetic PCM as if WASAPI had requested output buffers.
	first := &mediaTrack{token: "tocando", name: "Faixa atual", kind: "music", sampleRate: 100, pcm16: make([]int16, 20*100*2)}
	return newMediaMixer(first, 0, 1)
}

func TestDetachedPCMTransitionsWithoutBrowserOrWindows(t *testing.T) {
	a, entry, track, health := detachedCommitFixture(t)
	mixer := simulatedOfficialMixer()
	decoded, err := prepareDetachedPCM(entry, track)
	if err != nil {
		t.Fatal(err)
	}
	if err = a.queueDetachedPCM(health, time.Now(), entry, track, decoded, mixer); err != nil {
		t.Fatal(err)
	}
	if len(a.store.state.Queue) != 1 || a.store.state.Queue[0].ID != "depois" {
		t.Fatal("transicao nao consumiu apenas a entrada correta")
	}
	if next := mixer.programProgress().NextEntry; next != entry.ID {
		t.Fatalf("motor nao recebeu o proximo PCM: %q", next)
	}
	format := pcmFormat{sampleRate: 100, channels: 2, bits: 16, validBits: 16, blockAlign: 4}
	buffer := make([]byte, 100*4)
	transitioned := false
	for step := 0; step < 25; step++ {
		if _, err := mixer.renderAudio(buffer, format); err != nil {
			t.Fatal(err)
		}
		if progress := mixer.programProgress(); progress.CurrentEntry == entry.ID {
			transitioned = true
			if progress.Transitions == 0 {
				t.Fatal("motor nao registrou a mudanca de faixa")
			}
			break
		}
	}
	if !transitioned {
		t.Fatal("callback PCM nao fez transicao independente da janela")
	}
}

func TestDetachedPCMRejectsReturnOfOperatorAndPause(t *testing.T) {
	tests := []struct {
		name   string
		change func(*App, *mediaMixer)
	}{
		{"controle da interface voltou", func(a *App, _ *mediaMixer) { a.store.leaseAt = time.Now() }},
		{"motor em pausa", func(_ *App, m *mediaMixer) { m.setPaused(true) }},
		{"mapa ativado", func(a *App, _ *mediaMixer) { a.store.state.Settings.MapPlanEnabled = true }},
	}
	for _, tt := range tests {
		t.Run(tt.name, func(t *testing.T) {
			a, entry, track, health := detachedCommitFixture(t)
			mixer := simulatedOfficialMixer()
			decoded, err := prepareDetachedPCM(entry, track)
			if err != nil {
				t.Fatal(err)
			}
			a.store.mu.Lock()
			tt.change(a, mixer)
			a.store.mu.Unlock()
			if err := a.queueDetachedPCM(health, time.Now(), entry, track, decoded, mixer); err == nil {
				t.Fatal("transicao insegura foi aceita")
			}
			if mixer.programProgress().NextEntry != "" || len(a.store.state.Queue) != 2 {
				t.Fatal("erro alterou o mixer ou consumiu a grade")
			}
		})
	}
}

func TestDetachedPCMRespectsScheduledCommercialBeforeMusic(t *testing.T) {
	a, _, _, _ := detachedCommitFixture(t)
	now := time.Now()
	due := now.Add(-time.Minute).Format(time.RFC3339)
	commercial := Entry{ID: "mapa-comercial", TrackID: a.store.state.Tracks[0].ID, ScheduledAt: due, BlockID: "intervalo", BlockKind: "commercial"}
	music := Entry{ID: "grade-musical", TrackID: a.store.state.Tracks[1].ID, ScheduledAt: due, BlockID: "musica", BlockKind: "music"}
	if err := a.store.update(func(st *State) error {
		st.Settings.MapPlanEnabled = true
		st.Settings.TextPlanEnabled = true
		st.Tracks[0].Kind = "commercial"
		st.Queue = []Entry{commercial, music}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	health := automationHealthResult{Mode: "sem_proximo_preparado", AudioPlaying: true,
		CurrentEntry: "tocando", RemainingSec: 20,
		NextCandidate:        nextAudioCandidate{EntryID: commercial.ID, TrackID: commercial.TrackID, Status: "arquivo_direto"},
		schedulerFingerprint: schedulerFingerprint(&a.store.state)}
	track := a.store.state.Tracks[0]
	decoded, err := prepareDetachedPCM(commercial, track)
	if err != nil {
		t.Fatal(err)
	}
	mixer := simulatedOfficialMixer()
	if err := a.queueDetachedPCM(health, now, commercial, track, decoded, mixer); err != nil {
		t.Fatal(err)
	}
	if len(a.store.state.Queue) != 1 || a.store.state.Queue[0].ID != music.ID || mixer.programProgress().NextEntry != commercial.ID {
		t.Fatal("MAPA nao permaneceu a frente da GRADE na transicao PCM")
	}
}
