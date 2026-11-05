package main

import (
	"crypto/sha256"
	"encoding/hex"
	"errors"
	"fmt"
	"net/http"
	"os"
	"path/filepath"
	"regexp"
	"slices"
	"strconv"
	"strings"
	"time"
)

var txtEditableCode = regexp.MustCompile(`^[\pL\pN_.-]{1,64}$`)

// A future GRADE drag must be a permutation of the references AND their
// already-selected audio IDs. It may never silently draw other songs.
func validatePlannedMove(before, after []Schedule, when time.Time, choices []string, state *State) (string, PlanChoicePin, error) {
	find := func(blocks []Schedule) (Schedule, bool) {
		for _, block := range blocks {
			if block.At == when.Format("15:04") && slices.Contains(block.Days, int(when.Weekday())) {
				return block, true
			}
		}
		return Schedule{}, false
	}
	oldBlock, foundOld := find(before)
	newBlock, foundNew := find(after)
	if !foundOld || !foundNew || oldBlock.ID != newBlock.ID || len(choices) != len(newBlock.TrackIDs) {
		return "", PlanChoicePin{}, errors.New("o bloco mudou durante a movimentação; atualize a GRADE e tente novamente")
	}
	date := when.Format("2006-01-02")
	oldChoices := pinnedTXTChoices(state, oldBlock.TrackIDs, oldBlock.ID, date, map[string][]Track{})
	if len(oldChoices) != len(oldBlock.TrackIDs) {
		return "", PlanChoicePin{}, errors.New("não foi possível conferir os áudios já escolhidos")
	}
	type pair struct{ reference, selected string }
	counts := map[pair]int{}
	for i, ref := range oldBlock.TrackIDs {
		counts[pair{ref, oldChoices[i]}]++
	}
	for i, ref := range newBlock.TrackIDs {
		p := pair{ref, choices[i]}
		if counts[p] == 0 {
			return "", PlanChoicePin{}, errors.New("a música escolhida mudou durante o arraste; atualize e tente novamente")
		}
		counts[p]--
	}
	return oldBlock.ID + "/" + date, PlanChoicePin{References: append([]string{}, newBlock.TrackIDs...), Selected: append([]string{}, choices...)}, nil
}

func txtRevision(data []byte) string {
	sum := sha256.Sum256(data)
	return hex.EncodeToString(sum[:])
}

// Return the physical line and ORIGINAL code sequence for a day and time.
// MAPA.txt without day sections applies to all seven days. A combined TXT
// with [DAY] sections can also be edited without touching another day.
func findTXTBlockLine(contents, filename string, weekday int, clock string) (int, []string, bool) {
	days := []int{0, 1, 2, 3, 4, 5, 6}
	if day, ok := dayNumber(strings.TrimSuffix(filepath.Base(filename), filepath.Ext(filename))); ok {
		days = []int{day}
	} else if date, ok := gradeDateName(strings.TrimSuffix(filepath.Base(filename), filepath.Ext(filename))); ok {
		days = []int{int(date.Weekday())}
	}
	for index, raw := range strings.Split(strings.TrimPrefix(contents, "\ufeff"), "\n") {
		line := strings.TrimSpace(strings.TrimSuffix(raw, "\r"))
		if comment := strings.IndexByte(line, '#'); comment >= 0 {
			line = strings.TrimSpace(line[:comment])
		}
		if line == "" {
			continue
		}
		section := strings.TrimSpace(strings.Trim(line, "[]"))
		if day, ok := dayNumber(section); ok {
			days = []int{day}
			continue
		}
		if plainDay(section) == "TODOS" {
			days = []int{0, 1, 2, 3, 4, 5, 6}
			continue
		}
		match := timeLine.FindStringSubmatch(line)
		if match == nil {
			continue
		}
		// Allow hours without a leading zero, just like parseTextPlan.
		hour, _ := strconv.Atoi(match[2])
		minute, _ := strconv.Atoi(match[3])
		if fmt.Sprintf("%02d:%02d", hour, minute) != clock {
			continue
		}
		allowed := false
		for _, day := range days {
			if day == weekday {
				allowed = true
				break
			}
		}
		if !allowed {
			continue
		}
		codes := []string{}
		for _, token := range tokenSeparator.Split(strings.TrimSpace(match[5]), -1) {
			if token = normalizedCode(token); token != "" {
				codes = append(codes, token)
			}
		}
		return index, codes, true
	}
	return -1, nil, false
}

func rewriteTXTLine(original string, codes []string, hard bool) string {
	newline := ""
	if strings.HasSuffix(original, "\r") {
		newline = "\r"
		original = strings.TrimSuffix(original, "\r")
	}
	bom := ""
	if strings.HasPrefix(original, "\ufeff") {
		bom = "\ufeff"
		original = strings.TrimPrefix(original, bom)
	}
	comment := ""
	if index := strings.IndexByte(original, '#'); index >= 0 {
		comment = strings.TrimSpace(original[index:])
		original = original[:index]
	}
	leading := original[:len(original)-len(strings.TrimLeft(original, " \t"))]
	match := timeLine.FindStringSubmatch(strings.TrimSpace(original))
	if match == nil {
		return bom + original + newline
	}
	heading := match[2] + ":" + match[3]
	if hard {
		heading = "!" + heading
	}
	updated := bom + leading + heading
	if len(codes) > 0 {
		updated += " " + strings.Join(codes, ", ")
	}
	if comment != "" {
		updated += " " + comment
	}
	return updated + newline
}

func (a *App) editTXTPlanBlock(w http.ResponseWriter, r *http.Request) {
	var q struct {
		Source         string   `json:"source"`
		At             string   `json:"at"`
		Revision       string   `json:"revision"`
		Codes          []string `json:"codes"`
		ChosenTrackIDs []string `json:"chosenTrackIds"` // present only for exact-audio reorder
		HardStart      *bool    `json:"hardStart"`
	}
	if !decode(w, r, &q) {
		return
	}
	when, err := time.Parse(time.RFC3339, q.At)
	if err != nil || q.Revision == "" || len(q.Codes) > 250 {
		fail(w, errors.New("bloco inválido ou lista grande demais; atualize a grade TXT"), 400)
		return
	}
	for i, code := range q.Codes {
		code = normalizedCode(code)
		if !txtEditableCode.MatchString(code) {
			fail(w, fmt.Errorf("código inválido na posição %d", i+1), 400)
			return
		}
		q.Codes[i] = code
	}
	if len(strings.Join(q.Codes, ", ")) > 8000 {
		fail(w, errors.New("este bloco ultrapassou o limite de tamanho"), 400)
		return
	}
	a.store.planWriteMu.Lock()
	defer a.store.planWriteMu.Unlock()
	a.store.mu.Lock()
	settings := a.store.state.Settings
	tracks := planTracks(&a.store.state)
	choiceState := State{Tracks: append([]Track{}, a.store.state.Tracks...), AudioFolders: append([]AudioFolder{}, a.store.state.AudioFolders...), CommercialGroups: append([]CommercialGroup{}, a.store.state.CommercialGroups...), Settings: settings, PlanChoicePins: make(map[string]PlanChoicePin, len(a.store.state.PlanChoicePins))}
	for key, pin := range a.store.state.PlanChoicePins {
		choiceState.PlanChoicePins[key] = pin
	}
	a.store.mu.Unlock()
	if q.ChosenTrackIDs != nil && q.Source != "GRADE" && q.Source != "MAPA" {
		fail(w, errors.New("a fixação dos áudios está disponível apenas na GRADE ou MAPA"), 400)
		return
	}
	var path string
	var choose func(string, time.Time) (string, []int, error)
	switch q.Source {
	case "GRADE":
		if !settings.TextPlanEnabled {
			fail(w, errors.New("ative a GRADE TXT antes de editá-la"), 400)
			return
		}
		path, choose = settings.TextPlanPath, textPlanFile
	case "MAPA":
		if !settings.MapPlanEnabled {
			fail(w, errors.New("ative o MAPA TXT antes de editá-lo"), 400)
			return
		}
		path, choose = settings.MapPlanPath, mapPlanFile
	default:
		fail(w, errors.New("origem inválida: escolha GRADE ou MAPA"), 400)
		return
	}
	file, defaultDays, err := choose(path, when)
	if err != nil {
		fail(w, err, 400)
		return
	}
	info, err := os.Stat(file)
	if err != nil || info.Size() > 1<<20 || !info.Mode().IsRegular() {
		fail(w, errors.New("arquivo TXT ausente, inválido ou maior que 1 MB"), 400)
		return
	}
	original, err := os.ReadFile(file)
	if err != nil {
		fail(w, err, 400)
		return
	}
	if txtRevision(original) != q.Revision {
		fail(w, errors.New("o TXT mudou desde a abertura do editor; atualize antes de salvar para não apagar outra alteração"), 409)
		return
	}
	clock := when.Format("15:04")
	index, oldCodes, ok := findTXTBlockLine(string(original), file, int(when.Weekday()), clock)
	if !ok {
		fail(w, errors.New("horário não encontrado no arquivo TXT atual"), 409)
		return
	}
	lines := strings.Split(string(original), "\n")
	line := strings.TrimSpace(strings.TrimPrefix(lines[index], "\ufeff"))
	oldTime := timeLine.FindStringSubmatch(strings.TrimSpace(strings.SplitN(line, "#", 2)[0]))
	oldHard := oldTime != nil && (oldTime[1] == "!" || oldTime[4] == "!")
	hard := oldHard
	if q.HardStart != nil {
		hard = *q.HardStart
	}
	unchanged := strings.Join(oldCodes, ",") == strings.Join(q.Codes, ",") && hard == oldHard
	lines[index] = rewriteTXTLine(lines[index], q.Codes, hard)
	updated := []byte(strings.Join(lines, "\n"))
	if len(updated) > 1<<20 {
		fail(w, errors.New("o TXT editado excede 1 MB"), 400)
		return
	}
	newSchedules, err := parseTextPlan(string(updated), file, tracks, defaultDays)
	if err != nil {
		fail(w, fmt.Errorf("não foi possível salvar: %w", err), 400)
		return
	}
	var pinKey string
	var newPin PlanChoicePin
	if q.ChosenTrackIDs != nil {
		oldSchedules, parseErr := parseTextPlan(string(original), file, tracks, defaultDays)
		if parseErr != nil {
			fail(w, parseErr, 409)
			return
		}
		pinKey, newPin, parseErr = validatePlannedMove(oldSchedules, newSchedules, when, q.ChosenTrackIDs, &choiceState)
		if parseErr != nil {
			fail(w, parseErr, 409)
			return
		}
	}
	storePin := func() error {
		if pinKey == "" {
			return nil
		}
		return a.store.update(func(st *State) error {
			if st.PlanChoicePins == nil {
				st.PlanChoicePins = make(map[string]PlanChoicePin)
			}
			st.PlanChoicePins[pinKey] = newPin
			return nil
		})
	}
	if unchanged {
		if err := storePin(); err != nil {
			fail(w, fmt.Errorf("não foi possível manter a escolha dos áudios: %w", err), 500)
			return
		}
		send(w, map[string]any{"ok": true, "file": file, "unchanged": true})
		return
	}
	// Keep a recoverable copy alongside the original, before replacing it.
	// CreateTemp adds a random suffix, so two saves in the same clock tick
	// never collide (particularly on Windows with coarse clock resolution).
	backupFile, err := os.CreateTemp(filepath.Dir(file), filepath.Base(file)+".backup-"+time.Now().Format("20060102-150405.000000000")+"-*")
	if err != nil {
		fail(w, fmt.Errorf("não foi possível criar backup: %w", err), 500)
		return
	}
	backup := backupFile.Name()
	if err = backupFile.Chmod(info.Mode().Perm()); err != nil {
		backupFile.Close()
		os.Remove(backup)
		fail(w, fmt.Errorf("não foi possível ajustar backup: %w", err), 500)
		return
	}
	_, writeError := backupFile.Write(original)
	closeError := backupFile.Close()
	if writeError != nil || closeError != nil {
		fail(w, errors.New("erro ao gravar backup; TXT original preservado"), 500)
		return
	}
	temp, err := os.CreateTemp(filepath.Dir(file), ".catarina-grade-*.tmp")
	if err != nil {
		fail(w, err, 500)
		return
	}
	defer os.Remove(temp.Name())
	err = temp.Chmod(info.Mode().Perm())
	if err == nil {
		_, err = temp.Write(updated)
	}
	if closeErr := temp.Close(); err == nil {
		err = closeErr
	}
	if err == nil {
		err = os.Rename(temp.Name(), file)
	}
	if err != nil {
		fail(w, fmt.Errorf("não foi possível substituir o TXT; arquivo original e backup preservados: %w", err), 500)
		return
	}
	if err := storePin(); err != nil {
		fail(w, fmt.Errorf("TXT alterado e salvo com backup, mas não foi possível preservar as escolhas dos áudios: %w", err), 500)
		return
	}
	send(w, map[string]any{"ok": true, "file": file, "backup": backup, "codes": q.Codes, "revision": txtRevision(updated)})
}
