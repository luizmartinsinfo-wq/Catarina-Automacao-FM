package main

import (
	"strings"
	"testing"
	"time"
)

func TestR4P44ProgramProfileInheritsAndOverridesVoice(t *testing.T) {
	st := State{
		ProgramProfiles: []SmartProgramProfile{{
			Name: "Acorda Catarina", Presenter: "Carlos Souza",
			Guide: "Uma fala natural por bloco; nao leia os titulos.",
			PresetID: "carlos",
		}},
		TTSPresets: []TTSPreset{
			{ID: "carlos", Name: "Carlos Souza", Provider: "google", Voice: "Iapetus"},
			{ID: "outra", Name: "Outra voz", Provider: "google", Voice: "Kore"},
		},
	}
	script := SmartScript{ID: "a", Program: "Acorda Catarina", Name: "Abertura"}
	profile, ok := smartProgramProfile(&st, "acorda catarina")
	if !ok || profile.Presenter != "Carlos Souza" {
		t.Fatal("perfil nao foi localizado sem distincao entre maiusculas")
	}
	p, err := smartProgramPreset(&st, script, time.Now())
	if err != nil || p.ID != "carlos" || p.Voice != "Iapetus" {
		t.Fatalf("voz do perfil nao herdada: %+v %v", p, err)
	}
	if guide := smartProgramDirection(&st, script); !strings.Contains(guide, "Carlos Souza") ||
		!strings.Contains(guide, "Uma fala natural") || !strings.Contains(guide, "ESTE bloco") {
		t.Fatal("diretriz editorial nao foi incorporada")
	}
	script.PresetID = "outra"
	p, err = smartProgramPreset(&st, script, time.Now())
	if err != nil || p.ID != "outra" {
		t.Fatalf("voz especifica do prompt nao prevaleceu: %+v %v", p, err)
	}
	script.Program = "Chega Mais"
	if direction := smartProgramDirection(&st, script); direction != "" {
		t.Fatalf("diretriz vazou para outro programa: %q", direction)
	}
}

func TestR4P44ProfileRevisionChangesPreparedSignature(t *testing.T) {
	s := SmartScript{ID: "teste", Code: "S001", Name: "Abertura", Program: "Acorda Catarina",
		Mode: "prompt", Policy: "fresh", Text: "Crie a abertura"}
	p := TTSPreset{ID: "carlos", Provider: "google", Voice: "Iapetus"}
	before := smartCommandSignature(s, p)
	s.ProfileVersion++
	if before == smartCommandSignature(s, p) {
		t.Fatal("mudanca no perfil deveria invalidar TTS preparado")
	}
}
