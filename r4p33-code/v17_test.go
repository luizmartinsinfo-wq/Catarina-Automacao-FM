package main

import (
	"context"
	"encoding/json"
	"errors"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

func smartFixture(t *testing.T, policy string) (*App, string, string) {
	t.Helper()
	a, _, owner := speechFixture(t)
	script := SmartScript{ID: "pet", Code: "DROP_PET", Name: "Minuto Pet", Mode: "template", Policy: policy, Text: "Catarina FM. O Minuto Pet traz dicas para os animais.", PresetID: "kore"}
	if e := a.store.update(func(st *State) error { st.SmartScripts = append(st.SmartScripts, script); return nil }); e != nil {
		t.Fatal(e)
	}
	return a, owner, smartPrefix + "pet"
}

func TestV17CommandFreshReusesOnlyWithinSameEntry(t *testing.T) {
	a, owner, ref := smartFixture(t, "fresh")
	calls := 0
	a.synthesize = func(ctx context.Context, q SpeechRequest, path string) error {
		calls++
		return writeTone(path, .2, 440)
	}
	first := request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "trackIds": []string{ref}}, "", owner, true)
	if first.Code != 200 {
		t.Fatal(first.Body.String())
	}
	entry := a.store.state.Queue[0]
	for i := 0; i < 2; i++ {
		r := request(t, a, "POST", "/api/speech-command/prepare", map[string]string{"entryId": entry.ID}, "", owner, true)
		if r.Code != 200 {
			t.Fatal(r.Body.String())
		}
	}
	if calls != 1 {
		t.Fatal("same entry synthesized twice")
	}
	a.store.mu.Lock()
	prepared, ok := smartPreparedTrack(&a.store.state, a.store.state.Queue[0], time.Now())
	a.store.mu.Unlock()
	if !ok || prepared.Speech.CommandCode != "DROP_PET" {
		t.Fatal("prepared command metadata missing")
	}
	r := request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
	if r.Code != 200 || len(a.store.state.Queue) != 0 {
		t.Fatal("command did not play", r.Body.String())
	}
	request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "trackIds": []string{ref}}, "", owner, true)
	r = request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
	if r.Code != 200 || calls != 2 {
		t.Fatal("fresh command did not regenerate on next execution", r.Body.String())
	}
}

func TestV17CommandReuseCacheSurvivesReopenAndVoiceEdit(t *testing.T) {
	a, owner, ref := smartFixture(t, "reuse")
	calls := 0
	a.synthesize = func(ctx context.Context, q SpeechRequest, path string) error {
		calls++
		return writeTone(path, .2, 330)
	}
	for i := 0; i < 2; i++ {
		r := request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "trackIds": []string{ref}}, "", owner, true)
		if r.Code != 200 {
			t.Fatal(r.Body.String())
		}
		r = request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
		if r.Code != 200 {
			t.Fatal(r.Body.String())
		}
	}
	if calls != 1 {
		t.Fatalf("reuse policy synthesized %d times", calls)
	}
	reopened, e := openStore(a.store.dir)
	if e != nil {
		t.Fatal(e)
	}
	script, _ := findSmartScript(&reopened.state, "pet")
	if script.CachedTrackID == "" {
		t.Fatal("reuse cache was not persisted")
	}
	b := &App{store: reopened}
	b.synthesize = func(ctx context.Context, q SpeechRequest, path string) error {
		calls++
		return writeTone(path, .2, 300)
	}
	if e := b.store.update(func(st *State) error {
		st.Queue = append(st.Queue, Entry{ID: "after-restart", TrackID: ref})
		return nil
	}); e != nil {
		t.Fatal(e)
	}
	if _, _, e := b.prepareSmartEntry(context.Background(), "after-restart", time.Now()); e != nil || calls != 1 {
		t.Fatal("reopened installation did not reuse cached audio", e)
	}
	if e := b.store.update(func(st *State) error {
		st.Queue = []Entry{{ID: "new-voice", TrackID: ref}}
		st.TTSPresets[0].Voice = "Zephyr"
		return nil
	}); e != nil {
		t.Fatal(e)
	}
	if _, _, e := b.prepareSmartEntry(context.Background(), "new-voice", time.Now()); e != nil || calls != 2 {
		t.Fatal("voice edit did not invalidate reused audio", e)
	}
}

func TestV17CommandFailureKeepsQueueAndBlocksOnlyMusic(t *testing.T) {
	a, owner, ref := smartFixture(t, "fresh")
	request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "trackIds": []string{ref}}, "", owner, true)
	calls := 0
	a.synthesize = func(ctx context.Context, q SpeechRequest, path string) error {
		calls++
		return errors.New("TTS indisponível")
	}
	r := request(t, a, "POST", "/api/take", map[string]bool{"onlyMusic": true}, "", owner, true)
	if r.Code != 409 || calls != 0 {
		t.Fatal("command cut the currently playing music")
	}
	r = request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
	if r.Code != 409 || calls != 1 || len(a.store.state.Queue) != 1 {
		t.Fatal("failed drop consumed or lost queue", r.Body.String())
	}
	a.synthesize = func(ctx context.Context, q SpeechRequest, path string) error { return writeTone(path, .2, 250) }
	r = request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
	if r.Code != 200 {
		t.Fatal("cannot retry after synthesis failure", r.Body.String())
	}
}

func TestV17CommandCanBeScheduledAndUsedInTXT(t *testing.T) {
	a, owner, ref := smartFixture(t, "reuse")
	if !entryExists(&a.store.state, ref) || referenceBlockKind(&a.store.state, []string{ref}) != "speech" {
		t.Fatal("smart reference not recognized")
	}
	r := request(t, a, "POST", "/api/schedule", map[string]any{"schedule": Schedule{Name: "Pet na tarde", At: "15:00", Days: []int{1, 2, 3, 4, 5}, TrackIDs: []string{ref}, Enabled: true}}, "", owner, true)
	if r.Code != 200 {
		t.Fatal("schedule rejected smart command", r.Body.String())
	}
	tracks := planTracks(&a.store.state)
	plans, e := parseTextPlan("15:00 DROP_PET", "grade.txt", tracks, []int{1})
	if e != nil || len(plans) != 1 || len(plans[0].TrackIDs) != 1 || plans[0].TrackIDs[0] != ref {
		t.Fatal("TXT did not resolve smart code", e)
	}
}

func TestV17AutomaticModeQueuesCommandWithoutImmediateSynthesis(t *testing.T) {
	a, owner, ref := smartFixture(t, "reuse")
	music := ""
	for _, track := range a.store.state.Tracks {
		if track.Kind == "music" {
			music = track.ID
			break
		}
	}
	if music == "" {
		t.Fatal("test fixture needs a music file")
	}
	if e := a.store.update(func(st *State) error {
		st.Queue = []Entry{{ID: "next-music", TrackID: music}}
		st.SmartAuto = SmartAuto{Enabled: true, Interval: 1, ScriptID: "pet", Pending: true}
		return nil
	}); e != nil {
		t.Fatal(e)
	}
	calls := 0
	a.synthesize = func(ctx context.Context, q SpeechRequest, path string) error {
		calls++
		return writeTone(path, .2, 450)
	}
	r := request(t, a, "POST", "/api/smart/auto", map[string]any{}, "", owner, true)
	if r.Code != 200 || a.store.state.Queue[0].TrackID != ref || calls != 0 {
		t.Fatal("automatic mode should only enqueue the command", r.Body.String())
	}
	r = request(t, a, "POST", "/api/smart/auto", map[string]any{}, "", owner, true)
	var out struct {
		Inserted bool `json:"inserted"`
	}
	if e := json.Unmarshal(r.Body.Bytes(), &out); e != nil || out.Inserted {
		t.Fatal("automatic command inserted twice")
	}
	r = request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
	if r.Code != 200 || calls != 1 {
		t.Fatal("automatic command did not prepare its TTS", r.Body.String())
	}
	if a.store.state.Queue[0].TrackID != music {
		t.Fatal("music sequence changed")
	}
}

func TestV17SlowSmartGenerationDoesNotReinsertRemovedCommand(t *testing.T) {
	a, owner, ref := smartFixture(t, "fresh")
	request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "trackIds": []string{ref}}, "", owner, true)
	entryID := a.store.state.Queue[0].ID
	started, release := make(chan struct{}), make(chan struct{})
	a.synthesize = func(ctx context.Context, q SpeechRequest, path string) error {
		close(started)
		<-release
		return writeTone(path, .2, 500)
	}
	result := make(chan error, 1)
	go func() { _, _, err := a.prepareSmartEntry(context.Background(), entryID, time.Now()); result <- err }()
	<-started
	finished := make(chan error, 1)
	go func() { finished <- a.store.update(func(st *State) error { st.Queue = []Entry{}; return nil }) }()
	select {
	case err := <-finished:
		if err != nil {
			t.Fatal(err)
		}
	case <-time.After(2 * time.Second):
		t.Fatal("generation held the queue lock")
	}
	close(release)
	if err := <-result; err == nil {
		t.Fatal("removed command was prepared anyway")
	}
	if len(a.store.state.Queue) != 0 {
		t.Fatal("removed command returned to queue")
	}
}

func TestV17OldScriptsReceiveUniqueCodesAndFreshPolicy(t *testing.T) {
	s, e := openStore(t.TempDir())
	if e != nil {
		t.Fatal(e)
	}
	if e = s.update(func(st *State) error {
		st.SmartScripts = append(st.SmartScripts, SmartScript{ID: "old", Code: "DROP_CURIOSIDADES", Policy: "fresh", Name: "Curiosidades", Mode: "template", Text: "Um fato."})
		return nil
	}); e != nil {
		t.Fatal(e)
	}
	path := filepath.Join(s.dir, "cadastro.json")
	raw, e := os.ReadFile(path)
	if e != nil {
		t.Fatal(e)
	}
	var cfg map[string]json.RawMessage
	if e = json.Unmarshal(raw, &cfg); e != nil {
		t.Fatal(e)
	}
	var scripts []SmartScript
	if e = json.Unmarshal(cfg["smartScripts"], &scripts); e != nil {
		t.Fatal(e)
	}
	for i := range scripts {
		scripts[i].Code = ""
		scripts[i].Policy = ""
	}
	cfg["smartScripts"], _ = json.Marshal(scripts)
	output, _ := json.Marshal(cfg)
	if e = os.WriteFile(path, output, 0600); e != nil {
		t.Fatal(e)
	}
	reopened, e := openStore(s.dir)
	if e != nil {
		t.Fatal(e)
	}
	used := map[string]bool{}
	for _, script := range reopened.state.SmartScripts {
		if script.Policy != "fresh" || !strings.HasPrefix(script.Code, "DROP_") || used[script.Code] {
			t.Fatal("invalid migration", script)
		}
		used[script.Code] = true
	}
}
