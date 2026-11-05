package main

import (
	"context"
	"strings"
	"testing"
	"time"
)

func TestV108TextOnlyTTSOpensLiveReadingWithoutSynthesis(t *testing.T) {
	a, command, owner := speechFixture(t)
	called := false
	a.synthesize = func(context.Context, SpeechRequest, string) error { called = true; return nil }
	command.DeliveryMode = "text"
	command.Text = "Leitura especial para o locutor em {{data}}."
	if r := request(t, a, "POST", "/api/speech-command", map[string]any{"command": command}, "", owner, true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	entry := queueSpeech(t, a, command)
	if got := speechModeForState(&a.store.state, entry.TrackID); got != "text" {
		t.Fatalf("mode did not persist: %q", got)
	}
	r := request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
	if r.Code != 200 || called || !a.store.state.PauseHold || a.store.state.HoldEntry == nil || a.store.state.HoldEntry.ID != entry.ID {
		t.Fatalf("text must enter live reading without TTS: %d %s", r.Code, r.Body.String())
	}
	if a.store.state.HoldEntry.Speech == nil || !strings.Contains(a.store.state.HoldEntry.Speech.Text, "Leitura especial") {
		t.Fatal("prepared live reading text was not preserved")
	}
	if r := request(t, a, "POST", "/api/resume", map[string]any{}, "", owner, true); r.Code != 200 || a.store.state.PauseHold {
		t.Fatal("operator could not complete live reading", r.Code, r.Body.String())
	}
	if reopened, e := openStore(a.store.dir); e != nil || speechModeForState(&reopened.state, speechPrefix+command.ID) != "text" {
		t.Fatal("text-only mode did not survive reopening", e)
	}
}

func TestV108ManualTTSSkipsUnpreparedButPlaysPrepared(t *testing.T) {
	a, command, owner := speechFixture(t)
	called := 0
	a.synthesize = func(_ context.Context, req SpeechRequest, path string) error {
		called++
		return writeTone(path, .15, 450)
	}
	command.DeliveryMode = "manual"
	if r := request(t, a, "POST", "/api/speech-command", map[string]any{"command": command}, "", owner, true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	entry := queueSpeech(t, a, command)
	r := request(t, a, "POST", "/api/take", map[string]bool{"skipFailedSpeech": true}, "", owner, true)
	if r.Code != 200 || !strings.Contains(r.Body.String(), "skippedSpeech") || called != 0 || len(a.store.state.Queue) != 0 {
		t.Fatalf("automatic playout blocked by unprepared manual TTS: %d %s", r.Code, r.Body.String())
	}
	entry = queueSpeech(t, a, command)
	r = request(t, a, "POST", "/api/speech-command/prepare", map[string]string{"entryId": entry.ID}, "", owner, true)
	if r.Code != 200 || called != 1 {
		t.Fatalf("explicit generation failed: %d %s", r.Code, r.Body.String())
	}
	r = request(t, a, "POST", "/api/take", map[string]bool{"skipFailedSpeech": true}, "", owner, true)
	if r.Code != 200 || called != 1 || len(a.store.state.Queue) != 0 {
		t.Fatalf("manually prepared track did not play: %d %s", r.Code, r.Body.String())
	}
}

func TestV108SmartTextAndMusicAnnouncementBindSameSongAsChorus(t *testing.T) {
	a, owner, ref := smartFixture(t, "fresh")
	called := false
	a.synthesize = func(context.Context, SpeechRequest, string) error { called = true; return nil }
	if e := a.store.update(func(st *State) error {
		for i := range st.SmartScripts {
			if st.SmartScripts[i].ID == "pet" {
				st.SmartScripts[i].DeliveryMode = "text"
				st.SmartScripts[i].Text = "Você ouviu {{ultimas_musicas}}. A próxima música é {{proxima_musica}}."
			}
		}
		st.SpeechAutomation.DefaultPresetID = ""
		st.Queue = []Entry{{ID: "drop", TrackID: ref}, {ID: "refrain", TrackID: "@REFRAO"}, {ID: "song", TrackID: "@MUSICA"}}
		return nil
	}); e != nil {
		t.Fatal(e)
	}
	tk, prepared, e := a.prepareSmartEntry(context.Background(), "drop", time.Now())
	if e != nil || called || tk.Kind != "reading" || prepared == nil {
		t.Fatalf("smart text generated voice or failed: %+v %v", tk, e)
	}
	selectedID := a.store.state.Queue[2].SelectedTrackID
	if selectedID == "" {
		t.Fatal("dynamic @MUSICA was not bound before announcement")
	}
	selected, ok := a.store.trackLocked(selectedID)
	if !ok || !strings.Contains(prepared.Text, selected.Title) || !strings.Contains(prepared.Text, selected.Artist) {
		t.Fatalf("announced song differs from reserved MP3: %q %+v", prepared.Text, selected)
	}
	// @REFRAO must inherit the exact MP3 selected for the full song.
	if e := a.store.update(func(st *State) error { st.Queue = st.Queue[1:]; return nil }); e != nil {
		t.Fatal(e)
	}
	preview, e := a.store.nextChorusMusic(&a.store.state)
	if e != nil || preview.ID != selectedID {
		t.Fatalf("chorus changed the announced song: %+v %v", preview, e)
	}
	if r := request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "trackIds": []string{ref}}, "", owner, true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
}

func TestV108SpeechTemplateMusicContextInvalidatesReorder(t *testing.T) {
	a, command, _ := speechFixture(t)
	command.Text = "Em seguida: {{proxima_musica}}."
	command.DeliveryMode = "text"
	if err := a.store.update(func(st *State) error {
		st.SpeechCommands[speechIndex(st, speechPrefix+command.ID)] = command
		st.Queue = []Entry{{ID: "tts", TrackID: speechPrefix + command.ID}, {ID: "one", TrackID: st.Tracks[0].ID}}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	first, prepared, err := a.prepareSpeechEntry(context.Background(), "tts", time.Now())
	if err != nil || first.Kind != "reading" || prepared.ContextSignature == "" || !strings.Contains(prepared.Text, a.store.state.Tracks[0].Title) {
		t.Fatalf("wrong next song: %+v %+v %v", first, prepared, err)
	}
	if err := a.store.update(func(st *State) error { st.Queue[1].TrackID = st.Tracks[2].ID; return nil }); err != nil {
		t.Fatal(err)
	}
	if _, ready := preparedSpeechTrack(&a.store.state, a.store.state.Queue[0], time.Now(), time.Now()); ready {
		t.Fatal("stale announcement remained available after music reordering")
	}
	second, replacement, err := a.prepareSpeechEntry(context.Background(), "tts", time.Now())
	if err != nil || second.Kind != "reading" || !strings.Contains(replacement.Text, a.store.state.Tracks[2].Title) || replacement.ContextSignature == prepared.ContextSignature {
		t.Fatalf("reordered song not announced: %+v %v", replacement, err)
	}
}

func TestV108ReusableDropNeverReusesWrongMusicalAnnouncement(t *testing.T) {
	a, _, ref := smartFixture(t, "reuse")
	calls := 0
	a.synthesize = func(_ context.Context, _ SpeechRequest, path string) error {
		calls++
		return writeTone(path, .1, 440)
	}
	if err := a.store.update(func(st *State) error {
		for i := range st.SmartScripts {
			if st.SmartScripts[i].ID == "pet" {
				st.SmartScripts[i].Text = "Agora vem {{proxima_musica}}."
			}
		}
		st.Queue = []Entry{{ID: "drop", TrackID: ref}, {ID: "song", TrackID: st.Tracks[0].ID}}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	first, _, err := a.prepareSmartEntry(context.Background(), "drop", time.Now())
	if err != nil || calls != 1 || first.Speech == nil {
		t.Fatalf("first announcement: %+v %v", first, err)
	}
	if err := a.store.update(func(st *State) error { st.Queue[1].TrackID = st.Tracks[2].ID; return nil }); err != nil {
		t.Fatal(err)
	}
	second, _, err := a.prepareSmartEntry(context.Background(), "drop", time.Now())
	if err != nil || calls != 2 || second.Speech == nil || second.ID == first.ID || !strings.Contains(second.Speech.Text, a.store.state.Tracks[2].Title) {
		t.Fatalf("reused stale musical announcement: %+v %v (syntheses=%d)", second, err, calls)
	}
}
