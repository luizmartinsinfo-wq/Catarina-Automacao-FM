package main

import "testing"

func TestV38MixerPanelLayoutPreservesFourPanelLegacy(t *testing.T) {
	legacy := sampleStudioLayout()
	if err := validStudioLayout(legacy); err != nil {
		t.Fatalf("legacy layout rejected: %v", err)
	}
	five := sampleStudioLayout()
	five.Panels = append(five.Panels, PanelGeometry{ID: "mixer", X: 900, Y: 810, Width: 480, Height: 360, Z: 4})
	if err := validStudioLayout(five); err != nil {
		t.Fatalf("new five-panel layout rejected: %v", err)
	}
	missing := five
	missing.Panels = append([]PanelGeometry{}, five.Panels...)
	missing.Panels[4].ID = "player"
	if err := validStudioLayout(missing); err == nil {
		t.Fatal("duplicated panel accepted")
	}
	short := five
	short.Panels = append([]PanelGeometry{}, five.Panels...)
	short.Panels[4].Height = 80
	if err := validStudioLayout(short); err == nil {
		t.Fatal("mixer panel shorter than safe minimum accepted")
	}
}
