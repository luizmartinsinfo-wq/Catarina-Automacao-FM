package main

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

func TestCatarinaMapaFilesUseDateThenWeekdayThenLegacy(t *testing.T) {
	monday := time.Date(2026, 11, 2, 10, 0, 0, 0, time.Local)
	sunday := monday.AddDate(0, 0, 6)
	prepare := func(files ...string) string {
		t.Helper()
		dir := t.TempDir()
		for _, name := range files {
			if err := os.WriteFile(filepath.Join(dir, name), []byte("10:00 C011\n"), 0600); err != nil {
				t.Fatal(err)
			}
		}
		return dir
	}
	for _, tc := range []struct {
		name   string
		files  []string
		when   time.Time
		chosen string
	}{
		{"date wins", []string{"02-11-2026.txt", "SEGUNDA.txt", "SEMANA.txt", "MAPA.txt"}, monday, "02-11-2026.txt"},
		{"weekday wins", []string{"SEGUNDA.txt", "SEMANA.txt", "MAPA.txt"}, monday, "SEGUNDA.txt"},
		{"week template", []string{"SEMANA.txt", "MAPA.txt"}, monday, "SEMANA.txt"},
		{"legacy compatible", []string{"MAPA.txt"}, monday, "MAPA.txt"},
		{"sunday distinct", []string{"DOMINGO.txt", "SEMANA.txt", "MAPA.txt"}, sunday, "DOMINGO.txt"},
		{"sunday no week fallback", []string{"SEMANA.txt", "MAPA.txt"}, sunday, "MAPA.txt"},
	} {
		t.Run(tc.name, func(t *testing.T) {
			file, _, err := mapPlanFile(prepare(tc.files...), tc.when)
			if err != nil || !strings.EqualFold(filepath.Base(file), tc.chosen) {
				t.Fatalf("arquivo escolhido: %q, erro: %v, esperado: %q", file, err, tc.chosen)
			}
		})
	}
}

func TestEnablingCatarinaMapaKeepsButDoesNotExecuteLegacyCampaigns(t *testing.T) {
	st := defaults()
	st.Campaigns = []CommercialCampaign{{ID: "antigo", Name: "Anunciante antigo", Times: []string{"10:00"}, Days: []int{1}, Enabled: true}}
	if got := campaignSchedules(&st); len(got) != 1 {
		t.Fatalf("programação antiga precisa continuar recuperável sem MAPA ativo: %v", got)
	}
	st.Settings.MapPlanEnabled = true
	if got := campaignSchedules(&st); len(got) != 0 {
		t.Fatalf("o MAPA externo deve impedir inserções comerciais duplicadas: %v", got)
	}
	if len(st.Campaigns) != 1 || st.Campaigns[0].ID != "antigo" {
		t.Fatal("a migração não deve apagar campanhas anteriores")
	}
}

func TestCommercialGroupReferenceIsRecognizedAsCommercialBlock(t *testing.T) {
	st := defaults()
	if got := referenceBlockKind(&st, []string{commercialGroupPrefix + "grupo-antigo"}); got != "commercial" {
		t.Fatalf("referência de grupo comercial deve ficar fora dos agendamentos manuais com MAPA ativo: %q", got)
	}
}
