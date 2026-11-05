package main

import (
	"testing"
	"time"
)

func TestV102CommercialFirstAndMissingRegistrationDoesNotCancelSchedule(t *testing.T) {
	s, tracks := fixture(t)
	now := time.Date(2026, 10, 23, 9, 0, 5, 0, time.Local)
	if err := s.update(func(st *State) error {
		st.Schedules = []Schedule{
			{ID: "music-first-in-config", Name: "Musical", At: "09:00", Days: []int{5}, Enabled: true, HardStart: true, TrackIDs: []string{tracks[0].ID}},
			{ID: "ads-with-missing", Name: "Comerciais", At: "09:00", Days: []int{5}, Enabled: true, BlockKind: "commercial", TrackIDs: []string{"deleted-registration", tracks[1].ID, tracks[2].ID}},
		}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	count, hard, err := s.dueWith(now, nil)
	if err != nil || count != 2 || !hard {
		t.Fatalf("blocos válidos devem entrar juntos sem falha: count=%d hard=%v err=%v", count, hard, err)
	}
	if len(s.state.Queue) != 3 || s.state.Queue[0].TrackID != tracks[1].ID || s.state.Queue[1].TrackID != tracks[2].ID || s.state.Queue[2].TrackID != tracks[0].ID {
		t.Fatalf("comercial deve entrar antes do musical, ignorando só o áudio inexistente: %#v", s.state.Queue)
	}
	if s.state.Queue[0].BlockKind != "commercial" || s.state.Queue[1].BlockKind != "commercial" {
		t.Fatal("a classificação de bloco comercial não foi preservada")
	}
}

func TestV102EmptyHardScheduleDoesNotInterruptAndDoesNotRetry(t *testing.T) {
	s, tracks := fixture(t)
	now := time.Date(2026, 10, 23, 9, 0, 5, 0, time.Local)
	if err := s.update(func(st *State) error {
		st.Queue = []Entry{{ID: "musica-atual", TrackID: tracks[0].ID}}
		st.Schedules = []Schedule{{ID: "empty-hard", Name: "Bloco removido", At: "09:00", Days: []int{5}, Enabled: true, HardStart: true, TrackIDs: []string{"deleted-registration"}}}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	count, hard, err := s.dueWith(now, nil)
	if err != nil || count != 0 || hard || len(s.state.Queue) != 1 || !s.state.Runs["empty-hard/2026-10-23"] {
		t.Fatalf("bloco vazio não pode cortar transmissão: count=%d hard=%v err=%v", count, hard, err)
	}
	count, hard, err = s.dueWith(now.Add(20*time.Second), nil)
	if err != nil || count != 0 || hard || len(s.state.Queue) != 1 {
		t.Fatal("bloco vazio não deve reentrar no relógio")
	}
}
