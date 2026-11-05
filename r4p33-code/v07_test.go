package main

import (
	"encoding/json"
	"os"
	"path/filepath"
	"reflect"
	"strings"
	"testing"
	"time"
)

func saveFolderForTest(t *testing.T, a *App, p AudioFolder) AudioFolder {
	t.Helper()
	r := request(t, a, "POST", "/api/audio-folder", map[string]any{"folder": p}, "", "", true)
	if r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	var result struct {
		Folder AudioFolder `json:"folder"`
	}
	json.Unmarshal(r.Body.Bytes(), &result)
	return result.Folder
}
func folderFixture(t *testing.T) (*App, AudioFolder, string) {
	t.Helper()
	a, _ := testApp(t)
	dir := filepath.Join(a.store.dir, "Gauchas")
	os.MkdirAll(filepath.Join(dir, "Raizes"), 0700)
	for _, name := range []string{"Gaúcho A - Música 1.wav", "Gaúcho B - Música 2.wav", "Raizes/Gaúcho C - Música 3.wav"} {
		if e := writeTone(filepath.Join(dir, filepath.FromSlash(name)), .1, 220); e != nil {
			t.Fatal(e)
		}
	}
	p := saveFolderForTest(t, a, AudioFolder{Code: "gaucha", Name: "Gaúchas", Path: dir, Kind: "music", Recursive: true})
	a.store.update(func(st *State) error { st.Settings.RepeatMinutes = 0; return nil })
	owner := "folder-owner-123456789"
	request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true)
	return a, p, owner
}
func TestFolderCodesShareUniqueNamespaceWithFilesAndRejectUnknownReferences(t *testing.T) {
	a, p, _ := folderFixture(t)
	if p.Code != "GAUCHA" || p.Count != 3 {
		t.Fatal("folder code/import failed", p)
	}
	for _, code := range []string{a.store.state.Tracks[0].Code, "GAUCHA", "PAUSA", "bad code"} {
		bad := p
		bad.ID = ""
		bad.Code = code
		r := request(t, a, "POST", "/api/audio-folder", map[string]any{"folder": bad}, "", "", true)
		if r.Code != 400 || len(a.store.state.AudioFolders) != 1 {
			t.Fatal("conflicting folder code accepted", code, r.Body.String())
		}
	}
	tr := a.store.state.Tracks[0]
	r := request(t, a, "POST", "/api/track", map[string]any{"id": tr.ID, "title": tr.Title, "artist": tr.Artist, "kind": tr.Kind, "code": "GAUCHA"}, "", "", true)
	if r.Code != 400 {
		t.Fatal("file reused folder code")
	}
	r = request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "trackIds": []string{"@PASTA:missing"}}, "", "", true)
	if r.Code != 400 {
		t.Fatal("missing pool queued")
	}
}
func TestFolderSelectionStaysInsidePoolCompletesCycleAndSurvivesRestart(t *testing.T) {
	a, p, owner := folderFixture(t)
	seen := map[string]bool{}
	last := ""
	for i := 0; i < 3; i++ {
		request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "trackIds": []string{folderPrefix + p.ID}}, "", "", true)
		r := request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
		var result struct {
			Track Track `json:"track"`
		}
		json.Unmarshal(r.Body.Bytes(), &result)
		if r.Code != 200 || !folderContains(p, result.Track.Path) || seen[result.Track.ID] {
			t.Fatal("wrong folder selection", r.Body.String())
		}
		seen[result.Track.ID] = true
		last = result.Track.ID
	}
	again, e := openStore(a.store.dir)
	if e != nil || len(again.state.AudioFolders[0].Used) != 3 {
		t.Fatal("round lost", e)
	}
	again.update(func(st *State) error {
		next, e := again.selectFolder(st, folderPrefix+p.ID, false, time.Now())
		if e != nil {
			t.Fatal(e)
		}
		if next.ID == last {
			t.Fatal("round repeated its last item immediately")
		}
		return nil
	})
}
func TestFolderDepthBoundarySyncAndPendingCodeIdentity(t *testing.T) {
	a, p, owner := folderFixture(t)
	p.Recursive = false
	p = saveFolderForTest(t, a, p)
	if p.Count != 2 {
		t.Fatal("subfolder included unexpectedly", p.Count)
	}
	sibling := p.Path + "-outras"
	os.Mkdir(sibling, 0700)
	writeTone(filepath.Join(sibling, "outro.wav"), .1, 220)
	if folderContains(p, filepath.Join(sibling, "outro.wav")) {
		t.Fatal("path prefix leaked sibling")
	}
	request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "trackIds": []string{folderPrefix + p.ID}}, "", "", true)
	p.Code = "RAIZES"
	p = saveFolderForTest(t, a, p)
	if a.store.state.Queue[0].TrackID != folderPrefix+p.ID {
		t.Fatal("code rename changed queue reference")
	}
	newPath := filepath.Join(p.Path, "Gaúcho D - Nova.wav")
	writeTone(newPath, .1, 220)
	a.store.mu.Lock()
	a.store.folderScans[p.ID] = time.Time{}
	a.store.mu.Unlock()
	// v1.13.3: the background catalog scans before playback, keeping /api/take
	// free of file I/O so that the next audio starts without a folder-scan gap.
	a.store.refreshAudioFolderCatalog(time.Now())
	r := request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
	if r.Code != 200 || a.store.state.AudioFolders[0].Count != 3 {
		t.Fatal("automatic discovery failed", r.Body.String())
	}
	found := false
	for _, tr := range a.store.state.Tracks {
		if tr.Path == newPath && tr.Code != "" {
			found = true
		}
	}
	if !found {
		t.Fatal("new audio has no stable code")
	}
}
func TestFolderJingleWaitsForBoundaryAndEmptyPoolDoesNotUseOtherFiles(t *testing.T) {
	a, p, owner := folderFixture(t)
	p.Kind = "jingle"
	p = saveFolderForTest(t, a, p)
	request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "trackIds": []string{folderPrefix + p.ID}}, "", "", true)
	r := request(t, a, "POST", "/api/take", map[string]bool{"onlyMusic": true}, "", owner, true)
	if r.Code != 409 || len(a.store.state.Queue) != 1 {
		t.Fatal("spoken folder consumed early")
	}
	r = request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
	if r.Code != 200 || len(a.store.state.Queue) != 0 || !strings.Contains(r.Body.String(), `"kind":"missing"`) {
		t.Fatal("pasta de vinhetas vazia escolheu musica fora da pasta", r.Body.String())
	}
}

func TestFolderReclassificationPreservesFileCodesAndProtectsScheduledCommercial(t *testing.T) {
	a, p, _ := folderFixture(t)
	codes := map[string]string{}
	for _, tr := range a.store.state.Tracks {
		codes[tr.ID] = tr.Code
	}
	p.Kind = "jingle"
	r := request(t, a, "POST", "/api/audio-folder", map[string]any{"folder": p, "reclassify": true}, "", "", true)
	if r.Code != 200 || a.store.state.AudioFolders[0].Count != 3 {
		t.Fatal("classification failed", r.Body.String())
	}
	target := ""
	for _, tr := range a.store.state.Tracks {
		if folderContains(p, tr.Path) {
			if tr.Kind != "jingle" || tr.Code != codes[tr.ID] {
				t.Fatal("classification changed identity", tr)
			}
			target = tr.ID
		}
	}
	a.store.update(func(st *State) error {
		for i := range st.Tracks {
			if st.Tracks[i].ID == target {
				st.Tracks[i].Kind = "commercial"
			}
		}
		return nil
	})
	saveCampaignForTest(t, a, campaignForTest(target))
	p.Kind = "music"
	r = request(t, a, "POST", "/api/audio-folder", map[string]any{"folder": p, "reclassify": true}, "", "", true)
	if r.Code != 400 || a.store.state.AudioFolders[0].Kind != "jingle" {
		t.Fatal("classification broke commercial campaign", r.Body.String())
	}
}
func TestTextPlanAcceptsFolderAndExactFileCodesTogetherAndExportsBoth(t *testing.T) {
	a, p, _ := folderFixture(t)
	tr := a.store.state.Tracks[0]
	text := "[SABADO]\n08:00 " + tr.Code + " GAUCHA VINHETA PAUSA"
	r := request(t, a, "POST", "/api/text-plan/check", map[string]string{"text": text}, "", "", true)
	if r.Code != 200 || !strings.Contains(r.Body.String(), folderPrefix+p.ID) || !strings.Contains(r.Body.String(), tr.ID) {
		t.Fatal("folder not resolved in TXT", r.Body.String())
	}
	dir := filepath.Join(a.store.dir, "Grades")
	os.Mkdir(dir, 0700)
	os.WriteFile(filepath.Join(dir, "SABADO.txt"), []byte(text), 0600)
	a.store.update(func(st *State) error { st.Settings.TextPlanEnabled = true; st.Settings.TextPlanPath = dir; return nil })
	n, _, e := a.store.dueAll(time.Date(2026, 10, 24, 8, 0, 3, 0, time.Local))
	if e != nil || n != 1 || len(a.store.state.Queue) != 4 || a.store.state.Queue[1].TrackID != folderPrefix+p.ID {
		t.Fatal("daily pool block missing", n, e)
	}
	r = request(t, a, "GET", "/api/codes.txt", nil, "", "", true)
	if !strings.Contains(r.Body.String(), "GAUCHA | PASTA:") || !strings.Contains(r.Body.String(), tr.Code) {
		t.Fatal("code export incomplete")
	}
	r = request(t, a, "POST", "/api/audio-folder", map[string]any{"folder": map[string]string{"id": p.ID}, "remove": true}, "", "", true)
	if r.Code != 400 {
		t.Fatal("queued pool deleted")
	}
}
func TestCommercialDistributionAndValidation(t *testing.T) {
	got, e := distributedTimes(5, "08:00", "18:00")
	if e != nil || !reflect.DeepEqual(got, []string{"08:00", "10:30", "13:00", "15:30", "18:00"}) {
		t.Fatal(got, e)
	}
	got, e = distributedTimes(1, "08:00", "08:00")
	if e != nil || len(got) != 1 || got[0] != "08:00" {
		t.Fatal(got, e)
	}
	for _, q := range []struct {
		n    int
		a, b string
	}{{0, "08:00", "18:00"}, {49, "08:00", "18:00"}, {5, "08:00", "08:02"}, {5, "18:00", "08:00"}, {5, "8:00", "18:00"}, {5, "08:00", "24:00"}} {
		if _, e = distributedTimes(q.n, q.a, q.b); e == nil {
			t.Fatal("invalid spread accepted", q)
		}
	}
}
func commercialFixture(t *testing.T) (*App, Track) {
	t.Helper()
	a, tr := testApp(t)
	a.store.update(func(st *State) error { st.Tracks[0].Kind = "commercial"; return nil })
	tr[0].Kind = "commercial"
	return a, tr[0]
}
func campaignForTest(id string) CommercialCampaign {
	return CommercialCampaign{Name: "Anunciante teste", TrackID: id, Times: []string{"08:00", "10:00", "12:00", "15:00", "18:00"}, Days: []int{6}, From: "2026-10-24", Until: "2026-10-31", Enabled: true}
}
func saveCampaignForTest(t *testing.T, a *App, c CommercialCampaign) CommercialCampaign {
	t.Helper()
	r := request(t, a, "POST", "/api/campaign", map[string]any{"campaign": c, "mode": "manual"}, "", "", true)
	if r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	json.Unmarshal(r.Body.Bytes(), &c)
	return c
}
func TestCommercialFiveTimesEnterDailyBlocksOnceAndPersist(t *testing.T) {
	a, tr := commercialFixture(t)
	c := saveCampaignForTest(t, a, campaignForTest(tr.ID))
	for _, at := range c.Times {
		now := scheduleTimestamp(at, time.Date(2026, 10, 24, 0, 0, 0, 0, time.Local)).Add(3 * time.Second)
		n, _, e := a.store.dueAll(now)
		if e != nil || n != 1 {
			t.Fatal("commercial missing", at, n, e)
		}
		n, _, e = a.store.dueAll(now.Add(10 * time.Second))
		if e != nil || n != 0 {
			t.Fatal("commercial duplicated in minute", at)
		}
	}
	if len(a.store.state.Queue) != 5 {
		t.Fatal("wrong insertion count")
	}
	for _, en := range a.store.state.Queue {
		if en.TrackID != tr.ID || en.BlockKind != "commercial" || !strings.HasPrefix(en.BlockName, "Bloco comercial · ") || !strings.HasPrefix(en.BlockID, "commercial/") {
			t.Fatal("wrong commercial block", en)
		}
	}
	again, e := openStore(a.store.dir)
	if e != nil || len(again.state.Campaigns) != 1 || len(again.state.Queue) != 5 {
		t.Fatal("schedule lost", e)
	}
}
func TestCommercialManualHoursNormalizeAndInvalidEditRollsBack(t *testing.T) {
	a, tr := commercialFixture(t)
	c := campaignForTest(tr.ID)
	c.Times = []string{"18:00", "8:00"}
	c = saveCampaignForTest(t, a, c)
	if !reflect.DeepEqual(c.Times, []string{"08:00", "18:00"}) {
		t.Fatal("manual hours not normalized", c.Times)
	}
	for _, times := range [][]string{{"08:00", "8:00"}, {"24:01"}, {}} {
		bad := c
		bad.Times = times
		r := request(t, a, "POST", "/api/campaign", map[string]any{"campaign": bad, "mode": "manual"}, "", "", true)
		if r.Code != 400 || len(a.store.state.Campaigns[0].Times) != 2 {
			t.Fatal("bad edit replaced valid campaign", r.Body.String())
		}
	}
	c.TrackID = a.store.state.Tracks[1].ID
	r := request(t, a, "POST", "/api/campaign", map[string]any{"campaign": c, "mode": "manual"}, "", "", true)
	if r.Code != 400 {
		t.Fatal("music used as commercial")
	}
}
func TestCommercialAutomaticPreviewDoesNotSaveAndCommitUsesSameTimes(t *testing.T) {
	a, tr := commercialFixture(t)
	c := campaignForTest(tr.ID)
	before, _ := os.ReadFile(filepath.Join(a.store.dir, "cadastro.json"))
	body := map[string]any{"campaign": c, "mode": "automatic", "count": 5, "start": "08:00", "end": "18:00", "preview": true}
	r := request(t, a, "POST", "/api/campaign", body, "", "", true)
	after, _ := os.ReadFile(filepath.Join(a.store.dir, "cadastro.json"))
	if r.Code != 200 || string(before) != string(after) || len(a.store.state.Campaigns) != 0 {
		t.Fatal("preview modified state", r.Body.String())
	}
	var preview CommercialCampaign
	json.Unmarshal(r.Body.Bytes(), &preview)
	body["preview"] = false
	r = request(t, a, "POST", "/api/campaign", body, "", "", true)
	if r.Code != 200 || !reflect.DeepEqual(a.store.state.Campaigns[0].Times, preview.Times) {
		t.Fatal("commit changed preview", r.Body.String())
	}
}
func TestCommercialRespectsDatesDaysPauseAndAlreadyInsertedRunAfterEdit(t *testing.T) {
	a, tr := commercialFixture(t)
	c := saveCampaignForTest(t, a, campaignForTest(tr.ID))
	now := time.Date(2026, 10, 24, 8, 0, 3, 0, time.Local)
	a.store.update(func(st *State) error { st.PauseHold = true; return nil })
	n, _, e := a.store.dueAll(now)
	if e != nil || n != 1 || !a.store.state.PauseHold {
		t.Fatal("scheduled commercial released PAUSA")
	}
	c.Name = "Nome atualizado"
	c = saveCampaignForTest(t, a, c)
	n, _, e = a.store.dueAll(now)
	if e != nil || n != 0 || len(a.store.state.Queue) != 1 {
		t.Fatal("edit repeated same slot")
	}
	c.Enabled = false
	c = saveCampaignForTest(t, a, c)
	n, _, _ = a.store.dueAll(now.Add(2 * time.Hour))
	if n != 0 {
		t.Fatal("disabled commercial inserted")
	}
	c.Enabled = true
	saveCampaignForTest(t, a, c)
	for _, day := range []time.Time{time.Date(2026, 10, 23, 8, 0, 0, 0, time.Local), time.Date(2026, 10, 25, 8, 0, 0, 0, time.Local), time.Date(2026, 11, 7, 8, 0, 0, 0, time.Local)} {
		n, _, _ = a.store.dueAll(day)
		if n != 0 {
			t.Fatal("outside validity/day commercial inserted", day)
		}
	}
}
func TestCommercialStillRunsWithInvalidTXTAndAppearsInNextBlock(t *testing.T) {
	a, tr := commercialFixture(t)
	saveCampaignForTest(t, a, campaignForTest(tr.ID))
	path := filepath.Join(a.store.dir, "grade.txt")
	os.WriteFile(path, []byte("[SABADO]\n08:00 HC\n08:00 MISSING"), 0600)
	a.store.update(func(st *State) error { st.Settings.TextPlanEnabled = true; st.Settings.TextPlanPath = path; return nil })
	now := time.Date(2026, 10, 24, 7, 55, 0, 0, time.Local)
	next, warning := a.store.nextUpcoming(now)
	if next == nil || next.At.Hour() != 8 || !strings.Contains(next.Name, "Comercial") || warning == "" {
		t.Fatal("upcoming commercial hidden by bad TXT", next, warning)
	}
	n, _, e := a.store.dueAll(now.Add(5 * time.Minute))
	if e != nil || n != 1 {
		t.Fatal("bad TXT stopped commercial", e)
	}
	r := request(t, a, "POST", "/api/track", map[string]any{"id": tr.ID, "remove": true}, "", "", true)
	if r.Code != 400 {
		t.Fatal("scheduled commercial removed")
	}
	r = request(t, a, "POST", "/api/track", map[string]any{"id": tr.ID, "title": tr.Title, "kind": "music"}, "", "", true)
	if r.Code != 400 {
		t.Fatal("scheduled commercial reclassified")
	}
}
