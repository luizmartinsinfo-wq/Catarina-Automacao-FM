package main

import "testing"

func TestQtStartupNeverOpensChromiumOrPrintsSessionURL(t *testing.T) {
	cases := []struct {
		name          string
		qt, noBrowser bool
		want          uiStartupMode
	}{
		{"aplicativo existente", false, false, startupBrowser},
		{"diagnostico sem interface", false, true, startupDeveloper},
		{"interface Qt", true, false, startupQt},
		{"Qt prevalece sobre diagnostico", true, true, startupQt},
	}
	for _, tc := range cases {
		t.Run(tc.name, func(t *testing.T) {
			if got := chooseUIStartupMode(tc.qt, tc.noBrowser); got != tc.want {
				t.Fatalf("modo inesperado: %v", got)
			}
		})
	}
}

func TestLab2MTestModesNeverReuseOriginalData(t *testing.T) {
	qt := defaultLabDataFolder(startupQt)
	browser := defaultLabDataFolder(startupBrowser)
	if qt != "CatarinaAutomacaoLAB2M" || browser != "CatarinaAutomacaoLAB2M_Browser" ||
		qt == browser || qt == "CatarinaAutomacaoLAB1J" || browser == "CatarinaAutomacaoLAB1J" ||
		qt == "CatarinaAutomacaoLAB2I" || browser == "CatarinaAutomacaoLAB2I_Browser" {
		t.Fatalf("pastas do laboratorio nao isoladas: qt=%q navegador=%q", qt, browser)
	}
	if defaultLabDataFolder(startupDeveloper) != browser {
		t.Fatal("modo de diagnostico nao preservou o isolamento")
	}
}
