package main

import (
	"encoding/json"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

func gradeDateFixture(t *testing.T, weekly, dated string) (string, time.Time) {
	t.Helper()
	dir := t.TempDir()
	if err := os.WriteFile(filepath.Join(dir, "DOMINGO.txt"), []byte(weekly), 0600); err != nil {
		t.Fatal(err)
	}
	if dated != "" {
		if err := os.WriteFile(filepath.Join(dir, "01-11-2026.txt"), []byte(dated), 0600); err != nil {
			t.Fatal(err)
		}
	}
	return dir, time.Date(2026, 11, 1, 7, 55, 0, 0, time.Local)
}

func TestGradeByDateOverridesWeeklyFileAndTomorrowFallsBack(t *testing.T) {
	s, _ := fixture(t)
	grade, sunday := gradeDateFixture(t, "08:00 HC\n", "08:00 VINHETA\n")
	monday := sunday.AddDate(0, 0, 1)
	if err := os.WriteFile(filepath.Join(grade, "SEGUNDA.txt"), []byte("00:20 MUSICA\n"), 0600); err != nil {
		t.Fatal(err)
	}
	file, days, err := textPlanFile(grade, sunday)
	if err != nil || filepath.Base(file) != "01-11-2026.txt" || len(days) != 1 || days[0] != 0 {
		t.Fatalf("domingo deve priorizar arquivo por data: %q, %v, %v", file, days, err)
	}
	file, days, err = textPlanFile(grade, monday)
	if err != nil || filepath.Base(file) != "SEGUNDA.txt" || len(days) != 1 || days[0] != 1 {
		t.Fatalf("segunda sem arquivo por data deve usar padrao: %q, %v, %v", file, days, err)
	}
	if err := s.update(func(st *State) error {
		st.Settings.TextPlanEnabled, st.Settings.TextPlanPath = true, grade
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	window := s.planWindow(sunday, 24)
	if len(window.Blocks) != 2 || len(window.Sources) != 2 ||
		window.Blocks[0].TrackIDs[0] != "@VINHETA" || window.Blocks[1].TrackIDs[0] != "@MUSICA" ||
		filepath.Base(window.Sources[0].File) != "01-11-2026.txt" || filepath.Base(window.Sources[1].File) != "SEGUNDA.txt" {
		t.Fatalf("preview de dois dias misturou semanal e data: %+v", window)
	}
	if _, _, err := textPlanFile(grade, sunday.AddDate(0, 0, 2)); err == nil || !strings.Contains(err.Error(), "TERCA") {
		t.Fatalf("dia sem arquivo nao deve usar o dia anterior: %v", err)
	}
}

func TestGradeDatePriorityAcrossEntireWeekAndYearBoundary(t *testing.T) {
	grade := t.TempDir()
	for _, name := range weekdayNames {
		if err := os.WriteFile(filepath.Join(grade, name+".txt"), []byte("08:00 HC\n"), 0600); err != nil {
			t.Fatal(err)
		}
	}
	for _, dateName := range []string{"02-11-2026.txt", "05-11-2026.txt", "01-01-2027.txt"} {
		if err := os.WriteFile(filepath.Join(grade, dateName), []byte("08:00 VINHETA\n"), 0600); err != nil {
			t.Fatal(err)
		}
	}
	for _, test := range []struct {
		date, chosen string
	}{
		{"01-11-2026", "DOMINGO.txt"},
		{"02-11-2026", "02-11-2026.txt"},
		{"03-11-2026", "TERCA.txt"},
		{"04-11-2026", "QUARTA.txt"},
		{"05-11-2026", "05-11-2026.txt"},
		{"06-11-2026", "SEXTA.txt"},
		{"07-11-2026", "SABADO.txt"},
		{"01-01-2027", "01-01-2027.txt"},
	} {
		t.Run(test.date, func(t *testing.T) {
			day, err := time.ParseInLocation("02-01-2006", test.date, time.Local)
			if err != nil {
				t.Fatal(err)
			}
			file, days, err := textPlanFile(grade, day)
			if err != nil || filepath.Base(file) != test.chosen || len(days) != 1 || days[0] != int(day.Weekday()) {
				t.Fatalf("esperado %s para %s; obtido %q, dias %v, erro %v", test.chosen, test.date, file, days, err)
			}
		})
	}
}

func TestGradeDateNameStrictAndExplicitDateFileCannotReplayTomorrow(t *testing.T) {
	for _, name := range []string{"01-11-2026", "02-11-2026", "31-12-2026"} {
		if _, ok := gradeDateName(name); !ok {
			t.Fatalf("data brasileira valida nao reconhecida: %s", name)
		}
	}
	for _, name := range []string{"1-11-2026", "2026-11-01", "31-02-2026", "29-02-2026", "DOMINGO", "01.11.2026"} {
		if _, ok := gradeDateName(name); ok {
			t.Fatalf("nome nao padronizado foi tratado como data: %s", name)
		}
	}
	dir, sunday := gradeDateFixture(t, "08:00 HC\n", "08:00 VINHETA\n")
	explicit := filepath.Join(dir, "01-11-2026.txt")
	if _, days, err := textPlanFile(explicit, sunday); err != nil || len(days) != 1 || days[0] != 0 {
		t.Fatalf("grade explicita de domingo invalida: %v %v", days, err)
	}
	if _, _, err := textPlanFile(explicit, sunday.AddDate(0, 0, 1)); err == nil {
		t.Fatal("grade por data de domingo foi reutilizada indevidamente na segunda")
	}
	if line, codes, ok := findTXTBlockLine("08:00 HC\n", explicit, 0, "08:00"); !ok || line != 0 || len(codes) != 1 || codes[0] != "HC" {
		t.Fatalf("editor nao reconheceu arquivo por data: %d %v %t", line, codes, ok)
	}
	if _, _, ok := findTXTBlockLine("08:00 HC\n", explicit, 1, "08:00"); ok {
		t.Fatal("editor permitiu editar o dia errado em arquivo por data")
	}
}

func TestGradeDateAppearingAndDisappearingRefreshesUnplayedQueue(t *testing.T) {
	s, _ := fixture(t)
	grade, sunday := gradeDateFixture(t, "08:00 HC\n", "")
	if err := s.update(func(st *State) error {
		st.Settings.TextPlanEnabled, st.Settings.TextPlanPath = true, grade
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	if _, err := s.scanTXT(sunday, false); err != nil {
		t.Fatal(err)
	}
	if n, err := s.feedTXT(sunday); err != nil || n != 1 || len(s.state.Queue) != 1 || s.state.Queue[0].TrackID != "@HC" {
		t.Fatalf("grade semanal inicial falhou: %d %v %+v", n, err, s.state.Queue)
	}
	dated := filepath.Join(grade, "01-11-2026.txt")
	if err := os.WriteFile(dated, []byte("08:00 VINHETA\n"), 0600); err != nil {
		t.Fatal(err)
	}
	watch, err := s.scanTXT(sunday.Add(6*time.Second), false)
	if err != nil || len(watch.Changed) == 0 || watch.Replaced != 1 {
		t.Fatalf("watcher nao detectou nova prioridade por data: %+v %v", watch, err)
	}
	if n, err := s.feedTXT(sunday.Add(6 * time.Second)); err != nil || n != 1 || len(s.state.Queue) != 1 || s.state.Queue[0].TrackID != "@VINHETA" {
		t.Fatalf("nova GRADE por data nao substituiu a semanal ainda nao tocada: %d %v %+v", n, err, s.state.Queue)
	}
	if err := os.Remove(dated); err != nil {
		t.Fatal(err)
	}
	watch, err = s.scanTXT(sunday.Add(12*time.Second), false)
	if err != nil || len(watch.Changed) == 0 || watch.Replaced != 1 {
		t.Fatalf("watcher nao detectou volta ao semanal: %+v %v", watch, err)
	}
	if n, err := s.feedTXT(sunday.Add(12 * time.Second)); err != nil || n != 1 || len(s.state.Queue) != 1 || s.state.Queue[0].TrackID != "@HC" {
		t.Fatalf("fallback ao DOMINGO nao recompôs a fila: %d %v %+v", n, err, s.state.Queue)
	}
}

func TestPlanFolderDiscoveryAcceptsDateOnlyGrade(t *testing.T) {
	a, _ := testApp(t)
	dir := filepath.Join(a.store.dir, "GRADE")
	if err := os.MkdirAll(dir, 0700); err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(filepath.Join(dir, "01-11-2026.txt"), []byte("08:00 HC\n"), 0600); err != nil {
		t.Fatal(err)
	}
	r := request(t, a, "GET", "/api/plan-folders", nil, "", "", true)
	var folders map[string]string
	if err := json.Unmarshal(r.Body.Bytes(), &folders); err != nil {
		t.Fatalf("resposta de descoberta invalida: %v %s", err, r.Body.String())
	}
	if r.Code != 200 || pathKey(folders["grade"]) != pathKey(dir) {
		t.Fatalf("pasta com grades somente por data nao reconhecida: %d %s", r.Code, r.Body.String())
	}
}
