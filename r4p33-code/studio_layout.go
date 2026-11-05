package main

import (
	"errors"
	"net/http"
)

type PanelGeometry struct {
	ID     string `json:"id"`
	X      int    `json:"x"`
	Y      int    `json:"y"`
	Width  int    `json:"width"`
	Height int    `json:"height"`
	Z      int    `json:"z"`
}
type StudioLayout struct {
	Revision int64           `json:"revision"`
	Locked   bool            `json:"locked"`
	Width    int             `json:"width"`
	Height   int             `json:"height,omitempty"`
	Panels   []PanelGeometry `json:"panels"`
}

func defaultStudioLayout() StudioLayout { return StudioLayout{Locked: true, Panels: []PanelGeometry{}} }

func validStudioLayout(layout StudioLayout) error {
	if layout.Revision < 0 || layout.Revision > 1<<53 {
		return errors.New("versão do layout inválida")
	}
	if layout.Height < 0 || layout.Height > 12000 || (layout.Height > 0 && layout.Height < 180) {
		return errors.New("altura da área do Estúdio inválida")
	}
	if len(layout.Panels) == 0 {
		if layout.Width != 0 || layout.Height != 0 || !layout.Locked {
			return errors.New("o layout padrão deve estar travado")
		}
		return nil
	}
	if (len(layout.Panels) != 4 && len(layout.Panels) != 5) || layout.Width < 280 || layout.Width > 12000 {
		return errors.New("informe todos os painéis e uma largura válida para o Estúdio")
	}
	minimums := map[string][2]int{"player": {280, 220}, "mixer": {280, 250}, "queue": {250, 300}, "files": {280, 340}, "carts": {220, 280}}
	// Four-panel layouts saved by earlier versions must stay readable. New
	// layouts include the mixer as a separate movable fifth panel.
	if len(layout.Panels) == 4 {
		delete(minimums, "mixer")
	}
	seen, zs := map[string]bool{}, map[int]bool{}
	for _, p := range layout.Panels {
		min, ok := minimums[p.ID]
		// A interface adapta os mínimos ao tamanho da janela. Validar com os
		// mesmos limites evita rejeitar um layout perfeitamente visível num
		// notebook e, depois, deixar todos os módulos sem movimentação.
		minWidth := min[0]
		if viewportMinimum := max(175, layout.Width/4); viewportMinimum < minWidth {
			minWidth = viewportMinimum
		}
		minHeight := min[1]
		if layout.Height > 0 {
			if viewportMinimum := max(86, layout.Height*16/100); viewportMinimum < minHeight {
				minHeight = viewportMinimum
			}
		}
		if !ok || seen[p.ID] || p.X < 0 || p.Y < 0 || p.Width < minWidth || p.Height < minHeight || p.Width > layout.Width || p.X > layout.Width-p.Width || p.Height > 10000 || p.Y > 10000-p.Height || p.Z < 0 || p.Z >= len(layout.Panels) || zs[p.Z] {
			return errors.New("posição, tamanho ou identificação de painel inválidos")
		}
		seen[p.ID] = true
		zs[p.Z] = true
	}
	if len(seen) != len(minimums) {
		return errors.New("faltam painéis obrigatórios no layout")
	}
	return nil
}

func (a *App) studioLayout(w http.ResponseWriter, r *http.Request) {
	var q struct {
		Action           string       `json:"action"`
		Layout           StudioLayout `json:"layout"`
		ExpectedRevision int64        `json:"expectedRevision"`
	}
	if !decode(w, r, &q) {
		return
	}
	conflict := false
	var result StudioLayout
	err := a.store.update(func(st *State) error {
		previous := st.StudioLayout
		if q.ExpectedRevision != previous.Revision {
			conflict = true
			return errors.New("o layout foi alterado em outra janela; recarregue os painéis antes de ajustar")
		}
		candidate := q.Layout
		switch q.Action {
		case "unlock":
			candidate.Locked = false
		case "save":
			if previous.Locked {
				return errors.New("destrave os painéis antes de mover ou redimensionar")
			}
			candidate.Locked = false
		case "lock":
			if previous.Locked {
				candidate = previous
			}
			candidate.Locked = true
		case "reset":
			candidate = defaultStudioLayout()
		default:
			return errors.New("ação de layout inválida")
		}
		candidate.Revision = previous.Revision + 1
		if err := validStudioLayout(candidate); err != nil {
			return err
		}
		st.StudioLayout = candidate
		result = candidate
		return nil
	})
	if err != nil {
		status := 400
		if conflict {
			status = 409
		}
		fail(w, err, status)
		return
	}
	send(w, map[string]any{"layout": result})
}
