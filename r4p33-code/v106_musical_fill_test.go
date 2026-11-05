package main

import (
	"os"
	"path/filepath"
	"reflect"
	"testing"
	"time"
)

func TestV106MusicalFillsGapWithoutChangingOrderOrCuttingFiles(t *testing.T) {
	st := defaults()
	st.Settings.GradeBlockMinutes = 15
	st.Settings.MapBlockMinutes = 15
	st.Settings.BlockOverrunSeconds = 60
	st.Tracks = []Track{
		{ID: "eight", Duration: 480},
		{ID: "nine", Duration: 540},
		{ID: "five", Duration: 300},
		{ID: "two", Duration: 120},
	}
	refs := []string{"eight", "nine", "five", "two", "@PAUSA", "two"}
	positions, total, discarded := txtDurationPositions(&st, refs, nil, "musical")
	if !reflect.DeepEqual(positions, []int{0, 2, 3, 4}) || total != 900 || discarded != 2 {
		t.Fatalf("GRADE deve escolher 8+5+2 min em ordem e preservar PAUSA: %v, %v, %d", positions, total, discarded)
	}
	positions, total, discarded = txtDurationPositions(&st, refs, nil, "commercial")
	if !reflect.DeepEqual(positions, []int{0, 4}) || total != 480 || discarded != 4 {
		t.Fatalf("MAPA deve preservar prefixo de anuncios, mesmo que caibam posteriores: %v, %v, %d", positions, total, discarded)
	}
	st.Settings.GradeBlockMinutes = 0
	positions, total, discarded = txtDurationPositions(&st, refs, nil, "musical")
	if len(positions) != len(refs) || total != 1560 || discarded != 0 {
		t.Fatal("limite desativado deve executar TXT completo", positions, total, discarded)
	}
}

func TestV106FutureTXTAndQueuedMusicUseSameGapFill(t *testing.T) {
	s, tracks := fixture(t)
	text := "22:10 " + tracks[0].Code + ", " + tracks[1].Code + ", " + tracks[2].Code + ", PAUSA\n"
	grade := makeTXTFolder(t, s.dir, "GRADE", "SABADO", text)
	if err := s.update(func(st *State) error {
		st.Settings.TextPlanEnabled, st.Settings.TextPlanPath = true, grade
		st.Settings.GradeBlockMinutes = 15
		st.Settings.BlockOverrunSeconds = 60
		st.Tracks[0].Duration, st.Tracks[1].Duration, st.Tracks[2].Duration = 480, 540, 300
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	now := time.Date(2026, 10, 24, 22, 5, 0, 0, time.Local)
	view := s.planWindow(now, 1)
	if len(view.Blocks) != 1 || !reflect.DeepEqual(view.Blocks[0].PlayIndices, []int{0, 2, 3}) || view.Blocks[0].PlannedSeconds != 780 || view.Blocks[0].DiscardedCount != 1 {
		t.Fatal("previa deve mostrar descarte intermediario sem reordenar", view.Blocks)
	}
	n, err := s.feedTXT(now)
	if err != nil || n != 1 || len(s.state.Queue) != 3 {
		t.Fatal("fila deve aplicar mesmo descarte da previa", n, err, s.state.Queue)
	}
	for i, wanted := range []string{tracks[0].ID, tracks[2].ID, "@PAUSA"} {
		entry := s.state.Queue[i]
		if entry.TrackID != wanted || entry.PlanIndex != i || entry.PlanLength != 3 {
			t.Fatalf("fila ou indices incoerentes no item %d: %+v", i, entry)
		}
	}
	content, err := os.ReadFile(filepath.Join(grade, "SABADO.txt"))
	if err != nil || string(content) != text {
		t.Fatal("o TXT original nunca pode ser modificado pelo descarte", err)
	}
}
