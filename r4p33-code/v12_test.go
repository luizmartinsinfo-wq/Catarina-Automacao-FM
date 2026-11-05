package main

import (
	"context"
	"encoding/json"
	"errors"
	"fmt"
	"net"
	"net/http"
	"os"
	"path/filepath"
	"reflect"
	"strings"
	"sync"
	"sync/atomic"
	"testing"
	"time"
)

func speechFixture(t *testing.T) (*App, SpeechCommand, string) {
	t.Helper()
	a, _ := testApp(t)
	owner := "speech-owner-123456789"
	request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true)
	err := a.store.update(func(st *State) error {
		st.TTSPresets = []TTSPreset{{ID: "kore", Name: "Kore · Catarina", Provider: "google", Voice: "Kore", Instruction: "Fale em português brasileiro.", Speed: 1}, {ID: "puck", Name: "Puck · noite", Provider: "google", Voice: "Puck", Instruction: "Locução calma.", Speed: .8}}
		st.SpeechAutomation.DefaultPresetID = "kore"
		return nil
	})
	if err != nil {
		t.Fatal(err)
	}
	c := SpeechCommand{Code: "ABERTURA_IA", Name: "Abertura Catarina", Type: "texto", Text: "Você está na Rádio Catarina FM.", MaxAgeHours: 24}
	r := request(t, a, "POST", "/api/speech-command", map[string]any{"command": c}, "", "", true)
	if r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	json.Unmarshal(r.Body.Bytes(), &c)
	a.synthesize = func(ctx context.Context, q SpeechRequest, path string) error { return writeTone(path, .3, 400) }
	return a, c, owner
}
func queueSpeech(t *testing.T, a *App, c SpeechCommand) Entry {
	t.Helper()
	r := request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "trackIds": []string{speechPrefix + c.ID}}, "", "", true)
	if r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	return a.store.state.Queue[len(a.store.state.Queue)-1]
}

func TestSpeechCommandsMigrationKeepsUserCodesAndExplicitEmptyList(t *testing.T) {
	a, _ := testApp(t)
	a.store.update(func(st *State) error {
		st.SpeechCommands = []SpeechCommand{}
		st.Tracks[0].Code = "TTS_HORA"
		return nil
	})
	b, _ := os.ReadFile(filepath.Join(a.store.dir, "cadastro.json"))
	var raw map[string]json.RawMessage
	json.Unmarshal(b, &raw)
	delete(raw, "speechCommands")
	delete(raw, "speechAutomation")
	b, _ = json.Marshal(raw)
	os.WriteFile(filepath.Join(a.store.dir, "cadastro.json"), b, 0600)
	s, e := openStore(a.store.dir)
	if e != nil || len(s.state.SpeechCommands) != 3 || s.state.SpeechCommands[0].Code != "TTS_HORA_2" || s.state.Tracks[0].Code != "TTS_HORA" {
		t.Fatal("migration lost a code", e)
	}
	s.update(func(st *State) error { st.SpeechCommands = []SpeechCommand{}; return nil })
	s, e = openStore(s.dir)
	if e != nil || len(s.state.SpeechCommands) != 0 {
		t.Fatal("deleted commands resurrected", e)
	}
}
func TestSpeechCodesShareNamespaceAndInvalidEditsAreAtomic(t *testing.T) {
	a, c, _ := speechFixture(t)
	before, _ := json.Marshal(a.store.state)
	for _, edit := range []SpeechCommand{func() SpeechCommand { x := c; x.Code = a.store.state.Tracks[0].Code; return x }(), func() SpeechCommand { x := c; x.Text = "{{temperatura_falsa}}"; return x }(), func() SpeechCommand { x := c; x.Code = "PAUSA"; return x }(), func() SpeechCommand { x := c; x.PresetID = "missing"; return x }()} {
		r := request(t, a, "POST", "/api/speech-command", map[string]any{"command": edit}, "", "", true)
		after, _ := json.Marshal(a.store.state)
		if r.Code != 400 || string(before) != string(after) {
			t.Fatal("invalid command changed state", r.Body.String())
		}
	}
	if entryExists(&a.store.state, "@TTS:missing") {
		t.Fatal("nonexistent command accepted")
	}
}
func TestSpeechTimetableOvernightBoundariesWeekdaysAndFixedOverride(t *testing.T) {
	a, c, _ := speechFixture(t)
	cfg := SpeechAutomation{DefaultPresetID: "kore", Rules: []SpeechVoiceRule{{ID: "night", Name: "Sexta à noite", From: "22:00", Until: "06:00", Days: []int{5}, PresetID: "puck"}}}
	if e := validateSpeechAutomation(&a.store.state, cfg); e != nil {
		t.Fatal(e)
	}
	a.store.state.SpeechAutomation = cfg
	for _, tc := range []struct {
		day, h, m int
		voice     string
	}{{23, 21, 59, "Kore"}, {23, 22, 0, "Puck"}, {24, 5, 59, "Puck"}, {24, 6, 0, "Kore"}, {24, 22, 0, "Kore"}} {
		_, p, _, e := speechSelection(&a.store.state, speechPrefix+c.ID, time.Date(2026, 10, tc.day, tc.h, tc.m, 0, 0, time.Local))
		if e != nil || p.Voice != tc.voice {
			t.Fatalf("wrong voice at %+v: %s %v", tc, p.Voice, e)
		}
	}
	a.store.state.SpeechCommands[speechIndex(&a.store.state, speechPrefix+c.ID)].PresetID = "kore"
	_, p, _, _ := speechSelection(&a.store.state, speechPrefix+c.ID, time.Date(2026, 10, 23, 23, 0, 0, 0, time.Local))
	if p.Voice != "Kore" {
		t.Fatal("fixed voice did not override timetable")
	}
	cfg.Rules = append(cfg.Rules, SpeechVoiceRule{ID: "other", Name: "Sábado cedo", From: "05:00", Until: "08:00", Days: []int{6}, PresetID: "kore"})
	if validateSpeechAutomation(&a.store.state, cfg) == nil {
		t.Fatal("overnight overlap accepted")
	}
	cfg.Rules[1].From = "06:00"
	if e := validateSpeechAutomation(&a.store.state, cfg); e != nil {
		t.Fatal("touching windows rejected", e)
	}
}
func TestSpeechVoiceSettingsPersistAndReferencedPresetsCannotDisappear(t *testing.T) {
	a, c, _ := speechFixture(t)
	cfg := SpeechAutomation{DefaultPresetID: "puck", Rules: []SpeechVoiceRule{{Name: "Dia", From: "06:00", Until: "18:00", Days: []int{0, 1, 2, 3, 4, 5, 6}, PresetID: "kore"}}}
	r := request(t, a, "POST", "/api/speech-automation", cfg, "", "", true)
	if r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	again, e := openStore(a.store.dir)
	if e != nil || again.state.SpeechAutomation.DefaultPresetID != "puck" || again.state.SpeechAutomation.Rules[0].ID == "" {
		t.Fatal("voice timetable lost", e)
	}
	r = request(t, a, "POST", "/api/tts-preset", map[string]any{"preset": TTSPreset{ID: "kore"}, "remove": true}, "", "", true)
	if r.Code != 400 {
		t.Fatal("referenced voice removed", r.Body.String())
	}
	queueSpeech(t, a, c)
	r = request(t, a, "POST", "/api/speech-command", map[string]any{"command": c, "remove": true}, "", "", true)
	if r.Code != 400 {
		t.Fatal("queued command removed")
	}
}
func TestSpeechCommandsRoundTripNamedTXTAndScheduledProgram(t *testing.T) {
	a, c, _ := speechFixture(t)
	p := saveProgramForTest(t, a, ProgramTemplate{Name: "Roteiro IA", TrackIDs: []string{speechPrefix + c.ID, "@MUSICA", "@PAUSA"}})
	r := request(t, a, "GET", "/api/program-template/"+p.ID+"/export.txt", nil, "", "", true)
	if r.Code != 200 || !strings.Contains(r.Body.String(), c.Code) {
		t.Fatal(r.Body.String())
	}
	blocks, e := parseTextPlan(r.Body.String(), "teste.txt", planTracks(&a.store.state), []int{0, 1, 2, 3, 4, 5, 6})
	if e != nil || blocks[0].TrackIDs[0] != speechPrefix+c.ID {
		t.Fatal("TXT lost command", e)
	}
	now := time.Date(2026, 10, 24, 8, 0, 2, 0, time.Local)
	a.store.state.Schedules = []Schedule{{ID: "ia", Name: "Boletim IA", At: "08:00", Days: []int{6}, TrackIDs: []string{speechPrefix + c.ID}, Enabled: true}}
	n, _, e := a.store.dueAll(now)
	if e != nil || n != 1 || a.store.state.Queue[0].BlockKind != "speech" {
		t.Fatal("command did not schedule", e)
	}
	r = request(t, a, "POST", "/api/speech-command", map[string]any{"command": c, "remove": true}, "", "", true)
	if r.Code != 400 {
		t.Fatal("scheduled command removed")
	}
}
func TestSpeechScriptHourWeatherValuesAndMissingData(t *testing.T) {
	a, _, _ := speechFixture(t)
	now := time.Date(2026, 10, 24, 10, 32, 0, 0, time.Local)
	a.weather.client = &http.Client{Transport: weatherTransport(func(r *http.Request) (*http.Response, error) { return weatherResponse(200, weatherFixture(now)), nil })}
	plan, e := a.renderSpeechPlan(context.Background(), "@TTS:tempo", now, now)
	if e != nil || !strings.Contains(plan.Text, "22 graus") || !strings.Contains(plan.Text, "16 graus") || !strings.Contains(plan.Text, "26 graus") || !strings.Contains(plan.Text, "céu nublado") || strings.Contains(plan.Text, "{{") {
		t.Fatal(plan.Text, e)
	}
	plan, e = a.renderSpeechPlan(context.Background(), "@TTS:hora", now, now)
	if e != nil || plan.Text != "Agora são 10 horas e 32 minutos." || !plan.ValidUntil.Equal(now.Truncate(time.Minute).Add(time.Minute)) {
		t.Fatal(plan, e)
	}
	a.weather.failed = true
	a.weather.retryAt = now.Add(time.Hour)
	if _, e = a.renderSpeechPlan(context.Background(), "@TTS:tempo", now, now); e == nil {
		t.Fatal("stale weather read as current")
	}
}
func TestSpeechNewsRSSAndAtomChooseNewestDatedHeadlineWithCredit(t *testing.T) {
	a, _, _ := speechFixture(t)
	now := time.Now()
	c := a.store.state.SpeechCommands[2]
	c.NewsMode = "rss"
	c.FeedURL = "https://news.example/feed"
	c.SourceName = "Agência de teste"
	a.store.state.SpeechCommands[2] = c
	rss := fmt.Sprintf(`<rss><channel><item><title>Primeira manchete</title><pubDate>%s</pubDate></item><item><title>&lt;b&gt;Manchete mais recente&lt;/b&gt; &amp; atualização</title><link>https://news.example/2</link><pubDate>%s</pubDate></item><item><title>Sem data</title></item></channel></rss>`, now.Add(-2*time.Hour).Format(time.RFC1123Z), now.Add(-time.Hour).Format(time.RFC1123Z))
	a.speech.newsClient = &http.Client{Transport: weatherTransport(func(r *http.Request) (*http.Response, error) { return weatherResponse(200, rss), nil })}
	plan, e := a.renderSpeechPlan(context.Background(), speechPrefix+c.ID, now, now)
	if e != nil || !strings.Contains(plan.Text, "Manchete mais recente & atualização. Fonte: Agência de teste.") || !strings.Contains(plan.Source, "https://news.example/2") {
		t.Fatal(plan, e)
	}
	atom := fmt.Sprintf(`<feed xmlns="http://www.w3.org/2005/Atom"><entry><title>Boletim Atom</title><updated>%s</updated><link rel="alternate" href="https://news.example/atom"/></entry></feed>`, now.Add(-time.Minute).Format(time.RFC3339))
	headline, e := parseNewsFeed([]byte(atom), c, now)
	if e != nil || headline.Title != "Boletim Atom" {
		t.Fatal(headline, e)
	}
	for _, raw := range []string{`<html>bad</html>`, `<rss><channel><item><title>Sem data</title></item></channel></rss>`, fmt.Sprintf(`<rss><channel><item><title>Antiga</title><pubDate>%s</pubDate></item></channel></rss>`, now.Add(-25*time.Hour).Format(time.RFC1123Z))} {
		if _, e := parseNewsFeed([]byte(raw), c, now); e == nil {
			t.Fatal("unusable news accepted")
		}
	}
}
func TestSpeechNewsURLsRejectLocalAddressesCredentialsAndDowngrades(t *testing.T) {
	for _, u := range []string{"http://example.com/rss", "https://localhost/rss", "https://127.0.0.1/rss", "https://192.168.1.1/rss", "https://[::1]/rss", "https://user:secret@example.com/rss", "https://example.com:444/rss"} {
		if validateFeedURL(u) == nil {
			t.Fatal("nonpublic feed accepted", u)
		}
	}
	for _, ip := range []string{"0.0.0.0", "127.0.0.1", "10.0.0.1", "169.254.1.1", "::1", "fc00::1"} {
		if publicNewsIP(net.ParseIP(ip)) {
			t.Fatal("private DNS answer accepted")
		}
	}
	client := newsHTTPClient()
	req, _ := http.NewRequest("GET", "http://example.com", nil)
	if client.CheckRedirect(req, []*http.Request{{}}) == nil {
		t.Fatal("HTTPS downgrade accepted")
	}
}
func TestSpeechManualNewsAndPreviewNeverSynthesizes(t *testing.T) {
	a, c, _ := speechFixture(t)
	c.Text = "Notícia: {{noticia}}"
	c.NewsMode = "manual"
	c.NewsText = "Feira comunitária começa às nove horas."
	c.SourceName = "Redação Catarina"
	c.Type = "noticia"
	a.store.state.SpeechCommands[speechIndex(&a.store.state, speechPrefix+c.ID)] = c
	var calls int
	a.synthesize = func(context.Context, SpeechRequest, string) error { calls++; return errors.New("should not run") }
	r := request(t, a, "POST", "/api/speech-command/preview", map[string]string{"id": c.ID}, "", "", true)
	if r.Code != 200 || calls != 0 || !strings.Contains(r.Body.String(), "Feira comunitária") || !strings.Contains(r.Body.String(), "Kore") {
		t.Fatal(r.Body.String())
	}
	a.store.state.SpeechCommands[speechIndex(&a.store.state, speechPrefix+c.ID)].NewsText = ""
	r = request(t, a, "POST", "/api/speech-command/preview", map[string]string{"id": c.ID}, "", "", true)
	if r.Code != 400 || calls != 0 {
		t.Fatal("empty news invented")
	}
}
func TestSpeechPrepareCachesOneExecutionAndSurvivesReopen(t *testing.T) {
	a, c, owner := speechFixture(t)
	en := queueSpeech(t, a, c)
	calls := 0
	a.synthesize = func(ctx context.Context, q SpeechRequest, path string) error {
		calls++
		if q.Voice != "Kore" || q.Instruction != "Fale em português brasileiro." {
			t.Error("wrong voice or instruction")
		}
		return writeTone(path, .3, 300)
	}
	for i := 0; i < 2; i++ {
		r := request(t, a, "POST", "/api/speech-command/prepare", map[string]string{"entryId": en.ID}, "", owner, true)
		if r.Code != 200 {
			t.Fatal(r.Body.String())
		}
	}
	if calls != 1 || len(a.store.state.Queue) != 1 || a.store.state.Queue[0].ID != en.ID || a.store.state.Queue[0].Speech == nil {
		t.Fatal("preparation consumed or regenerated entry")
	}
	again, e := openStore(a.store.dir)
	if e != nil {
		t.Fatal(e)
	}
	if _, ok := preparedSpeechTrack(&again.state, again.state.Queue[0], time.Now(), time.Now()); !ok {
		t.Fatal("prepared audio lost on restart")
	}
	r := request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
	var out struct {
		Entry Entry
		Track Track
	}
	json.Unmarshal(r.Body.Bytes(), &out)
	if r.Code != 200 || calls != 1 || out.Entry.ID != en.ID || out.Entry.TrackID != speechPrefix+c.ID || out.Track.Kind != "voice" || out.Track.Speech.Text != c.Text || out.Track.Speech.CommandCode != c.Code || len(a.store.state.Queue) != 0 {
		t.Fatal("take lost audio or logical command", r.Body.String())
	}
}
func TestSpeechExpiredMinuteAndEditedVoiceInvalidateCache(t *testing.T) {
	a, c, _ := speechFixture(t)
	en := queueSpeech(t, a, c)
	calls := 0
	a.synthesize = func(context.Context, SpeechRequest, string) error { calls++; return nil }
	a.synthesize = func(ctx context.Context, q SpeechRequest, path string) error {
		calls++
		return writeTone(path, .2, 200)
	}
	_, p, e := a.prepareSpeechEntry(context.Background(), en.ID, time.Now())
	if e != nil {
		t.Fatal(e)
	}
	old := p.TrackID
	a.store.update(func(st *State) error {
		st.Queue[0].Speech.ValidUntil = time.Now().Add(-time.Second).Format(time.RFC3339Nano)
		return nil
	})
	_, p, e = a.prepareSpeechEntry(context.Background(), en.ID, time.Now())
	if e != nil || p.TrackID == old || calls != 2 {
		t.Fatal("expired audio reused", e)
	}
	a.store.update(func(st *State) error { st.TTSPresets[0].Voice = "Zephyr"; return nil })
	tr, _, e := a.prepareSpeechEntry(context.Background(), en.ID, time.Now())
	if e != nil || calls != 3 || tr.Speech.Voice != "Zephyr" {
		t.Fatal("edited preset reused old voice", e)
	}
	// A prepared hour can only be used for its announced minute.
	a.store.state.Queue[0].TrackID = "@TTS:hora"
	_, _, sig, _ := speechSelection(&a.store.state, "@TTS:hora", time.Now())
	a.store.state.Queue[0].Speech.Signature = sig
	a.store.state.Queue[0].Speech.ForTime = time.Now().Add(-time.Minute).Format(time.RFC3339Nano)
	a.store.state.Queue[0].Speech.ValidUntil = time.Now().Add(time.Hour).Format(time.RFC3339Nano)
	if _, ok := preparedSpeechTrack(&a.store.state, a.store.state.Queue[0], time.Now(), time.Now()); ok {
		t.Fatal("previous minute hour reused")
	}
}
func TestSpeechFailureKeepsQueueAndDoesNotFallBackProvider(t *testing.T) {
	a, c, owner := speechFixture(t)
	en := queueSpeech(t, a, c)
	before := len(a.store.state.Tracks)
	calls := 0
	a.synthesize = func(ctx context.Context, q SpeechRequest, path string) error {
		calls++
		os.WriteFile(path, []byte("partial"), 0600)
		return errors.New("falha simulada Google")
	}
	r := request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
	files, _ := filepath.Glob(filepath.Join(a.store.dir, "media", "TTS-*"))
	if r.Code != 409 || len(a.store.state.Queue) != 1 || a.store.state.Queue[0].ID != en.ID || len(a.store.state.Tracks) != before || calls != 1 || len(files) != 0 {
		t.Fatal("failure consumed command or leaked partial file", r.Body.String())
	}
}
func TestSpeechPauseAndCrossfadeNeverTriggerSynthesis(t *testing.T) {
	a, c, owner := speechFixture(t)
	queueSpeech(t, a, c)
	calls := 0
	a.synthesize = func(context.Context, SpeechRequest, string) error { calls++; return nil }
	r := request(t, a, "POST", "/api/take", map[string]bool{"onlyMusic": true}, "", owner, true)
	if r.Code != 409 {
		t.Fatal("TTS crossfaded music")
	}
	a.store.update(func(st *State) error { st.PauseHold = true; return nil })
	r = request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
	if r.Code != 409 || calls != 0 || len(a.store.state.Queue) != 1 {
		t.Fatal("PAUSA bypassed", r.Body.String())
	}
}
func TestSpeechSlowGenerationDoesNotLockStoreAndRemovedEntryIsNotResurrected(t *testing.T) {
	a, c, _ := speechFixture(t)
	en := queueSpeech(t, a, c)
	started, release := make(chan struct{}), make(chan struct{})
	a.synthesize = func(ctx context.Context, q SpeechRequest, path string) error {
		close(started)
		<-release
		return writeTone(path, .2, 200)
	}
	finished := make(chan error, 1)
	go func() { _, _, e := a.prepareSpeechEntry(context.Background(), en.ID, time.Now()); finished <- e }()
	<-started
	updated := make(chan error, 1)
	go func() { updated <- a.store.update(func(st *State) error { st.Queue = []Entry{}; return nil }) }()
	select {
	case e := <-updated:
		if e != nil {
			t.Fatal(e)
		}
	case <-time.After(time.Second):
		t.Fatal("generation locked playout store")
	}
	close(release)
	if e := <-finished; e == nil {
		t.Fatal("removed command resurrected")
	}
	if len(a.store.state.Queue) != 0 || len(a.store.state.Tracks) != 3 {
		t.Fatal("abandoned audio registered")
	}
	files, _ := filepath.Glob(filepath.Join(a.store.dir, "media", "TTS-*"))
	if len(files) != 0 {
		t.Fatal("abandoned audio leaked")
	}
}
func TestSpeechConcurrentPreparationCoalescesAndTimetableEditInvalidates(t *testing.T) {
	a, c, _ := speechFixture(t)
	en := queueSpeech(t, a, c)
	var calls atomic.Int32
	a.synthesize = func(ctx context.Context, q SpeechRequest, path string) error {
		calls.Add(1)
		return writeTone(path, .2, 200)
	}
	var wg sync.WaitGroup
	errs := make(chan error, 4)
	for i := 0; i < 4; i++ {
		wg.Add(1)
		go func() {
			defer wg.Done()
			_, _, e := a.prepareSpeechEntry(context.Background(), en.ID, time.Now())
			errs <- e
		}()
	}
	wg.Wait()
	close(errs)
	for e := range errs {
		if e != nil {
			t.Fatal(e)
		}
	}
	if calls.Load() != 1 {
		t.Fatal("concurrent callers charged more than once")
	}
	r := request(t, a, "POST", "/api/speech-automation", SpeechAutomation{DefaultPresetID: "puck", Rules: []SpeechVoiceRule{}}, "", "", true)
	if r.Code != 200 || a.store.state.Queue[0].Speech != nil {
		t.Fatal("voice edit retained queue cache")
	}
}
func TestCommercialsStayOutsideAutomaticPoolAndSameHourBreakIsContiguous(t *testing.T) {
	a, ad := commercialFixture(t)
	now := time.Date(2026, 10, 24, 8, 0, 2, 0, time.Local)
	c := campaignForTest(ad.ID)
	c.Times = []string{"08:00"}
	one := saveCampaignForTest(t, a, c)
	c.ID = ""
	c.Name = "Segundo anunciante"
	c.HardStart = true
	two := saveCampaignForTest(t, a, c)
	a.store.update(func(st *State) error {
		st.Schedules = []Schedule{{ID: "musical", Name: "Música do dia", At: "08:00", Days: []int{6}, Enabled: true, TrackIDs: []string{"@MUSICA", "@VINHETA"}}}
		return nil
	})
	n, hard, e := a.store.dueAll(now)
	if e != nil || n != 3 || !hard {
		t.Fatal(n, hard, e)
	}
	queue := a.store.state.Queue
	if len(queue) != 4 || queue[0].BlockKind != "commercial" || queue[1].BlockKind != "commercial" || queue[0].BlockID != queue[1].BlockID || queue[0].BlockName != "Bloco comercial · 08:00" || queue[2].BlockKind != "musical" {
		t.Fatal("same-hour commercials mixed with musical block", queue)
	}
	if !a.store.state.Runs["ad-"+one.ID+"-0800/2026-10-24"] || !a.store.state.Runs["ad-"+two.ID+"-0800/2026-10-24"] {
		t.Fatal("grouping lost per-campaign run identity")
	}
	if _, e := a.store.selectAutomatic(&a.store.state, "commercial", now); e == nil {
		t.Fatal("commercial category allowed in automatic pool")
	}
	a.store.state.Settings.RepeatMinutes = 0
	for i := 0; i < 10; i++ {
		tr, e := a.store.selectAutomatic(&a.store.state, "music", now)
		if e != nil || tr.Kind != "music" || tr.ID == ad.ID {
			t.Fatal("automatic music selected commercial", e)
		}
	}
	before := append([]Entry{}, a.store.state.Queue...)
	n, _, e = a.store.dueAll(now.Add(time.Second))
	if e != nil || n != 0 || !reflect.DeepEqual(before, a.store.state.Queue) {
		t.Fatal("commercial group duplicated")
	}
}
func TestSpeechRoutesRequireSessionAndPreparationRequiresLease(t *testing.T) {
	a, c, _ := speechFixture(t)
	en := queueSpeech(t, a, c)
	for _, path := range []string{"/api/speech-command", "/api/speech-automation", "/api/speech-command/preview", "/api/speech-command/prepare", "/api/speech-command/generate"} {
		if r := request(t, a, "POST", path, map[string]string{}, "", "", false); r.Code != 401 {
			t.Fatal("unprotected route", path, r.Code)
		}
	}
	if r := request(t, a, "POST", "/api/speech-command/prepare", map[string]string{"entryId": en.ID}, "", "wrong-owner", true); r.Code != 409 {
		t.Fatal("unleased preparation allowed")
	}
}

func TestSpeechCanceledSynthesisKeepsCommandAndRemovesPartialOutput(t *testing.T) {
	a, c, _ := speechFixture(t)
	en := queueSpeech(t, a, c)
	ctx, cancel := context.WithCancel(context.Background())
	a.synthesize = func(ctx context.Context, q SpeechRequest, path string) error {
		if e := writeTone(path, .2, 200); e != nil {
			return e
		}
		cancel()
		return nil
	}
	if _, _, e := a.prepareSpeechEntry(ctx, en.ID, time.Now()); e == nil {
		t.Fatal("canceled preparation committed")
	}
	files, _ := filepath.Glob(filepath.Join(a.store.dir, "media", "TTS-*"))
	if len(a.store.state.Queue) != 1 || a.store.state.Queue[0].Speech != nil || len(files) != 0 || len(a.store.state.Tracks) != 3 {
		t.Fatal("cancel consumed command or left an output")
	}
}
func TestSpeechTakeDetectsNewPriorityBlockDuringGeneration(t *testing.T) {
	a, c, owner := speechFixture(t)
	en := queueSpeech(t, a, c)
	a.synthesize = func(ctx context.Context, q SpeechRequest, path string) error {
		if e := a.store.update(func(st *State) error {
			st.Queue = append([]Entry{{ID: "priority", TrackID: "@PAUSA", Source: "Prioridade"}}, st.Queue...)
			return nil
		}); e != nil {
			return e
		}
		return writeTone(path, .2, 200)
	}
	r := request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
	if r.Code != 409 || len(a.store.state.Queue) != 2 || a.store.state.Queue[0].ID != "priority" || a.store.state.Queue[1].ID != en.ID || a.store.state.PauseHold {
		t.Fatal("preempting block consumed while generation was running", r.Body.String())
	}
	r = request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
	if r.Code != 200 || !a.store.state.PauseHold || len(a.store.state.Queue) != 1 {
		t.Fatal("priority PAUSA was bypassed", r.Body.String())
	}
}
func TestSpeechManualGenerationPreservesQueueAndNewsMetadata(t *testing.T) {
	a, c, _ := speechFixture(t)
	c.Type = "noticia"
	c.Text = "{{noticia}}"
	c.NewsText = "Notícia cadastrada pela redação."
	c.NewsMode = "manual"
	c.SourceName = "Catarina"
	request(t, a, "POST", "/api/speech-command", map[string]any{"command": c}, "", "", true)
	en := queueSpeech(t, a, c)
	r := request(t, a, "POST", "/api/speech-command/generate", map[string]string{"id": c.ID}, "", "", true)
	var result struct {
		Track Track
		Text  string
	}
	json.Unmarshal(r.Body.Bytes(), &result)
	if r.Code != 200 || result.Track.Kind != "news" || result.Track.Speech.CommandCode != c.Code || result.Track.Speech.Source != "Catarina" || !strings.Contains(result.Text, c.NewsText) || a.store.state.Queue[0].ID != en.ID || a.store.state.Queue[0].Speech != nil {
		t.Fatal("manual recording changed the reusable execution", r.Body.String())
	}
}
