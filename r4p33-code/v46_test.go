package main

import (
	"os"
	"path/filepath"
	"testing"
	"time"
)

func TestV46TomorrowAfternoonCalendarWindow(t *testing.T) {
	s, _ := fixture(t)
	grade := makeTXTFolder(t, s.dir, "GRADE", "TERCA", "11:00 HC\n")
	if err := os.WriteFile(filepath.Join(grade, "QUARTA.txt"), []byte("14:00 HC, VHT\n14:30 HC\n"), 0600); err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(filepath.Join(grade, "QUINTA.txt"), []byte("08:00 HC\n"), 0600); err != nil {
		t.Fatal(err)
	}
	if err := s.update(func(st *State) error {
		st.Settings.TextPlanEnabled = true
		st.Settings.TextPlanPath = grade
		st.Settings.PlanHours = 48
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	now := time.Date(2026, 10, 27, 10, 0, 0, 0, time.Local)
	view := s.planWindow(now, s.state.Settings.PlanHours)
	if view.Hours != 48 || len(view.Blocks) != 4 {
		t.Fatalf("programação futura incorreta: %d h, %d blocos, avisos: %v", view.Hours, len(view.Blocks), view.Warnings)
	}
	tomorrow := view.Blocks[1]
	if tomorrow.Source != "GRADE" || tomorrow.At[:16] != "2026-10-28T14:00" {
		t.Fatalf("quarta-feira às 14:00 não encontrada: %+v", tomorrow)
	}
	if len(s.state.Queue) != 0 {
		t.Fatal("a busca futura não deve antecipar os áudios na fila no ar")
	}
	if chosenPlanHours(48) != 48 || chosenPlanHours(72) != 72 || !validSettings(Settings{PlanHours: 48}) || !validSettings(Settings{PlanHours: 72}) || validSettings(Settings{PlanHours: 73}) {
		t.Fatal("configuração de 48/72 horas não passou na validação")
	}
}
