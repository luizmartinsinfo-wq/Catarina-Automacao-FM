package main

import (
	"os"
	"path/filepath"
	"testing"
	"time"
)

func TestV1134RestartAt1450PreservesOverdueAndOrdersAllBlocks(t *testing.T) {
	st := defaults()
	makeEntry := func(id, hour, block, kind string) Entry {
		return Entry{ID: id, TrackID: "@HC", BlockID: block, BlockKind: kind, ScheduledAt: "2026-10-30T" + hour + ":00-03:00"}
	}
	st.Queue = []Entry{
		makeEntry("com-1435", "14:35", "ad-1435", "commercial"),
		makeEntry("song-1435", "14:35", "music-1435", "musical"),
		makeEntry("com-1345", "13:45", "ad-1345", "commercial"),
		makeEntry("song-1410", "14:10", "music-1410", "musical"),
		makeEntry("song-1500-a", "15:00", "music-1500", "musical"),
		makeEntry("com-1500-a", "15:00", "ad-1500", "commercial"),
		makeEntry("song-1500-b", "15:00", "music-1500", "musical"),
		makeEntry("song-1510", "15:10", "music-1510", "musical"),
	}
	sortClockQueue(&st)
	want := []string{"com-1345", "song-1410", "com-1435", "song-1435", "com-1500-a", "song-1500-a", "song-1500-b", "song-1510"}
	if len(st.Queue) != len(want) {
		t.Fatalf("fila = %+v", st.Queue)
	}
	for i, expected := range want {
		if st.Queue[i].ID != expected {
			t.Fatalf("posição %d: %s, esperado %s", i, st.Queue[i].ID, expected)
		}
	}
	// Running again cannot delete or duplicate overdue blocks.
	sortClockQueue(&st)
	if len(st.Queue) != len(want) {
		t.Fatal("retomada não é idempotente", st.Queue)
	}
}

func TestV1134ClockWatcherAlignsOnlyWhenPlaybackIdle(t *testing.T) {
	now := time.Date(2026, 10, 30, 14, 50, 0, 0, time.FixedZone("BRT", -3*3600))
	s, err := openStore(t.TempDir())
	if err != nil {
		t.Fatal(err)
	}
	old := Entry{ID: "old", TrackID: "@HC", BlockID: "txt-old/2026-10-30", BlockKind: "commercial", ScheduledAt: "2026-10-30T14:10:00-03:00"}
	next := Entry{ID: "next", TrackID: "@HC", BlockID: "txt-next/2026-10-30", BlockKind: "musical", ScheduledAt: "2026-10-30T15:00:00-03:00"}
	if err := s.update(func(st *State) error {
		st.Queue = []Entry{old, next}
		st.ActivePlaybacks["live"] = PlaybackRecord{EntryID: "live", BlockID: old.BlockID}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	if changed, err := s.alignClockQueueIfIdle(now); err != nil || changed || len(s.state.Queue) != 2 {
		t.Fatal("não pode reorganizar a reprodução ao vivo", changed, err)
	}
	if err := s.update(func(st *State) error { delete(st.ActivePlaybacks, "live"); return nil }); err != nil {
		t.Fatal(err)
	}
	if changed, err := s.alignClockQueueIfIdle(now); err != nil || changed || len(s.state.Queue) != 2 || s.state.Queue[0].ID != "old" {
		t.Fatal("fila parada não foi alinhada ao relógio", changed, err, s.state.Queue)
	}
}

func TestV1134PauseAndInterviewNeverSkipsBacklog(t *testing.T) {
	now := time.Date(2026, 10, 30, 16, 0, 0, 0, time.FixedZone("BRT", -3*3600))
	s, err := openStore(t.TempDir())
	if err != nil {
		t.Fatal(err)
	}
	if err := s.update(func(st *State) error {
		st.Queue = []Entry{
			{ID: "at1540", TrackID: "@HC", BlockID: "m1540", BlockKind: "musical", ScheduledAt: "2026-10-30T15:40:00-03:00"},
			{ID: "at1530", TrackID: "@HC", BlockID: "c1530", BlockKind: "commercial", ScheduledAt: "2026-10-30T15:30:00-03:00"},
			{ID: "at1600", TrackID: "@HC", BlockID: "m1600", BlockKind: "musical", ScheduledAt: "2026-10-30T16:00:00-03:00"},
		}
		st.PauseHold = true
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	if changed, err := s.alignClockQueueIfIdle(now); err != nil || changed {
		t.Fatalf("PAUSA deve preservar a fila: %v %v", changed, err)
	}
	if err := s.update(func(st *State) error { st.PauseHold = false; return nil }); err != nil {
		t.Fatal(err)
	}
	if changed, err := s.alignClockQueueIfIdle(now); err != nil || !changed {
		t.Fatalf("falha na organização após PAUSA: %v %v", changed, err)
	}
	want := []string{"at1530", "at1540", "at1600"}
	for i, id := range want {
		if s.state.Queue[i].ID != id {
			t.Fatalf("bloco atrasado perdido: %+v", s.state.Queue)
		}
	}
}

func TestV1134PararTudoAlignsClockAndOnlySkipsOutdatedBlocks(t *testing.T) {
	a, _ := testApp(t)
	owner := "clock-interview-operator-123"
	if r := request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	if err := a.store.update(func(st *State) error {
		st.Queue = []Entry{
			{ID: "late15", TrackID: "@HC", ScheduledAt: "2026-10-24T15:00:00-03:00", BlockID: "m15", BlockKind: "musical"},
			{ID: "late14", TrackID: "@HC", ScheduledAt: "2026-10-24T14:00:00-03:00", BlockID: "c14", BlockKind: "commercial"},
			{ID: "future", TrackID: "@HC", ScheduledAt: time.Now().Add(20 * time.Minute).Format(time.RFC3339), BlockID: "m-future", BlockKind: "musical"},
			{ID: "manual", TrackID: "@HC", Source: "Adicionado pelo locutor"},
		}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	r := request(t, a, "POST", "/api/queue", map[string]string{"action": "align-clock"}, "", owner, true)
	if r.Code != 200 || len(a.store.state.Queue) != 2 || a.store.state.Queue[0].ID != "future" || a.store.state.Queue[1].ID != "manual" {
		t.Fatalf("Parar tudo não seguiu o horário atual: %d %s %+v", r.Code, r.Body.String(), a.store.state.Queue)
	}
}

func TestV1135FreshOpenAt1552ShowsNext1600WithoutSkippingDuringPause(t *testing.T) {
	local := time.FixedZone("BRT", -3*3600)
	now := time.Date(2026, 10, 30, 15, 52, 0, 0, local)
	s, err := openStore(t.TempDir())
	if err != nil {
		t.Fatal(err)
	}
	if err := s.update(func(st *State) error {
		st.Queue = []Entry{
			{ID: "current-hour-old", TrackID: "@HC", Source: "GRADE TXT · 15:25", BlockID: "txt-1525/2026-10-30", ScheduledAt: "2026-10-30T15:25:00-03:00"},
			{ID: "mapa-future", TrackID: "@HC", Source: "MAPA TXT · 16:00", BlockID: "txt-mapa-1600/2026-10-30", BlockKind: "commercial", ScheduledAt: "2026-10-30T16:00:00-03:00"},
			{ID: "musica-future", TrackID: "@HC", Source: "GRADE TXT · 16:00", BlockID: "txt-grade-1600/2026-10-30", BlockKind: "musical", ScheduledAt: "2026-10-30T16:00:00-03:00"},
		}
		st.PauseHold = true
		st.HoldEntry = &Entry{ID: "pause", TrackID: "@PAUSA"}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	// A still-open session paused for an interview does not change the queue.
	if changed, err := s.alignClockQueueIfIdle(now); err != nil || changed || len(s.state.Queue) != 3 {
		t.Fatalf("PAUSA não deve pular: %v %v", changed, err)
	}
	// Reopening the executable is a fresh session positioned at the clock.
	removed, err := s.alignStartupQueue(now)
	if err != nil || removed != 1 || s.state.PauseHold || s.state.HoldEntry != nil || len(s.state.Queue) != 2 || s.state.Queue[0].ID != "mapa-future" || s.state.Queue[1].ID != "musica-future" {
		t.Fatalf("reinício deve começar pelo MAPA 16:00: %d %v %+v", removed, err, s.state.Queue)
	}
}

func TestV1135FreshOpenFeeds1600AheadOfEarlierTXT(t *testing.T) {
	s, err := openStore(t.TempDir())
	if err != nil {
		t.Fatal(err)
	}
	now := time.Date(2026, 10, 30, 15, 52, 0, 0, time.Local)
	grade := makeTXTFolder(t, s.dir, "GRADE", "SEXTA", "15:00 HC\n15:25 HC\n16:00 HC\n16:10 HC\n")
	mapa := makeTXTFolder(t, s.dir, "MAPA", "SEXTA", "15:00 HC\n16:00 HC\n")
	if err := os.WriteFile(filepath.Join(mapa, "MAPA.txt"), []byte("15:00 HC\n16:00 HC\n"), 0600); err != nil {
		t.Fatal(err)
	}
	if err := s.update(func(st *State) error {
		st.Settings.TextPlanEnabled = true
		st.Settings.TextPlanPath = grade
		st.Settings.MapPlanEnabled = true
		st.Settings.MapPlanPath = mapa
		st.Queue = []Entry{{ID: "old-1525", TrackID: "@HC", BlockID: "txt-past/2026-10-30", Source: "GRADE TXT · 15:25", ScheduledAt: now.Add(-27 * time.Minute).Format(time.RFC3339)}}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	if removed, err := s.alignStartupQueue(now); err != nil || removed != 1 {
		t.Fatalf("bloco 15:25 não removido: %d %v", removed, err)
	}
	if count, err := s.feedTXT(now); err != nil || count < 2 {
		t.Fatalf("TXT futuro não carregado: %d %v", count, err)
	}
	queue := s.state.Queue
	if len(queue) < 2 || queue[0].ScheduledAt[11:16] != "16:00" || queue[0].BlockKind != "commercial" || queue[1].ScheduledAt[11:16] != "16:00" || queue[1].BlockKind != "musical" {
		t.Fatalf("às 15:52 o MAPA 16:00 precisa vir antes da GRADE: %+v", queue)
	}
}

func TestV1134OperatorCannotSwapTimedBlocks(t *testing.T) {
	a, _ := testApp(t)
	owner := "clock-order-owner-123456789"
	request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true)
	if err := a.store.update(func(st *State) error {
		st.Queue = []Entry{
			{ID: "at1500", TrackID: "@HC", BlockID: "m-1500", BlockKind: "commercial", ScheduledAt: "2026-10-30T15:00:00-03:00"},
			{ID: "at1510", TrackID: "@HC", BlockID: "m-1510", BlockKind: "musical", ScheduledAt: "2026-10-30T15:10:00-03:00"},
		}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	for _, action := range []map[string]any{
		{"action": "move", "entryId": "at1510", "direction": -1},
		{"action": "reorder", "entryId": "at1510", "beforeId": "at1500"},
	} {
		result := request(t, a, "POST", "/api/queue", action, "", owner, true)
		if result.Code == 200 || a.store.state.Queue[0].ID != "at1500" {
			t.Fatalf("troca indevida de horários: %+v: %s", action, result.Body.String())
		}
	}
}
