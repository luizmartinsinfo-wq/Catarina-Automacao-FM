package main

import (
	"os"
	"regexp"
	"testing"
)

func TestV56LargeFolderIconCatalogMatchesBackend(t *testing.T) {
	source, err := os.ReadFile("web/folder-icons.js")
	if err != nil {
		t.Fatal(err)
	}
	// Only actual [id, symbol, label, group] catalog entries, not UI text.
	pattern := regexp.MustCompile(`\['([A-Za-z][A-Za-z0-9]*)','[^']*','[^']*','(?:general|audio|arrows|programs|seasonal)'\]`)
	operatorIDs := map[string]bool{}
	for _, found := range pattern.FindAllStringSubmatch(string(source), -1) {
		if operatorIDs[found[1]] {
			t.Fatalf("ícone duplicado: %s", found[1])
		}
		operatorIDs[found[1]] = true
	}
	if len(operatorIDs) < 100 {
		t.Fatalf("catálogo curto: %d opções", len(operatorIDs))
	}
	for id := range operatorIDs {
		if !validFolderIconNames[id] {
			t.Errorf("ícone mostrado, mas não aceito no servidor: %s", id)
		}
	}
	for id := range validFolderIconNames {
		if !operatorIDs[id] {
			t.Errorf("ícone aceito no servidor, mas ausente no seletor: %s", id)
		}
	}
}

func TestV56FolderIconExamplesAndNativeContextMenuGuard(t *testing.T) {
	a, _ := testApp(t)
	dir := t.TempDir()
	for _, id := range []string{"arrowLeft", "arrowUpRight", "micHand", "headphones", "santa", "christmasTree"} {
		response := request(t, a, "POST", "/api/files/icon", map[string]string{"path": dir, "icon": id}, "", "", true)
		if response.Code != 200 {
			t.Fatalf("ícone %q rejeitado: %d %s", id, response.Code, response.Body.String())
		}
	}
	response := request(t, a, "POST", "/api/files/icon", map[string]string{"path": dir, "icon": "<script>"}, "", "", true)
	if response.Code != 400 {
		t.Fatal("nome de ícone não autorizado passou pela validação")
	}
	guard, err := os.ReadFile("web/browser-context-menu.js")
	if err != nil {
		t.Fatal(err)
	}
	if !regexp.MustCompile(`contextmenu.*preventDefault`).Match(guard) {
		t.Fatal("menu nativo do navegador não foi desabilitado")
	}
}
