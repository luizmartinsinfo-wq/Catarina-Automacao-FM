package main

import (
	"fmt"
	"os"
	"path/filepath"
	"testing"
	"time"
)

func TestDisabledQueueBlockKeepsPositionAndRestoresBeforeNextAudio(t *testing.T) {
	a, tracks := testApp(t)
	owner := "operator-position-test"
	if r := request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	now := time.Now()
	scheduled := now.Add(-time.Minute)
	if scheduled.Day() != now.Day() {
		t.Skip("virada de dia")
	}
	dir := t.TempDir()
	filename := filepath.Join(dir, weekdayNames[scheduled.Weekday()]+".txt")
	if err := os.WriteFile(filename, []byte(fmt.Sprintf("%s %s\n", scheduled.Format("15:04"), tracks[0].Code)), 0600); err != nil {
		t.Fatal(err)
	}
	if err := a.store.update(func(st *State) error { st.Settings.TextPlanEnabled = true; st.Settings.TextPlanPath = dir; return nil }); err != nil {
		t.Fatal(err)
	}
	blocks := a.store.planWindow(scheduled.Add(-time.Minute), 24).Blocks
	if len(blocks) == 0 {
		t.Fatal("bloco TXT ausente")
	}
	b := blocks[0]
	key := b.ScheduleID + "/" + scheduled.Format("2006-01-02")
	if err := a.store.update(func(st *State) error {
		st.Queue = []Entry{{ID: "before", TrackID: tracks[0].ID, BlockID: "before"}, {ID: "commercial", TrackID: tracks[0].ID, BlockID: key, BlockKind: b.Kind}, {ID: "after", TrackID: tracks[1].ID, BlockID: "after"}}
		st.Runs[key] = true
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	res := request(t, a, "POST", "/api/queue", map[string]string{"action": "disable-block", "blockId": key}, "", owner, true)
	if res.Code != 200 {
		t.Fatalf("desativação falhou: %s", res.Body.String())
	}
	if len(a.store.state.Queue) != 2 || a.store.state.Queue[0].ID != "before" || a.store.state.Queue[1].ID != "after" {
		t.Fatalf("áudios desativados permaneceram na reprodução: %+v", a.store.state.Queue)
	}
	anchor, ok := a.store.state.DisabledBlockAnchors[key]
	if !ok || anchor.BeforeID != "before" || anchor.AfterID != "after" || anchor.Position != 1 {
		t.Fatalf("posição do bloco não foi memorizada: %+v", anchor)
	}
	if len(anchor.Pending) != 1 || anchor.Pending[0].ID != "commercial" {
		t.Fatalf("restante real do bloco não foi preservado: %+v", anchor.Pending)
	}
	res = request(t, a, "POST", "/api/plan-block/operate", map[string]string{"action": "enable", "scheduleId": b.ScheduleID, "at": b.At, "source": b.Source}, "", owner, true)
	if res.Code != 200 {
		t.Fatalf("reativação falhou: %s", res.Body.String())
	}
	if len(a.store.state.Queue) != 3 || a.store.state.Queue[0].ID != "before" || a.store.state.Queue[1].ID != "commercial" || a.store.state.Queue[2].ID != "after" {
		t.Fatalf("bloco voltou em outra posição: %+v", a.store.state.Queue)
	}
	if _, exists := a.store.state.DisabledBlockAnchors[key]; exists {
		t.Fatal("marcador antigo permaneceu após reativação")
	}
}

func TestRestorePartiallyAiredBlockDoesNotRepeatAlreadyPlayedItems(t *testing.T) {
	a, tracks := testApp(t)
	owner := "operator-partial-block"
	if r := request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	now := time.Now()
	scheduled := now.Add(-time.Minute)
	if scheduled.Day() != now.Day() {
		t.Skip("virada de dia")
	}
	dir := t.TempDir()
	filename := filepath.Join(dir, weekdayNames[scheduled.Weekday()]+".txt")
	content := fmt.Sprintf("%s %s %s %s\n", scheduled.Format("15:04"), tracks[0].Code, tracks[1].Code, tracks[0].Code)
	if err := os.WriteFile(filename, []byte(content), 0600); err != nil {
		t.Fatal(err)
	}
	if err := a.store.update(func(st *State) error {
		st.Settings.TextPlanEnabled = true
		st.Settings.TextPlanPath = dir
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	blocks := a.store.planWindow(scheduled.Add(-time.Minute), 24).Blocks
	if len(blocks) == 0 {
		t.Fatal("bloco TXT de 3 itens ausente")
	}
	b := blocks[0]
	key := b.ScheduleID + "/" + scheduled.Format("2006-01-02")
	if err := a.store.update(func(st *State) error {
		st.Queue = []Entry{
			{ID: "pending-second", TrackID: tracks[1].ID, BlockID: key, BlockKind: b.Kind, PlanIndex: 1},
			{ID: "pending-third", TrackID: tracks[0].ID, BlockID: key, BlockKind: b.Kind, PlanIndex: 2},
			{ID: "following-block", TrackID: tracks[1].ID, BlockID: "other"},
		}
		st.Runs[key] = true
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	res := request(t, a, "POST", "/api/queue", map[string]string{"action": "disable-block", "blockId": key}, "", owner, true)
	if res.Code != 200 {
		t.Fatalf("desativação falhou: %s", res.Body.String())
	}
	if len(a.store.state.DisabledBlockAnchors[key].Pending) != 2 {
		t.Fatal("deveria guardar só os 2 arquivos ainda pendentes")
	}
	res = request(t, a, "POST", "/api/plan-block/operate", map[string]string{"action": "enable", "scheduleId": b.ScheduleID, "at": b.At, "source": b.Source}, "", owner, true)
	if res.Code != 200 {
		t.Fatalf("reativação falhou: %s", res.Body.String())
	}
	queue := a.store.state.Queue
	if len(queue) != 3 || queue[0].ID != "pending-second" || queue[1].ID != "pending-third" || queue[2].ID != "following-block" {
		t.Fatalf("reativação repetiu o primeiro áudio já tocado ou mudou a ordem: %+v", queue)
	}
}

func TestR4P22DisabledBlockCannotReplayAfterNeighbourPassed(t *testing.T) {
	a, tracks := testApp(t)
	owner := "operator-block-already-passed"
	if r := request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	now := time.Now()
	scheduled := now.Add(-time.Minute)
	if scheduled.Day() != now.Day() { t.Skip("virada de dia") }
	dir := t.TempDir()
	filename := filepath.Join(dir, weekdayNames[scheduled.Weekday()]+".txt")
	if err := os.WriteFile(filename, []byte(fmt.Sprintf("%s %s\n", scheduled.Format("15:04"), tracks[0].Code)), 0600); err != nil { t.Fatal(err) }
	if err := a.store.update(func(st *State) error { st.Settings.TextPlanEnabled=true; st.Settings.TextPlanPath=dir; return nil }); err != nil { t.Fatal(err) }
	blocks := a.store.planWindow(scheduled.Add(-time.Minute),24).Blocks
	if len(blocks)==0 { t.Fatal("bloco TXT ausente") }
	b := blocks[0]
	key := b.ScheduleID+"/"+scheduled.Format("2006-01-02")
	if err := a.store.update(func(st *State) error {
		st.Queue=[]Entry{{ID:"first",TrackID:tracks[0].ID,BlockID:"before"},{ID:"disabled",TrackID:tracks[0].ID,BlockID:key},{ID:"after",TrackID:tracks[1].ID,BlockID:"next"}}
		st.Runs[key]=true
		return nil
	}); err != nil { t.Fatal(err) }
	res := request(t,a,"POST","/api/queue",map[string]string{"action":"disable-block","blockId":key},"",owner,true)
	if res.Code!=200 { t.Fatal(res.Body.String()) }
	if err := a.store.update(func(st *State) error {
		st.Queue=nil
		st.Played=append(st.Played,PlaybackRecord{EntryID:"after",TrackID:tracks[1].ID,Status:"fim"})
		return nil
	}); err != nil { t.Fatal(err) }
	res=request(t,a,"POST","/api/plan-block/operate",map[string]string{"action":"enable","scheduleId":b.ScheduleID,"at":b.At,"source":b.Source},"",owner,true)
	if res.Code!=400 { t.Fatalf("bloco que já passou voltou à grade: %d %s",res.Code,res.Body.String()) }
	if len(a.store.state.Queue)!=0 || a.store.state.PlanOverrides[key]!="disabled" { t.Fatal("bloco passado foi reinserido indevidamente") }
}
