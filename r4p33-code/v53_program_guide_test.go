package main

import (
	"strings"
	"testing"
)

func TestV53WeeklyProgramGuideValidatesConflictsAndSurvivesRestart(t *testing.T) {
	valid := []ProgramSlot{{ID: "show-1", Name: "Chega Mais", At: "14:00", Days: []int{1, 2, 3, 4, 5}, Enabled: true}}
	if err := validateProgramGuide(valid); err != nil {
		t.Fatal(err)
	}
	bad := append(append([]ProgramSlot{}, valid...), ProgramSlot{ID: "show-2", Name: "Outro", At: "14:00", Days: []int{4}, Enabled: true})
	if err := validateProgramGuide(bad); err == nil {
		t.Fatal("2 programas no mesmo dia e horário devem ser rejeitados")
	}
	for _, invalid := range []ProgramSlot{
		{ID: "bad", Name: "A", At: "24:00", Days: []int{1}, Enabled: true},
		{ID: "bad", Name: "A", At: "14:60", Days: []int{1}, Enabled: true},
		{ID: "bad", Name: "A", At: "14:00", Days: []int{1, 1}, Enabled: true},
		{ID: "bad", Name: "A", At: "14:00", Days: nil, Enabled: true},
	} {
		if err := validateProgramGuide([]ProgramSlot{invalid}); err == nil {
			t.Fatalf("programação inválida aceita: %+v", invalid)
		}
	}
	dir := t.TempDir()
	s, err := openStore(dir)
	if err != nil {
		t.Fatal(err)
	}
	if err := s.update(func(st *State) error { st.Settings.ProgramGuide = valid; return nil }); err != nil {
		t.Fatal(err)
	}
	s2, err := openStore(dir)
	if err != nil || len(s2.state.Settings.ProgramGuide) != 1 || s2.state.Settings.ProgramGuide[0].Name != "Chega Mais" {
		t.Fatalf("grade semanal não foi preservada: %v %+v", err, s2.state.Settings.ProgramGuide)
	}
}

func TestV53TXTProgramMetadataDoesNotBecomeAnAudioCode(t *testing.T) {
	text := "[SEGUNDA]\n14:00 HC, VHT, MUSICA # PROGRAMA: Chega Mais\n14:30 HC, VHT # Nota livre\n"
	blocks, err := parseTextPlan(text, "MAPA.txt", nil, nil)
	if err != nil {
		t.Fatal(err)
	}
	if len(blocks) != 2 || blocks[0].ProgramName != "Chega Mais" || blocks[1].ProgramName != "" || len(blocks[0].TrackIDs) != 3 {
		t.Fatalf("comentário de programa não interpretado corretamente: %+v", blocks)
	}
	if !strings.Contains(rewriteTXTLine("14:00 HC, VHT, MUSICA # PROGRAMA: Chega Mais", []string{"HC", "MUSICA"}, false), "# PROGRAMA: Chega Mais") {
		t.Fatal("o editor de blocos TXT não preservou o nome do programa")
	}
	if blocks[0].At != "14:00" || blocks[0].Days[0] != 1 {
		t.Fatal("comentário alterou os horários ou os dias de programação")
	}
}
