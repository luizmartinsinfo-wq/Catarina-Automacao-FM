package main

import (
	"os"
	"path/filepath"
	"testing"
)

func TestV40FolderIconsArePersistentMetadata(t *testing.T) {
	a, _ := testApp(t)
	folder := t.TempDir()
	if result := request(t, a, "POST", "/api/files/icon", map[string]string{"path": folder, "icon": "microphone"}, "", "", true); result.Code != 200 {
		t.Fatalf("cannot save icon: %d %s", result.Code, result.Body.String())
	}
	key := pathKey(folder)
	if got := a.store.state.FolderIcons[key]; got != "microphone" {
		t.Fatalf("icon not registered: %q", got)
	}
	if result := request(t, a, "POST", "/api/files/icon", map[string]string{"path": folder, "icon": "<script>"}, "", "", true); result.Code != 400 {
		t.Fatalf("untrusted markup accepted: %d", result.Code)
	}
	if got := a.store.state.FolderIcons[key]; got != "microphone" {
		t.Fatalf("invalid input modified existing icon: %q", got)
	}
	if _, err := os.Stat(filepath.Join(folder, "readme.txt")); !os.IsNotExist(err) {
		t.Fatalf("customizing a folder must not create source files: %v", err)
	}
	if result := request(t, a, "POST", "/api/files/icon", map[string]string{"path": folder, "icon": ""}, "", "", true); result.Code != 200 {
		t.Fatalf("cannot restore default: %d %s", result.Code, result.Body.String())
	}
	if _, found := a.store.state.FolderIcons[key]; found {
		t.Fatal("default restore should remove only the icon override")
	}
}
