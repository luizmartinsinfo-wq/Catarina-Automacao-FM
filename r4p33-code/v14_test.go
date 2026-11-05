package main

import (
	"bytes"
	"context"
	"encoding/json"
	"errors"
	"os"
	"path/filepath"
	"reflect"
	"strings"
	"testing"
	"time"
)

func mp3Fixture() []byte { return append([]byte{0xff, 0xfb, 0x90, 0x64}, make([]byte, 800)...) }
func saveClockForTest(t *testing.T, a *App, c ClockConfig) {
	t.Helper()
	r := request(t, a, "POST", "/api/clock-settings", c, "", "", true)
	if r.Code != 200 {
		t.Fatal(r.Body.String())
	}
}
func clockOwner(t *testing.T, a *App) string {
	t.Helper()
	owner := "clock-owner-123456789"
	request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true)
	return owner
}

func TestClockBankMatchesExactPaddedMinuteIncludingMidnightAndCase(t *testing.T) {
	a, _ := testApp(t)
	dir := t.TempDir()
	audio := mp3Fixture()
	for _, name := range []string{"0000.mp3", "0001.MP3", "2359.mp3", "2400.mp3", "17-45.mp3", "hora.mp3", "0002.wav"} {
		os.WriteFile(filepath.Join(dir, name), audio, 0600)
	}
	os.Mkdir(filepath.Join(dir, "0003.mp3"), 0700)
	saveClockForTest(t, a, ClockConfig{Source: "files", Folder: dir})
	for _, tc := range []struct {
		h, m int
		name string
	}{{0, 0, "0000.mp3"}, {0, 1, "0001.MP3"}, {23, 59, "2359.mp3"}} {
		at := time.Date(2026, 10, 24, tc.h, tc.m, 4, 0, time.Local)
		result, e := a.clockMedia(context.Background(), func() time.Time { return at })
		if e != nil || result.MIME != "audio/mpeg" || !bytes.Equal(result.Audio, audio) || result.Minute != at.Unix()/60 || !strings.Contains(strings.ToLower(result.Track.Artist), strings.ToLower(tc.name)) {
			t.Fatal("wrong minute file", tc, result, e)
		}
		after, _ := os.ReadFile(filepath.Join(dir, tc.name))
		if !bytes.Equal(audio, after) {
			t.Fatal("bank original changed")
		}
	}
	report, _, e := clockBankFiles(dir, time.Date(2026, 10, 24, 0, 0, 0, 0, time.Local))
	if e != nil || report.Count != 3 || !report.CurrentAvailable {
		t.Fatal("invalid names counted", report, e)
	}
}
func TestClockBankMissingOrInvalidMinuteCannotUseAnotherFileOrTTS(t *testing.T) {
	a, _ := testApp(t)
	dir := t.TempDir()
	os.WriteFile(filepath.Join(dir, "0000.mp3"), mp3Fixture(), 0600)
	saveClockForTest(t, a, ClockConfig{Source: "files", Folder: dir})
	calls := 0
	a.synthesize = func(context.Context, SpeechRequest, string) error { calls++; return nil }
	at := time.Date(2026, 10, 24, 8, 15, 0, 0, time.Local)
	if _, e := a.clockMedia(context.Background(), func() time.Time { return at }); e == nil || !strings.Contains(e.Error(), "0815.mp3") {
		t.Fatal("missing clock minute silently replaced", e)
	}
	os.WriteFile(filepath.Join(dir, "0815.mp3"), []byte("not an MP3"), 0600)
	if _, e := a.clockMedia(context.Background(), func() time.Time { return at }); e == nil {
		t.Fatal("corrupt MP3 accepted")
	}
	if calls != 0 {
		t.Fatal("bank invoked a voice provider")
	}
	if validClockAudio([]byte("ID3"), "audio/mpeg") {
		t.Fatal("truncated MP3 accepted")
	}
}
func TestClockSavedTTSPresetUsesVoiceInstructionSpeedAndCache(t *testing.T) {
	a, _, _ := speechFixture(t)
	saveClockForTest(t, a, ClockConfig{Source: "tts", PresetID: "puck"})
	at := time.Date(2026, 10, 24, 8, 15, 0, 0, time.Local)
	calls := 0
	a.synthesize = func(ctx context.Context, q SpeechRequest, path string) error {
		calls++
		if q.Provider != "google" || q.Voice != "Puck" || q.Instruction != "Locução calma." || q.Speed != .8 || q.Text != "Agora são 8 horas e 15 minutos." {
			t.Error("saved voice settings not respected", q)
		}
		return writeTone(path, .2, 220)
	}
	for i := 0; i < 2; i++ {
		result, e := a.clockMedia(context.Background(), func() time.Time { return at })
		if e != nil || result.Track.Speech.Voice != "Puck" || result.Track.Speech.PresetID != "puck" {
			t.Fatal(result, e)
		}
	}
	if calls != 1 {
		t.Fatal("same voice/minute charged twice")
	}
	r := request(t, a, "POST", "/api/tts-preset", map[string]any{"preset": TTSPreset{ID: "puck"}, "remove": true}, "", "", true)
	if r.Code != 400 {
		t.Fatal("HC preset could be removed")
	}
}
func TestClockTTSFollowsHourlyVoiceAndRegeneratesWhenMinuteChanges(t *testing.T) {
	a, _, _ := speechFixture(t)
	a.store.update(func(st *State) error {
		st.SpeechAutomation.Rules = []SpeechVoiceRule{{ID: "night", Name: "Noite", From: "22:00", Until: "06:00", Days: []int{5}, PresetID: "puck"}}
		return nil
	})
	saveClockForTest(t, a, ClockConfig{Source: "tts"})
	at := time.Date(2026, 10, 23, 23, 59, 58, 0, time.Local)
	calls := 0
	a.synthesize = func(ctx context.Context, q SpeechRequest, path string) error {
		calls++
		if q.Voice != "Puck" {
			t.Error("overnight voice ignored")
		}
		if calls == 1 {
			at = at.Add(time.Minute)
		}
		return writeTone(path, .2, 220)
	}
	result, e := a.clockMedia(context.Background(), func() time.Time { return at })
	if e != nil || calls != 2 || result.Minute != at.Unix()/60 || !strings.Contains(result.Track.Speech.Text, "meia-noite") {
		t.Fatal("HC read the previous minute", result, e, calls)
	}
}
func TestClockTakeFailureKeepsCommandAndCrossfadeOrPauseDoesNotGenerate(t *testing.T) {
	a, _, owner := speechFixture(t)
	saveClockForTest(t, a, ClockConfig{Source: "tts", PresetID: "kore"})
	request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "trackIds": []string{"@HC"}}, "", "", true)
	entry := a.store.state.Queue[0]
	calls := 0
	a.synthesize = func(context.Context, SpeechRequest, string) error { calls++; return errors.New("TTS indisponível") }
	r := request(t, a, "POST", "/api/take", map[string]bool{"onlyMusic": true}, "", owner, true)
	if r.Code != 409 || calls != 0 {
		t.Fatal("crossfade started HC generation")
	}
	a.store.update(func(st *State) error { st.PauseHold = true; return nil })
	r = request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
	if r.Code != 409 || calls != 0 {
		t.Fatal("PAUSA was bypassed")
	}
	a.store.update(func(st *State) error { st.PauseHold = false; return nil })
	r = request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
	if r.Code != 409 || calls != 1 || len(a.store.state.Queue) != 1 || a.store.state.Queue[0].ID != entry.ID {
		t.Fatal("failed HC consumed command", r.Body.String())
	}
}
func TestClockTakeReturnsPreparedMP3AndPreservesSourceAfterRestart(t *testing.T) {
	a, _ := testApp(t)
	owner := clockOwner(t, a)
	dir := t.TempDir()
	os.WriteFile(filepath.Join(dir, time.Now().Format("1504")+".mp3"), mp3Fixture(), 0600)
	saveClockForTest(t, a, ClockConfig{Source: "files", Folder: dir})
	request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "trackIds": []string{"@HC", "@PAUSA"}}, "", "", true)
	r := request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
	var result struct {
		Track Track
		Clock *ClockMedia
	}
	json.Unmarshal(r.Body.Bytes(), &result)
	if r.Code != 200 || result.Track.ID != "@HC" || result.Clock == nil || result.Clock.MIME != "audio/mpeg" || len(a.store.state.Queue) != 1 {
		t.Fatal(r.Body.String())
	}
	again, e := openStore(a.store.dir)
	if e != nil || again.state.Settings.ClockSource != "files" || again.state.Settings.ClockFolder != dir {
		t.Fatal("clock bank settings lost", e)
	}
}
func TestClockSettingsValidationAndBankCheckDoNotChangeOtherSettings(t *testing.T) {
	a, _, _ := speechFixture(t)
	before := a.store.state.Settings
	for _, cfg := range []ClockConfig{{Source: "wrong"}, {Source: "files"}, {Source: "files", Folder: "relative"}, {Source: "tts", PresetID: "absent"}} {
		r := request(t, a, "POST", "/api/clock-settings", cfg, "", "", true)
		if r.Code != 400 || !reflect.DeepEqual(before, a.store.state.Settings) {
			t.Fatal("invalid HC modified settings", r.Body.String())
		}
	}
	saveClockForTest(t, a, ClockConfig{Source: "tts", PresetID: "kore"})
	if a.store.state.Settings.Master != before.Master || a.store.state.Settings.OfficialDevice != before.OfficialDevice {
		t.Fatal("clock changed routing/volume")
	}
	if r := request(t, a, "POST", "/api/clock-bank/check", map[string]string{"path": t.TempDir()}, "", "", true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
}
func TestClockPriorityBlockInsertedDuringSynthesisIsNotConsumed(t *testing.T) {
	a, _, owner := speechFixture(t)
	saveClockForTest(t, a, ClockConfig{Source: "tts", PresetID: "kore"})
	request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "trackIds": []string{"@HC"}}, "", "", true)
	a.synthesize = func(ctx context.Context, q SpeechRequest, path string) error {
		a.store.update(func(st *State) error {
			st.Queue = append([]Entry{{ID: "priority", TrackID: "@PAUSA"}}, st.Queue...)
			return nil
		})
		return writeTone(path, .2, 220)
	}
	r := request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
	if r.Code != 409 || a.store.state.Queue[0].ID != "priority" || len(a.store.state.Queue) != 2 || a.store.state.PauseHold {
		t.Fatal("priority block lost during HC", r.Body.String())
	}
}
func TestQueueInsertAfterSelectedIdentityKeepsMultipleAudiosInOrder(t *testing.T) {
	a, tr := testApp(t)
	request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "trackIds": []string{tr[0].ID, tr[0].ID, tr[1].ID}}, "", "", true)
	original := append([]Entry{}, a.store.state.Queue...)
	r := request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "afterId": original[1].ID, "trackIds": []string{"@HC", "@PAUSA", tr[2].ID}}, "", "", true)
	if r.Code != 200 || len(a.store.state.Queue) != 6 || a.store.state.Queue[1].ID != original[1].ID || a.store.state.Queue[2].TrackID != "@HC" || a.store.state.Queue[3].TrackID != "@PAUSA" || a.store.state.Queue[4].TrackID != tr[2].ID || a.store.state.Queue[5].ID != original[2].ID {
		t.Fatal("selection used track instead of entry identity", r.Body.String())
	}
	var out struct{ Entries []Entry }
	json.Unmarshal(r.Body.Bytes(), &out)
	if len(out.Entries) != 3 || out.Entries[2].ID != a.store.state.Queue[4].ID {
		t.Fatal("new entry IDs missing")
	}
}
func TestQueueStaleSelectionAndConflictingAnchorsNeverAppendElsewhere(t *testing.T) {
	a, tr := testApp(t)
	request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "trackIds": []string{tr[0].ID}}, "", "", true)
	before, _ := json.Marshal(a.store.state)
	for _, tc := range []struct {
		body   map[string]any
		status int
	}{{map[string]any{"afterId": "already-played"}, 409}, {map[string]any{"afterId": a.store.state.Queue[0].ID, "beforeId": a.store.state.Queue[0].ID}, 400}, {map[string]any{"afterPlaybackId": "no-longer-playing"}, 409}} {
		tc.body["action"] = "add"
		tc.body["trackIds"] = []string{"@HC"}
		r := request(t, a, "POST", "/api/queue", tc.body, "", "", true)
		after, _ := json.Marshal(a.store.state)
		if r.Code != tc.status || string(after) != string(before) {
			t.Fatal("stale selection fell back to queue end", r.Body.String())
		}
	}
}
func TestQueueCurrentPlaybackAnchorInsertsNextAndRejectsFadingOrEnded(t *testing.T) {
	a, tr := testApp(t)
	a.store.update(func(st *State) error {
		st.Queue = []Entry{{ID: "pending", TrackID: tr[0].ID}}
		st.ActivePlaybacks["old"] = PlaybackRecord{EntryID: "old", StartedAt: time.Now().Add(-time.Minute).Format(time.RFC3339Nano)}
		st.ActivePlaybacks["current"] = PlaybackRecord{EntryID: "current", StartedAt: time.Now().Format(time.RFC3339Nano)}
		return nil
	})
	r := request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "afterPlaybackId": "current", "trackIds": []string{"@HC"}}, "", "", true)
	if r.Code != 200 || a.store.state.Queue[0].TrackID != "@HC" || a.store.state.Queue[1].ID != "pending" {
		t.Fatal(r.Body.String())
	}
	r = request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "afterPlaybackId": "old", "trackIds": []string{"@HC"}}, "", "", true)
	if r.Code != 409 {
		t.Fatal("fading playback accepted as current")
	}
}
func TestQueueTemplateAndRandomFolderHonorSelectedPosition(t *testing.T) {
	a, p, _ := folderFixture(t)
	request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "trackIds": []string{"@HC", "@PAUSA"}}, "", "", true)
	anchor := a.store.state.Queue[0].ID
	r := request(t, a, "POST", "/api/files/random", map[string]any{"ref": folderPrefix + p.ID, "afterId": anchor}, "", "", true)
	if r.Code != 200 || a.store.state.Queue[1].PoolRef != folderPrefix+p.ID || a.store.state.Queue[2].TrackID != "@PAUSA" {
		t.Fatal("folder ignored selection", r.Body.String())
	}
	template := saveProgramForTest(t, a, ProgramTemplate{Name: "Depois da seleção", TrackIDs: []string{"@MUSICA", "@VINHETA"}})
	r = request(t, a, "POST", "/api/program-template", map[string]any{"action": "load", "id": template.ID, "afterId": anchor}, "", "", true)
	if r.Code != 200 || a.store.state.Queue[1].TrackID != "@MUSICA" || a.store.state.Queue[2].TrackID != "@VINHETA" || a.store.state.Queue[1].BlockID != a.store.state.Queue[2].BlockID {
		t.Fatal("program ignored selection", r.Body.String())
	}
}
func TestClockNewRoutesRequireSessionAndClockAudioRequiresLease(t *testing.T) {
	a, _ := testApp(t)
	for _, url := range []string{"/api/clock-settings", "/api/clock-bank/check"} {
		r := request(t, a, "POST", url, map[string]string{}, "", "", false)
		if r.Code != 401 {
			t.Fatal("unauthenticated clock route", url)
		}
	}
	r := request(t, a, "POST", "/api/clock", map[string]string{}, "", "wrong-owner", true)
	if r.Code != 409 {
		t.Fatal("unleased clock audio")
	}
}
