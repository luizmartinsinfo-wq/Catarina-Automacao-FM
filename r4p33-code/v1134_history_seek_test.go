package main

import (
	"encoding/json"
	"os"
	"path/filepath"
	"testing"
	"time"
)

func TestV1134InterviewBacklogFeedsMissedTXTInChronologicalOrder(t *testing.T) {
	s, _ := fixture(t)
	grade := makeTXTFolder(t, s.dir, "GRADE", "DOMINGO", "22:05 HC\n!22:10 HC\n22:15 HC\n")
	if err := s.update(func(st *State) error {
		st.Settings.TextPlanEnabled = true
		st.Settings.TextPlanPath = grade
		st.Queue = []Entry{{ID: "held-2205", TrackID: "@HC", BlockID: "txt-original/2026-10-25", BlockKind: "musical", ScheduledAt: time.Date(2026, 10, 25, 22, 5, 0, 0, time.Local).Format(time.RFC3339)}}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	now := time.Date(2026, 10, 25, 22, 40, 0, 0, time.Local)
	firstBlock := s.planWindow(time.Date(2026, 10, 25, 22, 5, 0, 0, time.Local), 2).Blocks[0]
	if err := s.update(func(st *State) error {
		st.Queue[0].BlockID = firstBlock.ScheduleID + "/2026-10-25"
		st.Runs[st.Queue[0].BlockID] = true
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	// The existing 22:05 remains at the front. Missed 22:10 (! hard) and 22:15
	// are legitimate delayed blocks and must not disappear on an interview.
	count, err := s.feedTXT(now)
	if err != nil || count != 2 {
		t.Fatalf("late TXT catchup: count=%d err=%v queue=%+v", count, err, s.state.Queue)
	}
	if len(s.state.Queue) != 3 || s.state.Queue[0].ID != "held-2205" || s.state.Queue[1].ScheduledAt[11:16] != "22:10" || s.state.Queue[2].ScheduledAt[11:16] != "22:15" {
		t.Fatalf("delayed blocks skipped or unordered: %+v", s.state.Queue)
	}
}

func TestV1134HistoryCanFindAndRestartPastTXTOnlyWhileStopped(t *testing.T) {
	a, tracks := testApp(t)
	owner := "operator-history-123456789"
	if r := request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	day := time.Now().In(time.Local).AddDate(0, 0, -1)
	when := time.Date(day.Year(), day.Month(), day.Day(), 8, 30, 0, 0, time.Local)
	dir := t.TempDir()
	path := filepath.Join(dir, weekdayNames[when.Weekday()]+".txt")
	original := "08:30 " + tracks[0].Code + "\n08:50 " + tracks[1].Code + "\n"
	if err := os.WriteFile(path, []byte(original), 0600); err != nil {
		t.Fatal(err)
	}
	if err := a.store.update(func(st *State) error {
		st.Settings.TextPlanEnabled = true
		st.Settings.TextPlanPath = dir
		st.Queue = []Entry{{ID: "future", TrackID: "@HC", BlockID: "txt-future/" + time.Now().Format("2006-01-02"), ScheduledAt: time.Now().Add(30 * time.Minute).Format(time.RFC3339), BlockKind: "musical"}}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	date := when.Format("2006-01-02")
	view := a.store.planWindowIncludingRuns(when, 24, true)
	if len(view.Blocks) != 2 {
		t.Fatalf("histórico não mostrou todos os horários: %+v", view)
	}
	first := view.Blocks[0]
	if err := a.store.update(func(st *State) error { st.Runs[first.ScheduleID+"/"+date] = true; return nil }); err != nil {
		t.Fatal(err)
	}
	if view := a.store.planWindowIncludingRuns(when, 24, true); len(view.Blocks) != 2 {
		t.Fatal("a busca histórica não pode ocultar blocos já executados")
	}
	r := request(t, a, "GET", "/api/plan-day?date="+date, nil, "", owner, true)
	var response PlanWindow
	if r.Code != 200 || json.Unmarshal(r.Body.Bytes(), &response) != nil || len(response.Blocks) != 2 {
		t.Fatalf("busca retroativa indisponível: %d %s", r.Code, r.Body.String())
	}
	start := map[string]string{"action": "start", "scheduleId": first.ScheduleID, "at": first.At, "source": first.Source}
	if err := a.store.update(func(st *State) error { st.ActivePlaybacks["live"] = PlaybackRecord{EntryID: "live"}; return nil }); err != nil {
		t.Fatal(err)
	}
	r = request(t, a, "POST", "/api/plan-block/operate", start, "", owner, true)
	if r.Code == 200 {
		t.Fatal("retorno ao passado não pode funcionar durante a reprodução")
	}
	if err := a.store.update(func(st *State) error { delete(st.ActivePlaybacks, "live"); return nil }); err != nil {
		t.Fatal(err)
	}
	r = request(t, a, "POST", "/api/plan-block/operate", start, "", owner, true)
	if r.Code != 200 || len(a.store.state.Queue) != 2 || a.store.state.Queue[0].ScheduledAt != first.At || a.store.state.Queue[1].ID != "future" {
		t.Fatalf("não conseguiu voltar para 08:30 preservando próximo bloco: %d %s %+v", r.Code, r.Body.String(), a.store.state.Queue)
	}
	if bytes, err := os.ReadFile(path); err != nil || string(bytes) != original {
		t.Fatal("um retorno manual modificou o TXT original")
	}
}
