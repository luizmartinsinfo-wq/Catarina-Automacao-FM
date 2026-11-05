package main

import (
	"os"
	"path/filepath"
	"testing"
	"time"
)

// The studio can be ahead of schedule. Even with the operator's preview set
// to just 1h, broadcast playout must find the next soft block after midnight.
// The preview window remains a UI preference, not a limit on continuity.
func TestR4P15MidnightRefillIgnoresShortPreviewHorizon(t *testing.T) {
	s, tracks := fixture(t)
	grade := makeTXTFolder(t, s.dir, "GRADE", "SEGUNDA", "23:00 "+tracks[0].Code+"\n")
	if err := os.WriteFile(filepath.Join(grade, "TERCA.txt"), []byte("00:20 "+tracks[1].Code+"\n"), 0600); err != nil {
		t.Fatal(err)
	}
	now := time.Date(2026, 11, 2, 23, 10, 0, 0, time.Local)
	today := s.loadTextPlan(grade, true, now)
	if today.Error != "" || len(today.Blocks) != 1 {
		t.Fatalf("today's TXT unavailable: %+v", today)
	}
	if err := s.update(func(st *State) error {
		st.Settings.TextPlanEnabled, st.Settings.TextPlanPath, st.Settings.PlanHours = true, grade, 1
		st.Runs[today.Blocks[0].ID+"/2026-11-02"] = true
		st.Queue = []Entry{{ID: "last-song-today", TrackID: tracks[0].ID, ScheduledAt: now.Add(-10 * time.Minute).Format(time.RFC3339)}}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	n, err := s.feedTXT(now)
	if err != nil || n != 1 || len(s.state.Queue) != 2 {
		t.Fatalf("missing tomorrow block while last song is on air: n=%d err=%v queue=%+v", n, err, s.state.Queue)
	}
	if next := s.state.Queue[1]; next.TrackID != tracks[1].ID || next.ScheduledAt[:10] != "2026-11-03" {
		t.Fatalf("wrong next-day sequence: %+v", next)
	}
	if window := s.planWindow(now, 1); window.Hours != 1 {
		t.Fatal("automatic continuity must not change the operator's preview preference")
	}
}

// If the last PCM drains during the ordinary 8-second cooldown, the empty
// queue must refill immediately instead of leaving the broadcaster stopped.
func TestR4P15EmptyQueueRefillsTomorrowDespiteRecentScan(t *testing.T) {
	s, tracks := fixture(t)
	grade := makeTXTFolder(t, s.dir, "GRADE", "SEGUNDA", "23:10 "+tracks[0].Code+"\n")
	if err := os.WriteFile(filepath.Join(grade, "TERCA.txt"), []byte("00:00 "+tracks[1].Code+"\n"), 0600); err != nil {
		t.Fatal(err)
	}
	now := time.Date(2026, 11, 2, 23, 45, 0, 0, time.Local)
	if err := s.update(func(st *State) error {
		st.Settings.TextPlanEnabled, st.Settings.TextPlanPath = true, grade
		st.Queue = []Entry{}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	s.lastTXTFeed = now
	n, err := s.feedTXT(now.Add(time.Second))
	if err != nil || n != 1 || len(s.state.Queue) != 1 || s.state.Queue[0].TrackID != tracks[1].ID {
		t.Fatalf("queue stayed silent despite tomorrow TXT: n=%d err=%v queue=%+v", n, err, s.state.Queue)
	}
}
