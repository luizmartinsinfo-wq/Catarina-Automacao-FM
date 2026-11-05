package main

import (
	"testing"
	"time"
)

func TestV2MR2FreshStartChoosesJustPassedMinute(t *testing.T) {
	s, err := openStore(t.TempDir())
	if err != nil {
		t.Fatal(err)
	}
	now := time.Date(2026, 10, 30, 18, 1, 35, 0, time.Local)
	grade := makeTXTFolder(t, s.dir, "GRADE", "SEXTA", "18:00 HC\n19:00 HC\n")
	if err := s.update(func(st *State) error {
		st.Settings.TextPlanEnabled = true
		st.Settings.TextPlanPath = grade
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	anchor := s.startupClockAnchor(now)
	if anchor.Hour() != 18 || anchor.Minute() != 0 {
		t.Fatalf("às 18:01 deve começar no bloco 18:00, não no 19:00: %s", anchor)
	}
	if _, err := s.alignStartupQueueAt(now, anchor); err != nil {
		t.Fatal(err)
	}
	if _, err := s.feedTXTOnStartup(now, anchor); err != nil {
		t.Fatal(err)
	}
	if len(s.state.Queue) < 2 || s.state.Queue[0].ScheduledAt[11:16] != "18:00" || s.state.Queue[1].ScheduledAt[11:16] != "19:00" {
		t.Fatalf("primeiro bloco não é o mais próximo: %+v", s.state.Queue)
	}
}

func TestV2MR2PrefersNextBlockWhenItIsCloser(t *testing.T) {
	s, err := openStore(t.TempDir())
	if err != nil {
		t.Fatal(err)
	}
	now := time.Date(2026, 10, 30, 18, 4, 12, 0, time.Local)
	grade := makeTXTFolder(t, s.dir, "GRADE", "SEXTA", "18:00 HC\n18:05 HC\n")
	if err := s.update(func(st *State) error {
		st.Settings.TextPlanEnabled, st.Settings.TextPlanPath = true, grade
		st.Queue = []Entry{{ID: "old", TrackID: "@HC", BlockID: "old-grade", ScheduledAt: now.Add(-4*time.Minute - 12*time.Second).Format(time.RFC3339)}}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	anchor := s.startupClockAnchor(now)
	if anchor.Hour() != 18 || anchor.Minute() != 4 {
		t.Fatalf("às 18:04 o bloco de 18:05 é mais próximo: %s", anchor)
	}
	if removed, err := s.alignStartupQueueAt(now, anchor); err != nil || removed != 1 {
		t.Fatalf("bloco de 18:00 deve sair da fila: removidos=%d err=%v", removed, err)
	}
	if _, err := s.feedTXTOnStartup(now, anchor); err != nil || len(s.state.Queue) == 0 || s.state.Queue[0].ScheduledAt[11:16] != "18:05" {
		t.Fatalf("abriu longe do horário atual: %+v, %v", s.state.Queue, err)
	}
}

func TestV2MR2DoesNotRewindHoursOrLateHardBlock(t *testing.T) {
	for _, tc := range []struct {
		name, grade, want string
		now               time.Time
	}{
		{"horas antigas", "08:00 HC\n19:00 HC\n", "18:10", time.Date(2026, 10, 30, 18, 10, 0, 0, time.Local)},
		{"hard vencido", "!18:00 HC\n18:30 HC\n", "18:01", time.Date(2026, 10, 30, 18, 1, 0, 0, time.Local)},
	} {
		t.Run(tc.name, func(t *testing.T) {
			s, err := openStore(t.TempDir())
			if err != nil {
				t.Fatal(err)
			}
			grade := makeTXTFolder(t, s.dir, "GRADE", "SEXTA", tc.grade)
			if err := s.update(func(st *State) error {
				st.Settings.TextPlanEnabled, st.Settings.TextPlanPath = true, grade
				return nil
			}); err != nil {
				t.Fatal(err)
			}
			anchor := s.startupClockAnchor(tc.now)
			if anchor.Format("15:04") != tc.want {
				t.Fatalf("âncora indevida: %s, esperada %s", anchor, tc.want)
			}
			if _, err := s.feedTXTOnStartup(tc.now, anchor); err != nil {
				t.Fatal(err)
			}
			for _, entry := range s.state.Queue {
				if entry.ScheduledAt[11:16] == "08:00" || (tc.name == "hard vencido" && entry.ScheduledAt[11:16] == "18:00") {
					t.Fatalf("reproduziria bloco vencido: %+v", s.state.Queue)
				}
			}
		})
	}
}
