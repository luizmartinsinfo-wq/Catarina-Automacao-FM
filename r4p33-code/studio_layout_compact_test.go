package main

import "testing"

// Em notebooks, a grade de cinco paineis precisa poder ocupar apenas
// a altura real da area central, sem a janela principal rolar.
func compactStudioLayout() StudioLayout {
	return StudioLayout{Locked: false, Width: 980, Height: 420, Panels: []PanelGeometry{
		{ID: "player", X: 0, Y: 0, Width: 600, Height: 145, Z: 0},
		{ID: "mixer", X: 608, Y: 0, Width: 372, Height: 145, Z: 1},
		{ID: "queue", X: 0, Y: 153, Width: 320, Height: 267, Z: 2},
		{ID: "files", X: 328, Y: 153, Width: 390, Height: 267, Z: 3},
		{ID: "carts", X: 726, Y: 153, Width: 254, Height: 267, Z: 4},
	}}
}

func TestCompactStudioLayoutCanBeUnlockedResizedAndSaved(t *testing.T) {
	a, _ := testApp(t)
	layout := compactStudioLayout()
	if err := validStudioLayout(layout); err != nil {
		t.Fatal("layout visual do notebook foi rejeitado:", err)
	}
	if got := layoutRequest(t, a, "unlock", 0, layout); got != 200 {
		t.Fatal("desbloquear layout compacto falhou:", got)
	}
	layout.Panels[0].Height = 155
	layout.Panels[1].Height = 155
	layout.Panels[2].Y = 163
	layout.Panels[2].Height = 257
	layout.Panels[3].Y = 163
	layout.Panels[3].Height = 257
	layout.Panels[4].Y = 163
	layout.Panels[4].Height = 257
	if got := layoutRequest(t, a, "save", 1, layout); got != 200 {
		t.Fatal("redimensionar painel compacto falhou:", got)
	}
	if got := layoutRequest(t, a, "lock", 2, layout); got != 200 {
		t.Fatal("voltar a travar os paineis falhou:", got)
	}
	if got := a.store.state.StudioLayout.Height; got != 420 {
		t.Fatalf("altura do notebook nao foi preservada: %d", got)
	}
}

func TestCompactStudioLayoutRejectsTrulyTinyPanelsAndInvalidHeights(t *testing.T) {
	layout := compactStudioLayout()
	layout.Panels[0].Height = 20
	if err := validStudioLayout(layout); err == nil {
		t.Fatal("tamanho inferior ao minimo permitido passou")
	}
	layout = compactStudioLayout()
	layout.Height = 150
	if err := validStudioLayout(layout); err == nil {
		t.Fatal("altura invalida passou")
	}
	layout = compactStudioLayout()
	layout.Height = 0 // Layouts antigos sem altura preservam a validacao anterior.
	if err := validStudioLayout(layout); err == nil {
		t.Fatal("layout compacto sem identificacao do viewport passou")
	}
}
