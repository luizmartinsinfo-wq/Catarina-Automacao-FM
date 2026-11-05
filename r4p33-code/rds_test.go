package main

import (
	"os"
	"path/filepath"
	"testing"
)

func TestRDSOnlyOnAirMusicUpdatesTXT(t *testing.T) {
	dataDir := t.TempDir()
	s, err := openStore(dataDir)
	if err != nil {
		t.Fatal(err)
	}
	if s.rdsRoot != filepath.Join(dataDir, "RDS") {
		t.Fatalf("pasta RDS inesperada: %q", s.rdsRoot)
	}
	filePath := filepath.Join(s.rdsRoot, rdsMusicFilename)
	read := func(want string) {
		t.Helper()
		got, err := os.ReadFile(filePath)
		if err != nil {
			t.Fatal(err)
		}
		if string(got) != want {
			t.Fatalf("RDS = %q, esperado %q", got, want)
		}
	}
	read("")
	s.state.Tracks = []Track{
		{ID: "musica-1", Path: filepath.Join(dataDir, "musica1.mp3"), Title: "  Canção  Brasileira\nAo Vivo ", Artist: "Banda", Kind: "music"},
		{ID: "musica-2", Path: filepath.Join(dataDir, "musica2.mp3"), Title: "Outra Música", Artist: "Artista", Kind: "music"},
		{ID: "vinheta", Path: filepath.Join(dataDir, "vinheta.mp3"), Title: "Catarina FM", Kind: "jingle"},
		{ID: "comercial", Path: filepath.Join(dataDir, "comercial.mp3"), Title: "Apoiador", Kind: "commercial"},
	}
	for _, ev := range []Event{
		{Action: "inicio", Channel: "cart", TrackID: "musica-1"},
		{Action: "inicio", Channel: "pre-escuta", TrackID: "musica-1"},
		{Action: "inicio", Channel: "programa", TrackID: "vinheta", EntryID: "vinheta-1"},
	} {
		if err := s.eventLocked(ev); err != nil {
			t.Fatal(err)
		}
		read("")
	}
	if err := s.eventLocked(Event{Action: "inicio", Channel: "programa", TrackID: "comercial", EntryID: "comercial-1"}); err != nil {
		t.Fatal(err)
	}
	read("Catarina FM 87,9 - A rádio da nossa terra")
	if err := s.eventLocked(Event{Action: "inicio", Channel: "programa", TrackID: "musica-1", EntryID: "musica-1-1"}); err != nil {
		t.Fatal(err)
	}
	read("BANDA - canção brasileira ao vivo")
	for _, ev := range []Event{
		{Action: "fim", Channel: "programa", TrackID: "musica-1", EntryID: "musica-1-1"},
		{Action: "inicio", Channel: "programa", TrackID: "vinheta", EntryID: "vinheta-2"},
	} {
		if err := s.eventLocked(ev); err != nil {
			t.Fatal(err)
		}
		read("BANDA - canção brasileira ao vivo")
	}
	s.state.Settings.RDSCommercialText = "WhatsApp da rádio: (48) 0000-0000"
	// A jingle marked as belonging to a commercial break publishes the message
	// before the first actual ad starts.
	if err := s.eventLocked(Event{Action: "inicio", Channel: "programa", TrackID: "vinheta", BlockKind: "commercial", EntryID: "vinheta-break"}); err != nil {
		t.Fatal(err)
	}
	read("WhatsApp da rádio: (48) 0000-0000")
	if err := s.eventLocked(Event{Action: "inicio", Channel: "programa", TrackID: "comercial", EntryID: "comercial-2"}); err != nil {
		t.Fatal(err)
	}
	read("WhatsApp da rádio: (48) 0000-0000")
	if err := s.eventLocked(Event{Action: "inicio", Channel: "programa", TrackID: "musica-2", EntryID: "musica-2-1"}); err != nil {
		t.Fatal(err)
	}
	read("ARTISTA - outra música")
	s.state.Settings.RDSCommercialEnabled = false
	if err := s.eventLocked(Event{Action: "inicio", Channel: "programa", TrackID: "comercial", EntryID: "comercial-3"}); err != nil {
		t.Fatal(err)
	}
	read("ARTISTA - outra música")

	// Restarting the program doesn't erase the RDS file, only the next song updates it.
	if _, err := openStore(dataDir); err != nil {
		t.Fatal(err)
	}
	read("ARTISTA - outra música")
}

func TestRDSSettingsValidation(t *testing.T) {
	s := defaults().Settings
	if !validSettings(s) {
		t.Fatal("configurações padrão com RDS inválidas")
	}
	s.RDSCommercialText = ""
	if validSettings(s) {
		t.Fatal("mensagem vazia com RDS comercial ligado foi aceita")
	}
	s.RDSCommercialEnabled = false
	if !validSettings(s) {
		t.Fatal("desativar texto comercial deveria permitir mensagem vazia")
	}
}
