package main

import (
	"path/filepath"
	"testing"
	"time"
)

func qtFolderPreparedFixture(t *testing.T) (*App, Entry, Track, automationHealthResult) {
	t.Helper()
	a, entry, track, health := detachedCommitFixture(t)
	folder := AudioFolder{ID: "qt-pasta-musical", Code: "MUSICAS", Name: "Musicas Qt",
		Path: filepath.Dir(track.Path), Kind: track.Kind}
	entry.TrackID = folderPrefix + folder.ID
	entry.SelectedTrackID = track.ID
	if err := a.store.update(func(st *State) error {
		st.AudioFolders = append(st.AudioFolders, folder)
		st.Queue[0] = entry
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	armQtContinuityForTest(a)
	health.Mode = "interface_ativa"
	health.NextCandidate = nextAudioCandidate{EntryID: entry.ID, TrackID: entry.TrackID,
		Status: "requer_resolucao_do_motor"}
	health.schedulerFingerprint = schedulerFingerprint(&a.store.state)
	return a, entry, track, health
}

func TestQtFolderSelectedAudioIsConsumedWithoutNewDraw(t *testing.T) {
	a, entry, track, health := qtFolderPreparedFixture(t)
	if !shouldQtEnqueueAt(health, &a.store.state, time.Now()) ||
		!a.canQtEnqueue(health, qtTestSession, time.Now()) {
		t.Fatal("pasta previamente sorteada nao foi aceita")
	}
	mixer := simulatedOfficialMixer()
	decoded, err := prepareDetachedPCM(entry, track)
	if err != nil {
		t.Fatal(err)
	}
	if err := a.queueQtPCM(health, time.Now(), qtTestSession, entry, track, decoded, mixer); err != nil {
		t.Fatalf("codigo de pasta nao foi reservado no WASAPI: %v", err)
	}
	if got := mixer.programProgress().NextEntry; got != entry.ID {
		t.Fatalf("PCM reservado errado: %q", got)
	}
	if len(a.store.state.Queue) != 1 || a.store.state.Queue[0].ID != "depois" {
		t.Fatalf("fila da pasta foi alterada indevidamente: %+v", a.store.state.Queue)
	}
	folder := a.store.state.AudioFolders[0]
	if folder.LastID != track.ID || len(folder.Used) != 1 || folder.Used[0] != track.ID {
		t.Fatal("sorteio da pasta nao atualizou historico da musica selecionada")
	}
}

func TestQtFolderRejectsSelectionChangedOrOutsideFolder(t *testing.T) {
	cases := []struct {
		name   string
		change func(*State)
	}{
		{"sorteio ausente", func(st *State) { st.Queue[0].SelectedTrackID = "" }},
		{"sorteio mudou", func(st *State) { st.Queue[0].SelectedTrackID = st.Tracks[1].ID }},
		{"pasta mudou", func(st *State) { st.AudioFolders[0].Path = filepath.Dir(st.AudioFolders[0].Path) }},
		{"categoria mudou", func(st *State) { st.AudioFolders[0].Kind = "commercial" }},
	}
	for _, tc := range cases {
		t.Run(tc.name, func(t *testing.T) {
			a, entry, track, health := qtFolderPreparedFixture(t)
			decoded, err := prepareDetachedPCM(entry, track)
			if err != nil {
				t.Fatal(err)
			}
			if err := a.store.update(func(st *State) error { tc.change(st); return nil }); err != nil {
				t.Fatal(err)
			}
			mixer := simulatedOfficialMixer()
			if err := a.queueQtPCM(health, time.Now(), qtTestSession, entry, track, decoded, mixer); err == nil {
				t.Fatal("pasta ou selecao alterada foi executada")
			}
			if len(a.store.state.Queue) != 2 || mixer.programProgress().NextEntry != "" {
				t.Fatal("falha de pasta consumiu a grade ou reservou audio")
			}
		})
	}
}

func TestQtShortVinhetaCanBePreparedInsideFiveSeconds(t *testing.T) {
	a, entry, track, health := detachedCommitFixture(t)
	armQtContinuityForTest(a)
	health.Mode = "interface_ativa"
	health.RemainingSec = 5
	mixer := newMediaMixer(&mediaTrack{token: "tocando", name: "Vinheta curta",
		kind: "jingle", sampleRate: 100, pcm16: make([]int16, 5*100*2)}, 0, 1)
	decoded, err := prepareDetachedPCM(entry, track)
	if err != nil {
		t.Fatal(err)
	}
	if err := a.queueQtPCM(health, time.Now(), qtTestSession, entry, track, decoded, mixer); err != nil {
		t.Fatalf("vinheta curta nao permitiu preparar proxima musica: %v", err)
	}
	if next := mixer.programProgress().NextEntry; next != entry.ID {
		t.Fatalf("vinheta curta preparou a entrada errada: %q", next)
	}
}
