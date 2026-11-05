package main

import (
	"encoding/json"
	"os"
	"path/filepath"
	"testing"
)

func TestV43GradeIndependentVolumeAndMigration(t *testing.T) {
	config := defaults().Settings
	if config.GradeVolume != 1 || !validSettings(config) {
		t.Fatalf("new grade volume must default to 100%%: %v", config.GradeVolume)
	}
	config.GradeVolume = 0
	if !validSettings(config) {
		t.Fatal("muted grade should be accepted")
	}
	config.GradeVolume = 1.1
	if validSettings(config) {
		t.Fatal("grade cannot exceed 100%")
	}
	legacy := defaults()
	b, err := json.Marshal(legacy)
	if err != nil {
		t.Fatal(err)
	}
	var document map[string]json.RawMessage
	if err = json.Unmarshal(b, &document); err != nil {
		t.Fatal(err)
	}
	var settings map[string]json.RawMessage
	if err = json.Unmarshal(document["settings"], &settings); err != nil {
		t.Fatal(err)
	}
	delete(settings, "gradeVolume")
	document["settings"], _ = json.Marshal(settings)
	b, _ = json.Marshal(document)
	dir := t.TempDir()
	if err := os.WriteFile(filepath.Join(dir, "cadastro.json"), b, 0600); err != nil {
		t.Fatal(err)
	}
	store, err := openStore(dir)
	if err != nil {
		t.Fatal(err)
	}
	if store.state.Settings.GradeVolume != 1 {
		t.Fatalf("upgrade silenced the existing station: %v", store.state.Settings.GradeVolume)
	}
}
