package main

import (
	"crypto/sha256"
	"encoding/hex"
	"errors"
	"fmt"
	"net/http"
	"os"
	"path/filepath"
	"reflect"
	"slices"
	"strings"
	"time"
)

// An operator's changes live only in Store memory; they are never part of
// state.json, GRADE TXT or MAPA TXT. Restart/reloading the original program
// discards these edits. The source file's revision invalidates stale edits.
type livePlanEdit struct {
	Source       string
	File         string
	BaseRevision string
	Revision     string
	Codes        []string
	References   []string
	Selected     []string
}

func (e livePlanEdit) clone() livePlanEdit {
	e.Codes = append([]string{}, e.Codes...)
	e.References = append([]string{}, e.References...)
	e.Selected = append([]string{}, e.Selected...)
	return e
}

// Called only when Store.mu is already held by State.update/dueWithPreference.
func (s *Store) livePlanChoicesLocked(key string, references []string) ([]string, bool) {
	edit, ok := s.livePlanEdits[key]
	if !ok || !reflect.DeepEqual(references, edit.References) || len(edit.Selected) != len(references) {
		return nil, false
	}
	return append([]string{}, edit.Selected...), true
}

func livePlanRevision(base string, codes, choices []string) string {
	hash := sha256.Sum256([]byte(base + "\x00" + strings.Join(codes, "\x00") + "\x01" + strings.Join(choices, "\x00")))
	return hex.EncodeToString(hash[:])
}

// Replace only the prospective in-memory sequence for this single civil day.
// Never write, back up or rename the official TXT: Maker/Mapa own those files.
func (a *App) editLivePlanBlock(w http.ResponseWriter, r *http.Request) {
	if !a.requireLease(w, r) {
		return
	}
	var q struct {
		Action         string   `json:"action"`
		Source         string   `json:"source"`
		At             string   `json:"at"`
		Revision       string   `json:"revision"`
		LiveRevision   string   `json:"liveRevision"`
		Codes          []string `json:"codes"`
		ChosenTrackIDs []string `json:"chosenTrackIds"`
		HardStart      *bool    `json:"hardStart"`
	}
	if !decode(w, r, &q) {
		return
	}
	when, err := time.Parse(time.RFC3339, q.At)
	if err != nil || (q.Source != "GRADE" && q.Source != "MAPA") || q.Revision == "" ||
		(q.Action != "" && q.Action != "reset") || len(q.Codes) > 250 ||
		(q.Action != "reset" && q.Codes == nil) {
		fail(w, errors.New("edição temporária inválida; atualize a grade"), 400)
		return
	}
	if !when.After(time.Now().Add(5 * time.Second)) {
		fail(w, errors.New("este horário já está entrando em execução; edite os áudios diretamente na fila"), 409)
		return
	}
	for i, code := range q.Codes {
		q.Codes[i] = normalizedCode(code)
		if !txtEditableCode.MatchString(q.Codes[i]) {
			fail(w, fmt.Errorf("código inválido na posição %d", i+1), 400)
			return
		}
	}
	if len(strings.Join(q.Codes, ", ")) > 8000 {
		fail(w, errors.New("o bloco ultrapassou o limite de tamanho"), 400)
		return
	}
	// Serialized with normal TXT refresh/feeder; no disk mutation is done.
	a.store.planWriteMu.Lock()
	defer a.store.planWriteMu.Unlock()

	var current PlanWindowBlock
	found := false
	for _, candidate := range a.store.planWindow(time.Now(), 24).Blocks {
		if candidate.Source == q.Source && candidate.At == q.At && candidate.Revision == q.Revision {
			current, found = candidate, true
			break
		}
	}
	if !found || current.Disabled || current.Removed {
		fail(w, errors.New("bloco não disponível na grade futura; atualize a programação"), 409)
		return
	}
	if q.LiveRevision == "" || current.LiveRevision != q.LiveRevision {
		fail(w, errors.New("o bloco foi alterado em outra operação; atualize antes de continuar"), 409)
		return
	}
	if q.HardStart != nil && *q.HardStart != current.Hard {
		fail(w, errors.New("o horário fixo pertence ao TXT original; ajuste no Catarina Maker ou Mapa"), 400)
		return
	}
	key := current.ScheduleID + "/" + when.Format("2006-01-02")
	data, err := os.ReadFile(current.File)
	if err != nil || txtRevision(data) != current.Revision {
		fail(w, errors.New("o TXT oficial mudou; recarregue a grade antes de editar"), 409)
		return
	}
	if q.Action == "reset" {
		a.store.mu.Lock()
		delete(a.store.livePlanEdits, key)
		a.store.lastTXTFeed = time.Time{}
		a.store.mu.Unlock()
		send(w, map[string]any{"ok": true, "reset": true, "temporary": false})
		return
	}
	index, _, ok := findTXTBlockLine(string(data), current.File, int(when.Weekday()), when.Format("15:04"))
	if !ok {
		fail(w, errors.New("o bloco não existe mais no TXT oficial"), 409)
		return
	}
	lines := strings.Split(string(data), "\n")
	lines[index] = rewriteTXTLine(lines[index], q.Codes, current.Hard)
	fileText := strings.Join(lines, "\n")

	a.store.mu.Lock()
	settings := a.store.state.Settings
	catalog := planTracks(&a.store.state)
	choicesState := State{
		Tracks: append([]Track{}, a.store.state.Tracks...),
		AudioFolders: append([]AudioFolder{}, a.store.state.AudioFolders...),
		CommercialGroups: append([]CommercialGroup{}, a.store.state.CommercialGroups...),
		Settings: settings,
		PlanChoicePins: make(map[string]PlanChoicePin, len(a.store.state.PlanChoicePins)),
	}
	for k, pin := range a.store.state.PlanChoicePins {
		choicesState.PlanChoicePins[k] = pin
	}
	a.store.mu.Unlock()
	var defaultDays []int
	if q.Source == "GRADE" {
		_, defaultDays, err = textPlanFile(settings.TextPlanPath, when)
	} else {
		_, defaultDays, err = mapPlanFile(settings.MapPlanPath, when)
	}
	if err != nil {
		fail(w, err, 409)
		return
	}
	schedules, err := parseTextPlan(fileText, current.File, catalog, defaultDays)
	if err != nil {
		fail(w, fmt.Errorf("a alteração não pode ser executada: %w", err), 400)
		return
	}
	refs := []string{}
	matched := false
	for _, block := range schedules {
		if block.ID == current.ScheduleID && block.At == when.Format("15:04") && slices.Contains(block.Days, int(when.Weekday())) {
			refs = append(refs, block.TrackIDs...)
			matched = true
			break
		}
	}
	if !matched {
		fail(w, errors.New("o horário desapareceu da programação temporária"), 409)
		return
	}
	// An empty block is allowed: it contributes no items to on-air playout.
	if len(q.Codes) == 0 {
		refs = []string{}
	}
	if q.ChosenTrackIDs != nil && len(q.ChosenTrackIDs) != len(q.Codes) {
		fail(w, errors.New("a seleção dos áudios não corresponde à lista editada"), 409)
		return
	}
	kind := "musical"
	if q.Source == "MAPA" {
		kind = "commercial"
	}
	for _, ref := range refs {
		if err := checkGradePlacement(&choicesState, kind, ref); err != nil {
			fail(w, err, 400)
			return
		}
	}
	selected := pinnedTXTChoices(&choicesState, refs, current.ScheduleID, when.Format("2006-01-02"), map[string][]Track{})
	type pair struct{ ref, selected string }
	existing := map[pair]int{}
	for i, ref := range current.TrackIDs {
		choice := ""
		if i < len(current.ChosenTrackIDs) {
			choice = current.ChosenTrackIDs[i]
		}
		existing[pair{ref, choice}]++
	}
	if q.ChosenTrackIDs != nil {
		for i, selectedID := range q.ChosenTrackIDs {
			if selectedID == "" {
				continue
			}
			p := pair{refs[i], selectedID}
			if existing[p] == 0 {
				fail(w, errors.New("a música escolhida mudou durante a edição; recarregue o bloco"), 409)
				return
			}
			existing[p]--
			selected[i] = selectedID
		}
	}
	edit := livePlanEdit{
		Source: q.Source, File: filepath.Clean(current.File), BaseRevision: current.Revision,
		Codes: append([]string{}, q.Codes...), References: refs, Selected: selected,
	}
	edit.Revision = livePlanRevision(edit.BaseRevision, edit.Codes, edit.Selected)
	a.store.mu.Lock()
	if a.store.livePlanEdits == nil {
		a.store.livePlanEdits = map[string]livePlanEdit{}
	}
	if a.store.state.Runs[key] {
		a.store.mu.Unlock()
		fail(w, errors.New("o bloco já entrou na fila; faça a troca diretamente na fila em execução"), 409)
		return
	}
	a.store.livePlanEdits[key] = edit
	a.store.lastTXTFeed = time.Time{}
	a.store.mu.Unlock()
	send(w, map[string]any{"ok": true, "temporary": true, "liveRevision": edit.Revision})
}
