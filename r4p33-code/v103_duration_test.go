package main

import (
	"os"
	"path/filepath"
	"reflect"
	"testing"
	"time"
)

func TestV103DurationLimitIncludesWholeFinalAudioAndKeepsPause(t *testing.T) {
	st := defaults()
	st.Settings.GradeBlockMinutes = 15
	st.Settings.MapBlockMinutes = 5
	st.Tracks = []Track{
		{ID: "intro", Duration: 240},
		{ID: "song", Duration: 280},
		{ID: "last", Duration: 440},
		{ID: "extra", Duration: 120},
		{ID: "ad1", Duration: 100},
		{ID: "ad2", Duration: 120},
		{ID: "ad3", Duration: 140},
	}
	refs := []string{"intro", "song", "last", "extra", "@PAUSA", "extra"}
	positions, seconds, removed := txtDurationPositions(&st, refs, nil, "musical")
	if !reflect.DeepEqual(positions, []int{0, 1, 2, 4}) || seconds != 960 || removed != 2 {
		t.Fatalf("deve tocar 16 min inteiros, descartar excedentes e preservar PAUSA: %v, %.1f, %d", positions, seconds, removed)
	}
	positions, seconds, removed = txtDurationPositions(&st, []string{"ad1", "ad2", "ad3", "ad1"}, nil, "commercial")
	if !reflect.DeepEqual(positions, []int{0, 1, 2}) || seconds != 360 || removed != 1 {
		t.Fatalf("MAPA deve tolerar 60 s extras sem cortar comerciais: %v, %.1f, %d", positions, seconds, removed)
	}
	st.Settings.GradeBlockMinutes = 0
	positions, _, removed = txtDurationPositions(&st, refs, nil, "musical")
	if len(positions) != len(refs) || removed != 0 {
		t.Fatal("limite zero deve preservar a GRADE original")
	}
	st.Settings.GradeBlockMinutes = 15
	st.Tracks = []Track{{ID: "long", Duration: 1100}, {ID: "after", Duration: 60}}
	positions, _, removed = txtDurationPositions(&st, []string{"long", "after"}, nil, "musical")
	if !reflect.DeepEqual(positions, []int{0}) || removed != 1 {
		t.Fatal("um único áudio mais longo nunca pode ser cortado ou suprimido", positions)
	}
	st.Tracks[0] = Track{ID: "long", Duration: 1200, Edit: &AudioEdit{Gain: 1, In: 100, Out: 900}}
	positions, seconds, _ = txtDurationPositions(&st, []string{"long", "after"}, nil, "musical")
	if len(positions) != 2 || seconds != 860 {
		t.Fatal("duração estimada deve respeitar edições de áudio existentes", positions, seconds)
	}
}

func TestV103TXTPreviewAndSoftQueueRespectLimitsWithoutEditingFile(t *testing.T) {
	s, tr := fixture(t)
	gradeText := "22:10 " + tr[0].Code + ", " + tr[1].Code + ", " + tr[2].Code + ", " + tr[0].Code + ", PAUSA, " + tr[1].Code + "\n"
	grade := makeTXTFolder(t, s.dir, "GRADE", "SABADO", gradeText)
	if e := s.update(func(st *State) error {
		st.Settings.TextPlanEnabled, st.Settings.TextPlanPath = true, grade
		st.Settings.GradeBlockMinutes = 15
		st.Settings.BlockOverrunSeconds = 60
		st.Tracks[0].Duration = 240
		st.Tracks[1].Duration = 280
		st.Tracks[2].Duration = 440
		return nil
	}); e != nil {
		t.Fatal(e)
	}
	now := time.Date(2026, 10, 24, 22, 5, 0, 0, time.Local)
	view := s.planWindow(now, 1)
	if len(view.Blocks) != 1 || !reflect.DeepEqual(view.Blocks[0].PlayIndices, []int{0, 1, 2, 4}) || view.Blocks[0].DiscardedCount != 2 || view.Blocks[0].PlannedSeconds != 960 {
		t.Fatal("prévia deve conservar todos os códigos mas indicar os descartados", view.Blocks)
	}
	count, err := s.feedTXT(now)
	if err != nil || count != 1 || len(s.state.Queue) != 4 {
		t.Fatal("fila antecipada não respeitou o limite", count, err, s.state.Queue)
	}
	for i, expected := range []string{tr[0].ID, tr[1].ID, tr[2].ID, "@PAUSA"} {
		q := s.state.Queue[i]
		if q.TrackID != expected || q.PlanIndex != i || q.PlanLength != 4 {
			t.Fatalf("item %d ou posição de reconciliação incorretos: %+v", i, q)
		}
	}
	bytes, err := os.ReadFile(filepath.Join(grade, "SABADO.txt"))
	if err != nil || string(bytes) != gradeText || s.state.Tracks[2].Duration != 440 {
		t.Fatal("TXT ou duração de gravação original foi alterado", err, string(bytes))
	}
}

func TestV103HardGradeAndMAPALimitsAndPriority(t *testing.T) {
	s, tr := fixture(t)
	grade := makeTXTFolder(t, s.dir, "GRADE", "SABADO", "!22:30 "+tr[0].Code+", "+tr[1].Code+", "+tr[2].Code+", "+tr[0].Code+"\n")
	mapDir := makeTXTFolder(t, s.dir, "MAPA", "MAPA", "!22:30 "+tr[0].Code+", "+tr[1].Code+", "+tr[2].Code+"\n")
	if err := s.update(func(st *State) error {
		st.Settings.TextPlanEnabled, st.Settings.TextPlanPath = true, grade
		st.Settings.MapPlanEnabled, st.Settings.MapPlanPath = true, mapDir
		st.Settings.GradeBlockMinutes = 15
		st.Settings.MapBlockMinutes = 5
		st.Settings.BlockOverrunSeconds = 60
		st.Tracks[0].Duration, st.Tracks[1].Duration, st.Tracks[2].Duration = 240, 280, 440
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	now := time.Date(2026, 10, 24, 22, 30, 0, 0, time.Local)
	count, hard, err := s.dueAll(now)
	if err != nil || count != 2 || !hard {
		t.Fatal("hard GRADE/MAPA", count, hard, err)
	}
	queue := s.state.Queue
	if len(queue) != 4 || queue[0].BlockKind != "commercial" || queue[0].TrackID != tr[0].ID || queue[1].BlockKind != "musical" || queue[3].TrackID != tr[2].ID {
		t.Fatal("MAPA deve vir antes da GRADE, ambos limitados", queue)
	}
	if !validSettings(s.state.Settings) || validSettings(Settings{GradeBlockMinutes: 181}) || validSettings(Settings{MapBlockMinutes: -1}) || validSettings(Settings{BlockOverrunSeconds: 301}) {
		t.Fatal("validação dos limites TXT incorreta")
	}
}

func TestV103ChangingLimitRefreshesOnlyUntouchedTXTBlocks(t *testing.T) {
	s, tr := fixture(t)
	grade := makeTXTFolder(t, s.dir, "GRADE", "SABADO", "22:10 "+tr[0].Code+", "+tr[1].Code+", "+tr[2].Code+", "+tr[0].Code+"\n")
	if err := s.update(func(st *State) error {
		st.Settings.TextPlanEnabled, st.Settings.TextPlanPath = true, grade
		st.Tracks[0].Duration, st.Tracks[1].Duration, st.Tracks[2].Duration = 240, 280, 440
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	now := time.Date(2026, 10, 24, 22, 5, 0, 0, time.Local)
	if n, err := s.feedTXT(now); err != nil || n != 1 || len(s.state.Queue) != 4 {
		t.Fatal("preload sem limite", n, err)
	}
	if err := s.update(func(st *State) error { st.Settings.GradeBlockMinutes = 10; return nil }); err != nil {
		t.Fatal(err)
	}
	replaced, err := s.reconcileTXTQueue(now, s.state.Settings, true)
	if err != nil || replaced != 1 || len(s.state.Queue) != 2 || s.state.Queue[0].PlanLength != 2 {
		t.Fatal("novo limite deve atualizar bloco ainda não iniciado", replaced, err, s.state.Queue)
	}
	if err := s.update(func(st *State) error { st.Settings.GradeBlockMinutes = 0; return nil }); err != nil {
		t.Fatal(err)
	}
	replaced, err = s.reconcileTXTQueue(now, s.state.Settings, true)
	if err != nil || replaced != 1 || len(s.state.Queue) != 4 {
		t.Fatal("desativar limite deve restaurar blocos intactos", replaced, err, s.state.Queue)
	}
	active := s.state.Queue[0].ID
	if err := s.update(func(st *State) error {
		st.ActivePlaybacks[active] = PlaybackRecord{EntryID: active}
		st.Settings.GradeBlockMinutes = 10
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	replaced, err = s.reconcileTXTQueue(now, s.state.Settings, true)
	if err != nil || replaced != 0 || len(s.state.Queue) != 4 || s.state.Queue[0].ID != active {
		t.Fatal("bloco iniciado nunca pode ser encurtado por ajuste", replaced, err, s.state.Queue)
	}
}
