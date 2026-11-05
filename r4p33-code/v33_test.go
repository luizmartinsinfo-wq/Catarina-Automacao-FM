package main

import "testing"

func TestProgramShortcutsHaveUsableAndDistinctDefaults(t *testing.T) {
	s := defaults()
	k := s.Settings.Shortcuts
	if k.Center != "T" || k.Play != "P" || k.Stop != "Ctrl+Shift+X" {
		t.Fatalf("unexpected operator defaults: %+v", k)
	}
	if err := validateKeyboardShortcuts(k); err != nil {
		t.Fatal(err)
	}
	if err := shortcutCartCollision(k, s.CartOptions); err != nil {
		t.Fatal(err)
	}
}

func TestProgramShortcutsCannotConflictWithCardsOrEachOther(t *testing.T) {
	s := defaults()
	s.Settings.Shortcuts.Center = s.Settings.Shortcuts.Play
	if validSettings(s.Settings) {
		t.Fatal("duplicate action shortcuts must be rejected")
	}
	s = defaults()
	s.Settings.Shortcuts.Play = "Ctrl+W"
	if validSettings(s.Settings) {
		t.Fatal("reserved browser shortcut must be rejected")
	}
	s = defaults()
	s.Settings.Shortcuts.Next = "F1"
	if err := shortcutCartCollision(s.Settings.Shortcuts, s.CartOptions); err == nil {
		t.Fatal("cart and programming shortcut collision should be rejected")
	}
	s.Settings.Shortcuts.Next = ""
	if err := shortcutCartCollision(s.Settings.Shortcuts, s.CartOptions); err != nil {
		t.Fatal(err)
	}
}
