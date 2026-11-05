package main

import (
	"context"
	"encoding/json"
	"net/http"
	"strings"
	"testing"
	"time"
)

func TestV18DateSpokenSaturdayAndLocalTimezone(t *testing.T) {
	onSaturday := time.Date(2026, 10, 24, 17, 0, 0, 0, weatherLocation)
	if got := radioDate(onSaturday); got != "sábado, 24 de outubro" {
		t.Fatalf("incorrect spoken date: %q", got)
	}
	if got := radioDate(time.Date(2026, 10, 25, 2, 0, 0, 0, time.UTC)); got != "sábado, 24 de outubro" {
		t.Fatalf("date was not converted to Brazil time: %q", got)
	}
	if got := radioDate(time.Date(2026, 10, 26, 10, 0, 0, 0, weatherLocation)); got != "segunda-feira, 26 de outubro" {
		t.Fatalf("incorrect weekday: %q", got)
	}
}

func TestV18ProgramHasSixSeparatePromptCommands(t *testing.T) {
	a, _, owner := speechFixture(t)
	response := request(t, a, "POST", "/api/smart-program/starter", map[string]string{"program": "Bom Dia 87"}, "", owner, true)
	if response.Code != 200 {
		t.Fatal(response.Body.String())
	}
	var result struct {
		Scripts []SmartScript `json:"scripts"`
	}
	if e := json.Unmarshal(response.Body.Bytes(), &result); e != nil || len(result.Scripts) != 6 {
		t.Fatalf("missing six entries: %v %+v", e, result)
	}
	seen := map[string]bool{}
	for i, s := range result.Scripts {
		if s.Program != "Bom Dia 87" || s.Position != i+1 || s.Mode != "prompt" || s.Policy != "fresh" || seen[s.Code] {
			t.Fatalf("bad slot %d: %+v", i, s)
		}
		seen[s.Code] = true
		ref := smartPrefix + s.ID
		if !entryExists(&a.store.state, ref) {
			t.Fatalf("slot cannot be inserted in programming: %s", ref)
		}
		_, e := parseTextPlan("08:00 "+s.Code, "grade.txt", planTracks(&a.store.state), []int{6})
		if e != nil {
			t.Fatalf("slot cannot be used in TXT: %v", e)
		}
	}
	if !strings.Contains(result.Scripts[1].Text, "{{temperatura}}") || !strings.Contains(result.Scripts[3].Text, "{{proxima_musica}}") {
		t.Fatal("starter has no live contexts")
	}
	again := request(t, a, "POST", "/api/smart-program/starter", map[string]string{"program": "Bom Dia 87"}, "", owner, true)
	if again.Code != 400 || len(a.store.state.SmartScripts) != 7 {
		t.Fatal("duplicate program overwrote or duplicated prompts", again.Body.String())
	}
	reopened, e := openStore(a.store.dir)
	if e != nil || len(reopened.state.SmartScripts) != 7 {
		t.Fatal("prompt group did not survive restart", e)
	}
}

func TestV18PromptSelectsMusicAfterItsOwnSlot(t *testing.T) {
	a, _, _ := speechFixture(t)
	if e := a.store.update(func(st *State) error {
		st.Tracks = append(st.Tracks, Track{ID: "music-before", Title: "CANTOR ANTERIOR - música anterior", Kind: "music"}, Track{ID: "music-after", Title: "CANTORA SEGUINTE - música seguinte", Kind: "music"})
		st.Queue = []Entry{{ID: "before", TrackID: "music-before"}, {ID: "prompt", TrackID: smartPrefix + "musical"}, {ID: "after", TrackID: "music-after"}}
		return nil
	}); e != nil {
		t.Fatal(e)
	}
	s := SmartScript{ID: "musical", Code: "DROP_MUSICAL", Name: "Próxima", Mode: "template", Policy: "fresh", Text: "Vai tocar {{proxima_musica}}. Hoje: {{data}}."}
	draft, err := a.smartDraftForEntry(context.Background(), a.smartSnapshot(), s, time.Date(2026, 10, 24, 16, 0, 0, 0, weatherLocation), "prompt")
	if err != nil || !strings.Contains(draft.Text, "CANTORA SEGUINTE") || strings.Contains(draft.Text, "CANTOR ANTERIOR") || !strings.Contains(draft.Text, "sábado, 24 de outubro") {
		t.Fatalf("wrong live song/date: %s / %v", draft.Text, err)
	}
}

func TestV18DropIncludesMusicStillPlayingBeforeItsTurn(t *testing.T) {
	a, _, _ := speechFixture(t)
	if e := a.store.update(func(st *State) error {
		st.ActivePlaybacks["playing"] = PlaybackRecord{EntryID: "playing", Title: "DUPLA - música no ar", Kind: "music", Status: "tocando", StartedAt: time.Now().Format(time.RFC3339Nano)}
		st.Played = append(st.Played, PlaybackRecord{EntryID: "earlier", Title: "CANTOR - música anterior", Kind: "music", Status: "fim"})
		return nil
	}); e != nil {
		t.Fatal(e)
	}
	s := SmartScript{Mode: "template", Text: "Você ouviu {{ultimas_musicas}}"}
	draft, e := a.smartDraftAt(context.Background(), a.smartSnapshot(), s, time.Now())
	if e != nil || !strings.Contains(draft.Text, "DUPLA") || !strings.Contains(draft.Text, "CANTOR") || strings.Index(draft.Text, "DUPLA") > strings.Index(draft.Text, "CANTOR") {
		t.Fatalf("missing on-air record from future desanúncio: %q, %v", draft.Text, e)
	}
}

func TestV18WeatherFieldsRoundedAndBedSavedWithCommand(t *testing.T) {
	a, _, owner := speechFixture(t)
	now := time.Now()
	a.weather.client = &http.Client{Transport: weatherTransport(func(_ *http.Request) (*http.Response, error) {
		return weatherResponse(200, weatherFixture(now)), nil
	})}
	s := SmartScript{ID: "previsao", Name: "Previsão", Code: "DROP_PREVISAO", Program: "Chega Mais", Position: 2, Mode: "template", Policy: "fresh", Text: "Agora {{temperatura}}, mínima {{minima}} e máxima {{maxima}}, {{condicao}}."}
	draft, e := a.smartDraftAt(context.Background(), a.smartSnapshot(), s, now)
	if e != nil || !strings.Contains(draft.Text, "22 graus") || !strings.Contains(draft.Text, "16 graus") || !strings.Contains(draft.Text, "26 graus") || strings.Contains(draft.Text, "22,4") {
		t.Fatalf("temperature narration: %q %v", draft.Text, e)
	}
	if e := a.store.update(func(st *State) error {
		st.Tracks = append(st.Tracks, Track{ID: "bed001", Title: "Trilha do Bom Dia", Kind: "bed"})
		s.Text = "Abertura de {{programa}} em {{data}}"
		s.BedID = "bed001"
		st.SmartScripts = append(st.SmartScripts, s)
		return nil
	}); e != nil {
		t.Fatal(e)
	}
	response := request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "trackIds": []string{smartPrefix + s.ID}}, "", owner, true)
	if response.Code != 200 {
		t.Fatal(response.Body.String())
	}
	tk, _, e := a.prepareSmartEntry(context.Background(), a.store.state.Queue[0].ID, now)
	if e != nil || tk.BedID != "bed001" || !strings.Contains(tk.Speech.Text, "Chega Mais") {
		t.Fatalf("bed was not applied: %+v, %v", tk, e)
	}
}

func TestV18SearchWebIsExplicitAndInvalidatesReuse(t *testing.T) {
	a, _, _ := speechFixture(t)
	s := SmartScript{ID: "web", Name: "Curiosidade", Code: "DROP_WEB", Mode: "template", Policy: "reuse", Text: "Curiosidade do dia", SearchWeb: true}
	if e := validateSmartScript(&a.store.state, s); e == nil {
		t.Fatal("template mode should reject web search")
	}
	s.Mode = "prompt"
	if e := validateSmartScript(&a.store.state, s); e != nil {
		t.Fatal(e)
	}
	before := smartCommandSignature(s, a.store.state.TTSPresets[0])
	s.SearchWeb = false
	if before == smartCommandSignature(s, a.store.state.TTSPresets[0]) {
		t.Fatal("search choice did not invalidate reused recording")
	}
}

func TestV18PreparedSmartPromptInvalidatedAfterMusicReorder(t *testing.T) {
	a, owner, ref := smartFixture(t, "fresh")
	if e := a.store.update(func(st *State) error {
		for i := range st.SmartScripts {
			if st.SmartScripts[i].ID == "pet" {
				st.SmartScripts[i].Text = "Em seguida {{proxima_musica}}"
			}
		}
		st.Tracks = append(st.Tracks, Track{ID: "song-one", Title: "ARTISTA 1 - faixa 1", Kind: "music"}, Track{ID: "song-two", Title: "ARTISTA 2 - faixa 2", Kind: "music"})
		return nil
	}); e != nil {
		t.Fatal(e)
	}
	r := request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "trackIds": []string{ref, "song-one"}}, "", owner, true)
	if r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	entry := a.store.state.Queue[0]
	first, _, e := a.prepareSmartEntry(context.Background(), entry.ID, time.Now())
	if e != nil || !strings.Contains(first.Speech.Text, "ARTISTA 1") {
		t.Fatalf("first context: %+v %v", first, e)
	}
	if e := a.store.update(func(st *State) error { st.Queue[1].TrackID = "song-two"; return nil }); e != nil {
		t.Fatal(e)
	}
	if _, ready := smartPreparedTrack(&a.store.state, a.store.state.Queue[0], time.Now()); ready {
		t.Fatal("reordered song should invalidate spoken announcement")
	}
	second, _, e := a.prepareSmartEntry(context.Background(), entry.ID, time.Now())
	if e != nil || !strings.Contains(second.Speech.Text, "ARTISTA 2") || second.ID == first.ID {
		t.Fatalf("stale track after queue edit: %+v %v", second, e)
	}
}
