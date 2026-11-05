package main

import (
	"encoding/json"
	"math"
	"os"
	"path/filepath"
	"reflect"
	"strings"
	"testing"
	"time"
)

func TestFolderDropQueuesOneConcreteFileAtAnchorWithoutRepeatingPool(t *testing.T) {
	a, p, _ := folderFixture(t)
	request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "trackIds": []string{"@PAUSA"}}, "", "", true)
	anchor := a.store.state.Queue[0].ID
	seen := map[string]bool{}
	for i := 0; i < 3; i++ {
		r := request(t, a, "POST", "/api/files/random", map[string]any{"ref": folderPrefix + p.ID, "beforeId": anchor}, "", "", true)
		if r.Code != 200 {
			t.Fatal(r.Body.String())
		}
		var result struct {
			Track Track `json:"track"`
			Entry Entry `json:"entry"`
		}
		json.Unmarshal(r.Body.Bytes(), &result)
		if seen[result.Track.ID] || !folderContains(p, result.Track.Path) || result.Entry.TrackID != result.Track.ID || result.Entry.PoolRef != folderPrefix+p.ID || len(a.store.state.Queue) != i+2 || a.store.state.Queue[i].TrackID != result.Track.ID || a.store.state.Queue[i+1].ID != anchor {
			t.Fatal("folder drop repeated, escaped the folder, queued the entire pool or lost anchor")
		}
		seen[result.Track.ID] = true
	}
	again, err := openStore(a.store.dir)
	if err != nil || again.state.Queue[0].PoolRef != folderPrefix+p.ID {
		t.Fatal("random slot metadata lost on reopen", err)
	}
}

func TestNewFolderDropRegistersPoolAndOnlyOneQueueItem(t *testing.T) {
	a, _ := testApp(t)
	dir := filepath.Join(a.store.dir, "Vinhetas novas")
	os.MkdirAll(filepath.Join(dir, "Sub"), 0700)
	writeTone(filepath.Join(dir, "1.wav"), .2, 200)
	writeTone(filepath.Join(dir, "Sub", "2.wav"), .2, 250)
	r := request(t, a, "POST", "/api/files/random", map[string]any{"path": dir, "kind": "jingle", "recursive": true}, "", "", true)
	if r.Code != 200 || len(a.store.state.Queue) != 1 || len(a.store.state.AudioFolders) != 1 || a.store.state.AudioFolders[0].Count != 2 || !strings.HasPrefix(a.store.state.AudioFolders[0].Code, "PASTA_") {
		t.Fatal("new folder drop", r.Code, r.Body.String())
	}
	if strings.HasPrefix(a.store.state.Queue[0].TrackID, folderPrefix) {
		t.Fatal("the concrete random selection was deferred instead of shown now")
	}
}

func TestFolderReferenceDraftAndInvalidDropsDoNotChangeQueue(t *testing.T) {
	a, p, _ := folderFixture(t)
	before, _ := json.Marshal(a.store.state)
	for _, body := range []map[string]any{{"ref": folderPrefix + p.ID, "beforeId": "already-played"}, {"path": p.Path + "-absent", "kind": "music"}, {"path": p.Path, "kind": "invalid"}} {
		r := request(t, a, "POST", "/api/files/random", body, "", "", true)
		after, _ := json.Marshal(a.store.state)
		if r.Code != 400 || string(before) != string(after) {
			t.Fatal("invalid drop partially imported, selected or changed queue")
		}
	}
	r := request(t, a, "POST", "/api/files/random", map[string]any{"ref": folderPrefix + p.ID, "referenceOnly": true}, "", "", true)
	if r.Code != 200 || len(a.store.state.Queue) != 0 || len(a.store.state.AudioFolders[0].Used) != 0 {
		t.Fatal("preparing a pattern consumed a random choice or changed on-air queue")
	}
}

func saveProgramForTest(t *testing.T, a *App, p ProgramTemplate) ProgramTemplate {
	t.Helper()
	r := request(t, a, "POST", "/api/program-template", map[string]any{"action": "save", "template": p}, "", "", true)
	if r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	var result struct {
		Template ProgramTemplate `json:"template"`
	}
	json.Unmarshal(r.Body.Bytes(), &result)
	return result.Template
}

func TestProgramTemplatePersistsFixedAndRandomSlotsWithoutChangingQueue(t *testing.T) {
	a, pool, _ := folderFixture(t)
	request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "trackIds": []string{"@HC"}}, "", "", true)
	before := append([]Entry{}, a.store.state.Queue...)
	p := saveProgramForTest(t, a, ProgramTemplate{Name: "Bom Dia 87 · padrão", Notes: "Abertura, música e fala", TrackIDs: []string{"@HC", a.store.state.Tracks[0].ID, folderPrefix + pool.ID, "@PAUSA"}})
	if !reflect.DeepEqual(before, a.store.state.Queue) {
		t.Fatal("saving tomorrow's program changed current queue")
	}
	again, err := openStore(a.store.dir)
	if err != nil || len(again.state.ProgramTemplates) != 1 || !reflect.DeepEqual(p, again.state.ProgramTemplates[0]) {
		t.Fatal("program template did not survive reopening", err)
	}
}

func TestProgramLoadAppendReplaceKeepsHoldAndFreshEntryIdentity(t *testing.T) {
	a, _ := testApp(t)
	p := saveProgramForTest(t, a, ProgramTemplate{Name: "Padrão", TrackIDs: []string{"@MUSICA", "@VINHETA", "@PAUSA"}})
	a.store.update(func(st *State) error { st.PauseHold = true; return nil })
	for i := 0; i < 2; i++ {
		if r := request(t, a, "POST", "/api/program-template", map[string]any{"action": "load", "id": p.ID}, "", "", true); r.Code != 200 {
			t.Fatal(r.Body.String())
		}
	}
	if len(a.store.state.Queue) != 6 || !a.store.state.PauseHold || a.store.state.Queue[0].ID == a.store.state.Queue[3].ID || a.store.state.Queue[0].BlockID == a.store.state.Queue[3].BlockID {
		t.Fatal("reusing a model reused execution IDs, replaced unexpectedly or released PAUSA")
	}
	r := request(t, a, "POST", "/api/program-template", map[string]any{"action": "load", "id": p.ID, "replace": true}, "", "", true)
	if r.Code != 200 || len(a.store.state.Queue) != 3 || !a.store.state.PauseHold {
		t.Fatal("replace did not affect only pending queue")
	}
}

func TestFutureProgramIsSnapshotAndRunsOnceOnChosenDate(t *testing.T) {
	a, _ := testApp(t)
	p := saveProgramForTest(t, a, ProgramTemplate{Name: "Chega Mais", TrackIDs: []string{"@MUSICA", "@VINHETA", "@PAUSA"}})
	date := time.Now().AddDate(0, 0, 2).Format("2006-01-02")
	r := request(t, a, "POST", "/api/program-template", map[string]any{"action": "schedule", "id": p.ID, "date": date, "at": "14:00"}, "", "", true)
	if r.Code != 200 || len(a.store.state.Queue) != 0 || len(a.store.state.Schedules) != 1 {
		t.Fatal("advance schedule was not kept separate from queue", r.Body.String())
	}
	p.TrackIDs = []string{"@HC"}
	saveProgramForTest(t, a, p)
	sc := a.store.state.Schedules[0]
	if sc.From != date || sc.Until != date || len(sc.TrackIDs) != 3 {
		t.Fatal("editing model changed an already prepared day")
	}
	when, _ := time.ParseInLocation("2006-01-02 15:04", date+" 14:00", time.Local)
	n, _, err := a.store.dueAll(when)
	if err != nil || n != 1 || len(a.store.state.Queue) != 3 {
		t.Fatal("prepared program did not enter queue at scheduled time", err)
	}
	if n, _, _ := a.store.dueAll(when); n != 0 {
		t.Fatal("prepared program inserted twice")
	}
	if r := request(t, a, "POST", "/api/program-template", map[string]any{"action": "schedule", "id": p.ID, "date": "2000-01-01", "at": "14:00"}, "", "", true); r.Code != 400 {
		t.Fatal("past date accepted")
	}
}

func TestProgramExportRoundTripsThroughDailyTextCodes(t *testing.T) {
	a, pool, _ := folderFixture(t)
	p := saveProgramForTest(t, a, ProgramTemplate{Name: "Programa de sábado", TrackIDs: []string{"@HC", a.store.state.Tracks[0].ID, folderPrefix + pool.ID, "@PAUSA"}})
	r := request(t, a, "GET", "/api/program-template/"+p.ID+"/export.txt?at=09:15", nil, "", "", true)
	if r.Code != 200 || !strings.Contains(r.Header().Get("Content-Disposition"), "Roteiro-") || !strings.Contains(r.Body.String(), "09:15 HC, ") || !strings.Contains(r.Body.String(), "GAUCHA, PAUSA") {
		t.Fatal("export lost codes", r.Body.String())
	}
	blocks, err := parseTextPlan(r.Body.String(), "SABADO.txt", planTracks(&a.store.state), []int{6})
	if err != nil || len(blocks) != 1 || !reflect.DeepEqual(blocks[0].TrackIDs, p.TrackIDs) {
		t.Fatal("export could not be reused in daily notepad", err)
	}
}

func TestProgramReferencesProtectFilesFoldersAndRejectBadSaveAtomically(t *testing.T) {
	a, pool, _ := folderFixture(t)
	id := a.store.state.Tracks[0].ID
	p := saveProgramForTest(t, a, ProgramTemplate{Name: "Acorda Catarina", TrackIDs: []string{id, folderPrefix + pool.ID}})
	before, _ := json.Marshal(a.store.state)
	for _, body := range []map[string]any{{"action": "save", "template": ProgramTemplate{Name: p.Name, TrackIDs: []string{id}}}, {"action": "save", "template": ProgramTemplate{Name: "Inválido", TrackIDs: []string{"absent"}}}} {
		r := request(t, a, "POST", "/api/program-template", body, "", "", true)
		after, _ := json.Marshal(a.store.state)
		if r.Code != 400 || string(after) != string(before) {
			t.Fatal("invalid model partially saved")
		}
	}
	if r := request(t, a, "POST", "/api/track", map[string]any{"id": id, "remove": true}, "", "", true); r.Code != 400 {
		t.Fatal("file used by a model was deleted")
	}
	if r := request(t, a, "POST", "/api/audio-folder", map[string]any{"folder": pool, "remove": true}, "", "", true); r.Code != 400 {
		t.Fatal("pool used by a model was deleted")
	}
}

func TestStampPersistsWithEditsAndOriginalBytesStayUnchanged(t *testing.T) {
	a, tr := testApp(t)
	a.store.update(func(st *State) error { st.Tracks[1].Kind = "jingle"; return nil })
	before, _ := os.ReadFile(tr[0].Path)
	body := map[string]any{"id": tr[0].ID, "title": tr[0].Title, "artist": tr[0].Artist, "kind": "music", "duration": 10, "edit": AudioEdit{Gain: .8, In: 1, Out: 9}, "stamp": AudioStamp{TrackID: tr[1].ID, At: 2, Gain: .7, Duck: .4}}
	if r := request(t, a, "POST", "/api/track", body, "", "", true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	delete(body, "stamp")
	body["artist"] = "New name"
	request(t, a, "POST", "/api/track", body, "", "", true)
	again, err := openStore(a.store.dir)
	if err != nil || again.state.Tracks[0].Stamp == nil || again.state.Tracks[0].Stamp.At != 2 || again.state.Tracks[0].Edit.Gain != .8 {
		t.Fatal("stamp or edit lost after metadata-only change/restart", err)
	}
	after, _ := os.ReadFile(tr[0].Path)
	if string(before) != string(after) {
		t.Fatal("stamping rewrote the original file")
	}
	body["clearStamp"] = true
	request(t, a, "POST", "/api/track", body, "", "", true)
	if a.store.state.Tracks[0].Stamp != nil || a.store.state.Tracks[0].Edit == nil {
		t.Fatal("removing stamp lost independent edits")
	}
}

func TestInvalidNewStampRollsBackOmittedPointerAndAllMetadata(t *testing.T) {
	a, tr := testApp(t)
	a.store.update(func(st *State) error { st.Tracks[1].Kind = "jingle"; return nil })
	before, _ := json.Marshal(a.store.state)
	for _, stamp := range []AudioStamp{{TrackID: tr[1].ID, At: 5, Gain: 1, Duck: .5}, {TrackID: "absent", At: 0, Gain: 1, Duck: .5}, {TrackID: tr[0].ID, Gain: 1}, {TrackID: tr[1].ID, Gain: -1}, {TrackID: tr[1].ID, Gain: 1, Duck: 2}} {
		r := request(t, a, "POST", "/api/track", map[string]any{"id": tr[0].ID, "title": "Invalid change", "kind": "music", "duration": 4, "stamp": stamp}, "", "", true)
		after, _ := json.Marshal(a.store.state)
		if r.Code != 400 || string(before) != string(after) || a.store.state.Tracks[0].Stamp != nil {
			t.Fatal("invalid stamp left a new optional pointer or changed metadata")
		}
	}
	copy := tr[0]
	copy.Stamp = &AudioStamp{TrackID: tr[1].ID, At: math.NaN(), Gain: 1}
	if validateAudioStamp(&a.store.state, copy, true) == nil {
		t.Fatal("NaN stamp point accepted")
	}
}

func TestStampSourceCannotBeDeletedOrReclassifiedByFolder(t *testing.T) {
	a, tr := testApp(t)
	a.store.update(func(st *State) error {
		st.Tracks[1].Kind = "jingle"
		st.Tracks[0].Stamp = &AudioStamp{TrackID: tr[1].ID, At: .02, Gain: 1, Duck: .5}
		return nil
	})
	if r := request(t, a, "POST", "/api/track", map[string]any{"id": tr[1].ID, "remove": true}, "", "", true); r.Code != 400 {
		t.Fatal("stamp source deleted")
	}
	r := request(t, a, "POST", "/api/audio-folder", map[string]any{"folder": AudioFolder{Name: "New category", Code: "RECLASS", Path: a.store.dir, Kind: "music", Recursive: false}, "reclassify": true}, "", "", true)
	if r.Code != 400 || a.store.state.Tracks[1].Kind != "jingle" {
		t.Fatal("folder reclassification invalidated an attached stamp")
	}
}

func TestStampEventsDoNotBecomePlayedMusicAndNewRoutesNeedLocalSession(t *testing.T) {
	a, tr := testApp(t)
	for _, path := range []string{"/api/files/random", "/api/program-template"} {
		if r := request(t, a, "POST", path, map[string]any{}, "", "", false); r.Code != 401 {
			t.Fatal("unauthenticated mutation accepted")
		}
	}
	owner := "stamp-owner-unit-test"
	request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true)
	for _, action := range []string{"inicio", "fim"} {
		r := request(t, a, "POST", "/api/event", Event{Action: action, Channel: "carimbo", TrackID: tr[1].ID, Title: "Station stamp"}, "", owner, true)
		if r.Code != 200 {
			t.Fatal("stamp channel not recorded", r.Body.String())
		}
	}
	if len(a.store.state.Played) != 0 || len(a.store.state.ActivePlaybacks) != 0 {
		t.Fatal("stamp displaced main programming history")
	}
}
