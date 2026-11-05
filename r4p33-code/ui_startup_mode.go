package main

// Explicit UI modes keep the Qt laboratory path separate from the existing
// Chromium application and developer-only console sessions.
type uiStartupMode int

const (
	startupBrowser uiStartupMode = iota
	startupDeveloper
	startupQt
)

func chooseUIStartupMode(nativeShell, noBrowser bool) uiStartupMode {
	if nativeShell {
		return startupQt
	}
	if noBrowser {
		return startupDeveloper
	}
	return startupBrowser
}

// Neither test executable may silently open the LAB-1J database or the
// existing radio database. The two frontends also get separate test folders.
func defaultLabDataFolder(mode uiStartupMode) string {
	if mode == startupQt {
		return "CatarinaAutomacaoLAB2M"
	}
	return "CatarinaAutomacaoLAB2M_Browser"
}
