package main

import (
	"fmt"
	"os"
	"path/filepath"
	"testing"
	"time"
)

func TestV1139DisabledTXTBlockStaysVisibleAndDoesNotPlay(t *testing.T) {
	a, tracks := testApp(t)
	now := time.Now()
	scheduled := now.Add(3 * time.Minute)
	if now.Day() != scheduled.Day() {
		t.Skip("teste de grade no limite da meia-noite")
	}
	dir := t.TempDir()
	file := filepath.Join(dir, weekdayNames[scheduled.Weekday()]+".txt")
	if err := os.WriteFile(file, []byte(fmt.Sprintf("%s %s\n", scheduled.Format("15:04"), tracks[0].Code)), 0600); err != nil {
		t.Fatal(err)
	}
	if err := a.store.update(func(st *State) error { st.Settings.TextPlanEnabled = true; st.Settings.TextPlanPath = dir; return nil }); err != nil {
		t.Fatal(err)
	}
	blocks := a.store.planWindow(now, 24).Blocks
	if len(blocks) == 0 {
		t.Fatal("bloco futuro ausente")
	}
	key := blocks[0].ScheduleID + "/" + scheduled.Format("2006-01-02")
	if err := a.store.update(func(st *State) error {
		st.PlanOverrides[key] = "disabled"
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	check := scheduled.Add(2 * time.Minute)
	if now.Day() != check.Day() {
		t.Skip("teste de grade no limite da meia-noite")
	}
	view := a.store.planWindow(check, 24)
	if len(view.Blocks) == 0 || !view.Blocks[0].Disabled {
		t.Fatalf("bloco desativado sumiu depois do horário: %+v", view.Blocks)
	}
	if _, err := a.store.feedTXT(check); err != nil {
		t.Fatal(err)
	}
	if len(a.store.state.Queue) != 0 {
		t.Fatal("bloco desativado entrou na programação")
	}
}

func TestR4P22RestoreOverdueDisabledBlockCannotReplay(t *testing.T) {
	a, tracks := testApp(t)
	owner := "operator-v1139-restore"
	if r := request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	now := time.Now()
	scheduled := now.Add(-1 * time.Minute)
	if now.Day() != scheduled.Day() {
		t.Skip("teste de grade no limite da meia-noite")
	}
	dir := t.TempDir()
	file := filepath.Join(dir, weekdayNames[scheduled.Weekday()]+".txt")
	if err := os.WriteFile(file, []byte(fmt.Sprintf("%s %s\n", scheduled.Format("15:04"), tracks[0].Code)), 0600); err != nil {
		t.Fatal(err)
	}
	if err := a.store.update(func(st *State) error { st.Settings.TextPlanEnabled = true; st.Settings.TextPlanPath = dir; return nil }); err != nil {
		t.Fatal(err)
	}
	blocks := a.store.planWindow(scheduled.Add(-time.Minute), 24).Blocks
	if len(blocks) == 0 {
		t.Fatal("bloco histórico não encontrado")
	}
	b := blocks[0]
	key := b.ScheduleID + "/" + scheduled.Format("2006-01-02")
	if err := a.store.update(func(st *State) error {
		st.PlanOverrides[key] = "disabled"
		st.Runs[key] = true
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	r := request(t, a, "POST", "/api/plan-block/operate", map[string]string{"action": "enable", "scheduleId": b.ScheduleID, "at": b.At, "source": b.Source}, "", owner, true)
	if r.Code != 400 {
		t.Fatalf("não pode reiniciar bloco que já passou: %d %s", r.Code, r.Body.String())
	}
	if len(a.store.state.Queue) != 0 || a.store.state.PlanOverrides[key] != "disabled" {
		t.Fatal("bloco passado deve continuar cinza e fora do playout")
	}
}
