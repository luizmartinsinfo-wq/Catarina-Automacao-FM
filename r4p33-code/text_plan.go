package main

import (
	"bufio"
	"crypto/sha256"
	"encoding/hex"
	"errors"
	"fmt"
	"net/http"
	"os"
	"path/filepath"
	"regexp"
	"slices"
	"sort"
	"strconv"
	"strings"
	"time"
	"unicode/utf8"
)

var weekdayNames = []string{"DOMINGO", "SEGUNDA", "TERCA", "QUARTA", "QUINTA", "SEXTA", "SABADO"}
var timeLine = regexp.MustCompile(`^(!?)([0-9]{1,2}):([0-9]{2})(!?)(?:[ \t,;|:-]+(.*))?$`)
var tokenSeparator = regexp.MustCompile(`[\s,;|]+`)
var txtProgramComment = regexp.MustCompile(`(?i)^\s*PROGRAMA\s*:\s*(.+?)\s*$`)

type TextPlanStatus struct {
	Enabled   bool       `json:"enabled"`
	Path      string     `json:"path"`
	File      string     `json:"file"`
	Day       string     `json:"day"`
	Blocks    []Schedule `json:"blocks"`
	Missing   []string   `json:"missingCodes,omitempty"`
	Error     string     `json:"error"`
	CheckedAt string     `json:"checkedAt"`
}

// The window previews TXT blocks and their concrete folder selections. Soft
// blocks may enter the live queue in advance; only !HH:MM waits for the clock.
type PlanWindowBlock struct {
	ScheduleID       string   `json:"scheduleId"`
	At               string   `json:"at"`
	Source           string   `json:"source"`
	File             string   `json:"file"`
	Revision         string   `json:"revision"`
	Name             string   `json:"name"`
	ProgramName      string   `json:"programName,omitempty"`
	Kind             string   `json:"kind"`
	Codes            []string `json:"codes"`
	TrackIDs         []string `json:"trackIds"`
	ChosenTrackIDs   []string `json:"chosenTrackIds"`
	PlayIndices      []int    `json:"playIndices"`
	PlannedSeconds   float64  `json:"plannedSeconds"`
	UnknownDurations int      `json:"unknownDurations"`
	DiscardedCount   int      `json:"discardedCount"`
	LimitMinutes     int      `json:"limitMinutes"`
	Hard             bool     `json:"hardStart"`
	LiveRevision     string   `json:"liveRevision"`
	Temporary        bool     `json:"temporary,omitempty"`
	Conflict         bool     `json:"conflict,omitempty"`
	Disabled         bool     `json:"disabled,omitempty"`
	Removed          bool     `json:"removed,omitempty"`
}

type PlanWindow struct {
	Hours    int               `json:"hours"`
	From     string            `json:"from"`
	Until    string            `json:"until"`
	Blocks   []PlanWindowBlock `json:"blocks"`
	Warnings []string          `json:"warnings"`
	Sources  []PlanSourceInfo  `json:"sources"`
}

type PlanSourceInfo struct {
	Source    string `json:"source"`
	Day       string `json:"day"`
	File      string `json:"file"`
	Total     int    `json:"total"`
	Remaining int    `json:"remaining"`
	InQueue   int    `json:"inQueue"`
	Error     string `json:"error,omitempty"`
}

func chosenPlanHours(hours int) int {
	switch hours {
	case 1, 2, 3, 12, 24, 48, 72:
		return hours
	default:
		return 24
	}
}

func (s *Store) planWindow(now time.Time, hours int) PlanWindow {
	return s.planWindowIncludingRuns(now, hours, false)
}

// Historical consultation must show blocks already loaded or played; the
// automatic forward-looking feed still hides those from its normal window.
func (s *Store) planWindowIncludingRuns(now time.Time, hours int, includeRuns bool) PlanWindow {
	hours = chosenPlanHours(hours)
	start := now.Truncate(time.Minute)
	end := start.Add(time.Duration(hours) * time.Hour)
	view := PlanWindow{Hours: hours, From: start.Format(time.RFC3339), Until: end.Format(time.RFC3339), Blocks: []PlanWindowBlock{}, Warnings: []string{}, Sources: []PlanSourceInfo{}}
	s.mu.Lock()
	settings := s.state.Settings
	choiceState := State{Tracks: append([]Track{}, s.state.Tracks...), AudioFolders: append([]AudioFolder{}, s.state.AudioFolders...), Settings: settings}
	choiceState.PlanChoicePins = make(map[string]PlanChoicePin, len(s.state.PlanChoicePins))
	for key, pin := range s.state.PlanChoicePins {
		choiceState.PlanChoicePins[key] = pin
	}
	runs := make(map[string]bool, len(s.state.Runs))
	for key, done := range s.state.Runs {
		runs[key] = done
	}
	overrides := make(map[string]string, len(s.state.PlanOverrides))
	for key, mode := range s.state.PlanOverrides {
		overrides[key] = mode
	}
	liveWarning := s.livePlanError
	s.mu.Unlock()
	if liveWarning != "" {
		view.Warnings = append(view.Warnings, liveWarning)
	}
	liveEdits := map[string]livePlanEdit{}
	choicePool := map[string][]Track{}
	queued := map[string]bool{}
	s.mu.Lock()
	for _, entry := range s.state.Queue {
		if entry.BlockID != "" {
			queued[entry.BlockID] = true
		}
	}
	s.mu.Unlock()
	for day := time.Date(start.Year(), start.Month(), start.Day(), 0, 0, 0, 0, start.Location()); day.Before(end); day = day.AddDate(0, 0, 1) {
		for _, source := range []struct {
			name, path string
			enabled    bool
			load       func(string, bool, time.Time) TextPlanStatus
		}{
			{"MAPA", settings.MapPlanPath, settings.MapPlanEnabled, s.loadMapPlan},
			{"GRADE", settings.TextPlanPath, settings.TextPlanEnabled, s.loadTextPlan},
		} {
			if !source.enabled {
				continue
			}
			status := source.load(source.path, true, day)
			s.mu.Lock()
			liveEdits = copyLivePlanMap(s.livePlanEdits)
			liveWarning = s.livePlanError
			s.mu.Unlock()
			if liveWarning != "" && !slices.Contains(view.Warnings, liveWarning) {
				view.Warnings = append(view.Warnings, liveWarning)
			}
			info := PlanSourceInfo{Source: source.name, Day: weekdayNames[day.Weekday()], File: status.File, Error: status.Error}
			if status.Error != "" {
				view.Warnings = append(view.Warnings, source.name+" · "+weekdayNames[day.Weekday()]+": "+status.Error)
				view.Sources = append(view.Sources, info)
				continue
			}
			for _, block := range status.Blocks {
				if len(block.Days) > 0 && block.Days[0] == int(day.Weekday()) {
					info.Total++
					if queued[block.ID+"/"+day.Format("2006-01-02")] {
						info.InQueue++
					}
				}
			}
			textBytes, readErr := os.ReadFile(status.File)
			if readErr != nil {
				view.Warnings = append(view.Warnings, source.name+": "+readErr.Error())
				info.Error = readErr.Error()
				view.Sources = append(view.Sources, info)
				continue
			}
			revision := txtRevision(textBytes)
			for _, block := range status.Blocks {
				if !block.Enabled || len(block.Days) == 0 || block.Days[0] != int(day.Weekday()) {
					continue
				}
				when := scheduleTimestamp(block.At, day)
				blockKey := block.ID + "/" + day.Format("2006-01-02")
				mode := overrides[blockKey]
				// Keep today's manually disabled/removed blocks visible even after
				// their hour has passed: the operator must be able to restore them.
				if (when.Before(start) && mode == "") || !when.Before(end) || (!includeRuns && runs[blockKey] && mode == "") {
					continue
				}
				kind := "musical"
				if source.name == "MAPA" {
					kind = "commercial"
				}
				_, codes, match := findTXTBlockLine(string(textBytes), status.File, int(day.Weekday()), block.At)
				if !match {
					view.Warnings = append(view.Warnings, source.name+": horário "+block.At+" não encontrado em "+status.File)
					continue
				}
				chosen := pinnedTXTChoices(&choiceState, block.TrackIDs, block.ID, when.Format("2006-01-02"), choicePool)
				liveRevision, temporary, conflict := revision, false, false
				if edit, ok := liveEdits[blockKey]; ok && pathKey(edit.File) == pathKey(status.File) {
					if edit.Conflict {
						conflict = true
						liveRevision = edit.Revision
					} else if edit.BaseRevision == revision {
						codes = append([]string{}, edit.Codes...)
						chosen = append([]string{}, edit.Selected...)
						liveRevision, temporary = edit.Revision, true
					}
				}
				indices, seconds, discarded := txtDurationPositions(&choiceState, block.TrackIDs, chosen, kind)
				unknown := txtUnknownDurations(&choiceState, block.TrackIDs, chosen, indices)
				limit := settings.GradeBlockMinutes
				if kind == "commercial" {
					limit = settings.MapBlockMinutes
				}
				view.Blocks = append(view.Blocks, PlanWindowBlock{ScheduleID: block.ID, At: when.Format(time.RFC3339), Source: source.name, File: status.File, Revision: revision, Name: block.Name, ProgramName: block.ProgramName, Kind: kind, Codes: codes, TrackIDs: block.TrackIDs, ChosenTrackIDs: chosen, PlayIndices: indices, PlannedSeconds: seconds, UnknownDurations: unknown, DiscardedCount: discarded, LimitMinutes: limit, Hard: block.HardStart, LiveRevision: liveRevision, Temporary: temporary, Conflict: conflict, Disabled: mode == "disabled", Removed: mode == "removed"})
				if mode == "" {
					info.Remaining++
				}
			}
			view.Sources = append(view.Sources, info)
		}
	}
	sort.SliceStable(view.Blocks, func(i, j int) bool {
		if view.Blocks[i].At == view.Blocks[j].At {
			return view.Blocks[i].Source == "MAPA" && view.Blocks[j].Source != "MAPA"
		}
		return view.Blocks[i].At < view.Blocks[j].At
	})
	return view
}

func (a *App) planWindowInfo(w http.ResponseWriter, r *http.Request) {
	a.store.mu.Lock()
	hours := a.store.state.Settings.PlanHours
	a.store.mu.Unlock()
	// A consulta da fila deve mostrar no minimo as proximas 24 horas,
	// sem alterar o horizonte do escalonador de audio em transmissao.
	if hours < 24 {
		hours = 24
	}
	send(w, a.store.planWindow(time.Now(), hours))
}

// Read-only consultation of a calendar date, including earlier blocks. An
// operator can inspect/replay one of these only through a separate action.
func (a *App) planDayHistory(w http.ResponseWriter, r *http.Request) {
	day, err := time.ParseInLocation("2006-01-02", r.URL.Query().Get("date"), time.Local)
	if err != nil {
		fail(w, errors.New("informe uma data válida para consultar a grade"), 400)
		return
	}
	// Use civil-day comparisons (not elapsed 24h) across daylight savings.
	current := time.Now().In(time.Local)
	startToday := time.Date(current.Year(), current.Month(), current.Day(), 0, 0, 0, 0, time.Local)
	if day.Before(startToday.AddDate(0, 0, -7)) || day.After(startToday.AddDate(0, 0, 3)) {
		fail(w, errors.New("a consulta permite voltar até 7 dias e avançar até 3 dias"), 400)
		return
	}
	send(w, a.store.planWindowIncludingRuns(day, 24, true))
}

// Locate user-maintained TXT directories adjacent to the EXE or data folder.
// Discovery only proposes paths; saving/activating remains an explicit choice.
func (a *App) planFoldersInfo(w http.ResponseWriter, r *http.Request) {
	a.store.mu.Lock()
	dataDir := a.store.dir
	a.store.mu.Unlock()
	roots := []string{dataDir}
	if executable, err := os.Executable(); err == nil {
		roots = append(roots, filepath.Dir(executable))
	}
	if cwd, err := os.Getwd(); err == nil {
		roots = append(roots, cwd)
	}
	found := map[string]string{"grade": "", "mapa": ""}
	for _, root := range roots {
		for _, candidate := range []struct{ key, folder string }{{"grade", "GRADE"}, {"mapa", "MAPA"}} {
			if found[candidate.key] != "" {
				continue
			}
			path := filepath.Join(root, candidate.folder)
			entries, err := os.ReadDir(path)
			if err != nil {
				continue
			}
			for _, item := range entries {
				if item.IsDir() {
					continue
				}
				name := strings.TrimSuffix(item.Name(), filepath.Ext(item.Name()))
				_, namedDay := dayNumber(name)
				_, datedDay := gradeDateName(name)
				if (candidate.key == "grade" && strings.EqualFold(filepath.Ext(item.Name()), ".txt") && (namedDay || datedDay)) || (candidate.key == "mapa" && strings.EqualFold(item.Name(), "MAPA.txt")) {
					found[candidate.key] = path
					break
				}
			}
		}
	}
	send(w, found)
}

func plainDay(s string) string {
	return strings.NewReplacer("Á", "A", "À", "A", "Ã", "A", "Â", "A", "É", "E", "Ê", "E", "Í", "I", "Ó", "O", "Ô", "O", "Õ", "O", "Ú", "U", "Ç", "C").Replace(strings.ToUpper(strings.TrimSpace(s)))
}
func dayNumber(s string) (int, bool) {
	s = strings.TrimSuffix(plainDay(s), "-FEIRA")
	for i, n := range weekdayNames {
		if s == n {
			return i, true
		}
	}
	return 0, false
}

// Only the exact Brazilian DD-MM-YYYY filename is a dated GRADE. This
// rejects ambiguous names such as 1-11-2026, invalid calendar dates and
// unrelated TXT files; weekly DOMINGO..SABADO remains the fallback.
func gradeDateName(name string) (time.Time, bool) {
	date, err := time.Parse("02-01-2006", name)
	return date, err == nil && date.Format("02-01-2006") == name
}
func parseTextPlan(text, path string, tracks []Track, defaultDays []int) ([]Schedule, error) {
	if !utf8.ValidString(text) {
		return nil, errors.New("salve o TXT em UTF-8 no Bloco de Notas")
	}
	known := map[string]string{}
	for _, t := range tracks {
		if t.Code != "" {
			known[t.Code] = t.ID
		}
	}
	for _, t := range tracks {
		if t.LegacyCode != "" {
			if _, exists := known[t.LegacyCode]; !exists {
				known[t.LegacyCode] = t.ID
			}
		}
	}
	days := append([]int{}, defaultDays...)
	if len(days) == 0 {
		days = []int{0, 1, 2, 3, 4, 5, 6}
	}
	blocks := []Schedule{}
	seen := map[string]bool{}
	scanner := bufio.NewScanner(strings.NewReader(strings.TrimPrefix(text, "\ufeff")))
	scanner.Buffer(make([]byte, 4096), 1<<20)
	line := 0
	for scanner.Scan() {
		line++
		raw := strings.TrimSpace(scanner.Text())
		programName := ""
		if i := strings.Index(raw, "#"); i >= 0 {
			if comment := txtProgramComment.FindStringSubmatch(raw[i+1:]); comment != nil {
				programName = strings.TrimSpace(comment[1])
				if len([]rune(programName)) > 120 {
					return nil, fmt.Errorf("linha %d: nome do programa ultrapassa 120 caracteres", line)
				}
			}
			raw = strings.TrimSpace(raw[:i])
		}
		if raw == "" {
			continue
		}
		section := strings.TrimSpace(strings.Trim(raw, "[]"))
		if d, ok := dayNumber(section); ok {
			days = []int{d}
			continue
		}
		if plainDay(section) == "TODOS" {
			days = []int{0, 1, 2, 3, 4, 5, 6}
			continue
		}
		match := timeLine.FindStringSubmatch(raw)
		if match == nil {
			return nil, fmt.Errorf("linha %d: use HH:MM, com códigos opcionais; ex.: 08:00 HC, VHT, MUSICA", line)
		}
		h, _ := strconv.Atoi(match[2])
		m, _ := strconv.Atoi(match[3])
		if h > 23 || m > 59 {
			return nil, fmt.Errorf("linha %d: horário inválido", line)
		}
		at := fmt.Sprintf("%02d:%02d", h, m)
		ids := []string{}
		for _, code := range tokenSeparator.Split(strings.TrimSpace(match[5]), -1) {
			code = normalizedCode(code)
			if code == "" {
				continue
			}
			if reservedCode(code) {
				ids = append(ids, "@"+code)
			} else if id := known[code]; id != "" {
				ids = append(ids, id)
			} else if code == "VHT" {
				// Keep an explicitly registered VHT file ahead of the shorthand.
				ids = append(ids, "@VINHETA")
			} else {
				ids = append(ids, pendingPrefix+code)
			}
		}
		if len(ids) == 0 {
			ids = append(ids, emptySlotPrefix+at)
		}
		// One block per day/minute makes edits in Notepad stable within that minute.
		for _, day := range days {
			key := fmt.Sprintf("%d/%s", day, at)
			if seen[key] {
				return nil, fmt.Errorf("linha %d: já existe bloco para %s às %s", line, weekdayNames[day], at)
			}
			seen[key] = true
			sum := sha256.Sum256([]byte(pathKey(path) + "/" + key))
			blocks = append(blocks, Schedule{ID: "txt-" + hex.EncodeToString(sum[:12]), Name: "TXT · " + weekdayNames[day], ProgramName: programName, At: at, Days: []int{day}, TrackIDs: append([]string{}, ids...), Enabled: true, HardStart: match[1] == "!" || match[4] == "!"})
		}
		if len(blocks) > 10080 {
			return nil, errors.New("a grade excede o limite semanal")
		}
	}
	if e := scanner.Err(); e != nil {
		return nil, e
	}
	return blocks, nil
}
func textPlanFile(path string, now time.Time) (string, []int, error) {
	info, e := os.Stat(path)
	if e != nil {
		return "", nil, e
	}
	if !info.IsDir() {
		base := strings.TrimSuffix(filepath.Base(path), filepath.Ext(path))
		if day, ok := dayNumber(base); ok {
			return path, []int{day}, nil
		}
		if date, ok := gradeDateName(base); ok {
			if !strings.EqualFold(filepath.Ext(path), ".txt") || date.Format("2006-01-02") != now.Format("2006-01-02") {
				return "", nil, errors.New("arquivo GRADE por data não corresponde ao dia consultado; selecione a pasta GRADE para alternância automática")
			}
			return path, []int{int(now.Weekday())}, nil
		}
		return path, nil, nil
	}
	entries, e := os.ReadDir(path)
	if e != nil {
		return "", nil, e
	}
	// The date-specific file replaces (rather than merges with) this day's
	// weekly template. No dated file means the original weekday behavior.
	for _, entry := range entries {
		if !entry.IsDir() && strings.EqualFold(entry.Name(), now.Format("02-01-2006")+".txt") {
			return filepath.Join(path, entry.Name()), []int{int(now.Weekday())}, nil
		}
	}
	for _, entry := range entries {
		if entry.IsDir() || !strings.EqualFold(filepath.Ext(entry.Name()), ".txt") {
			continue
		}
		name := strings.TrimSuffix(entry.Name(), filepath.Ext(entry.Name()))
		if day, ok := dayNumber(name); ok && day == int(now.Weekday()) {
			return filepath.Join(path, entry.Name()), []int{day}, nil
		}
	}
	return "", nil, fmt.Errorf("não há %s.txt nem %s.txt na pasta escolhida", now.Format("02-01-2006"), weekdayNames[now.Weekday()])
}

// Catarina MAPA owns the commercial schedule. Prefer its generated file for
// the exact date, then the weekday template, and finally an old MAPA.txt.
// Read-only: no commercial blocks or files are generated here.
func mapPlanFile(path string, now time.Time) (string, []int, error) {
	info, err := os.Stat(path)
	if err != nil {
		return "", nil, err
	}
	if !info.IsDir() {
		if !strings.EqualFold(filepath.Ext(path), ".txt") {
			return "", nil, errors.New("selecione uma pasta MAPA ou um arquivo TXT")
		}
		base := strings.TrimSuffix(filepath.Base(path), filepath.Ext(path))
		if date, ok := gradeDateName(base); ok {
			if date.Format("2006-01-02") != now.Format("2006-01-02") {
				return "", nil, errors.New("o MAPA por data não corresponde ao dia consultado; selecione a pasta MAPA")
			}
			return path, []int{int(now.Weekday())}, nil
		}
		if day, ok := dayNumber(base); ok {
			if day != int(now.Weekday()) {
				return "", nil, errors.New("o MAPA semanal não corresponde ao dia consultado; selecione a pasta MAPA")
			}
			return path, []int{day}, nil
		}
		return path, nil, nil
	}
	entries, err := os.ReadDir(path)
	if err != nil {
		return "", nil, err
	}
	for _, entry := range entries {
		if !entry.IsDir() && strings.EqualFold(entry.Name(), now.Format("02-01-2006")+".txt") {
			return filepath.Join(path, entry.Name()), []int{int(now.Weekday())}, nil
		}
	}
	for _, entry := range entries {
		if entry.IsDir() || !strings.EqualFold(filepath.Ext(entry.Name()), ".txt") {
			continue
		}
		name := strings.TrimSuffix(entry.Name(), filepath.Ext(entry.Name()))
		if day, ok := dayNumber(name); ok && day == int(now.Weekday()) {
			return filepath.Join(path, entry.Name()), []int{day}, nil
		}
	}
	// Optional weekday template: one MAPA for Monday-Friday, distinct files
	// for Saturday and Sunday when the operator chooses this workflow.
	if now.Weekday() >= time.Monday && now.Weekday() <= time.Friday {
		for _, entry := range entries {
			if !entry.IsDir() && strings.EqualFold(entry.Name(), "SEMANA.txt") {
				return filepath.Join(path, entry.Name()), []int{int(now.Weekday())}, nil
			}
		}
	}
	for _, entry := range entries {
		if !entry.IsDir() && strings.EqualFold(entry.Name(), "MAPA.txt") {
			return filepath.Join(path, entry.Name()), nil, nil
		}
	}
	return "", nil, fmt.Errorf("nenhum MAPA encontrado: %s.txt, %s.txt ou MAPA.txt", now.Format("02-01-2006"), weekdayNames[now.Weekday()])
}

func (s *Store) loadPlan(path string, enabled bool, now time.Time, choose func(string, time.Time) (string, []int, error)) TextPlanStatus {
	result := TextPlanStatus{Enabled: enabled, Path: path, Day: weekdayNames[now.Weekday()], Blocks: []Schedule{}, CheckedAt: now.Format(time.RFC3339)}
	if !enabled {
		return result
	}
	file, days, e := choose(path, now)
	result.File = file
	if e != nil {
		result.Error = e.Error()
		return result
	}
	info, e := os.Stat(file)
	if e != nil || info.Size() > 1<<20 {
		result.Error = "TXT ausente ou maior que 1 MB"
		return result
	}
	b, e := os.ReadFile(file)
	if e != nil {
		result.Error = e.Error()
		return result
	}
	s.mu.Lock()
	tracks := planTracks(&s.state)
	s.mu.Unlock()
	result.Blocks, e = parseTextPlan(string(b), file, tracks, days)
	if e != nil {
		result.Error = e.Error()
		result.Blocks = []Schedule{}
		return result
	}
	// Reconcile each saved operator block against its own original line.
	// Unrelated Maker/MAPA edits remain visible and do not erase local changes.
	revision := txtRevision(b)
	s.mu.Lock()
	s.reconcileOperatorGradeLocked(file, string(b), revision, result.Blocks)
	for i := range result.Blocks {
		block := &result.Blocks[i]
		if !slices.Contains(block.Days, int(now.Weekday())) {
			continue
		}
		if edit, ok := s.livePlanEdits[block.ID+"/"+now.Format("2006-01-02")]; ok && edit.BaseRevision == revision && !edit.Conflict && pathKey(edit.File) == pathKey(file) {
			block.TrackIDs = append([]string{}, edit.References...)
		}
	}
	s.mu.Unlock()
	missing := map[string]bool{}
	for _, block := range result.Blocks {
		for _, id := range block.TrackIDs {
			if strings.HasPrefix(id, pendingPrefix) {
				code := pendingCode(id)
				if !missing[code] {
					result.Missing = append(result.Missing, code)
					missing[code] = true
				}
			}
		}
	}
	return result
}
func (s *Store) loadTextPlan(path string, enabled bool, now time.Time) TextPlanStatus {
	return s.loadPlan(path, enabled, now, textPlanFile)
}
func (s *Store) loadMapPlan(path string, enabled bool, now time.Time) TextPlanStatus {
	result := s.loadPlan(path, enabled, now, mapPlanFile)
	for i := range result.Blocks {
		result.Blocks[i].BlockKind = "commercial"
		result.Blocks[i].Name = "MAPA · Bloco comercial · " + result.Day
	}
	return result
}
func (s *Store) dueAll(now time.Time) (int, bool, error) {
	s.mu.Lock()
	config := s.state.Settings
	s.mu.Unlock()
	result := s.loadTextPlan(config.TextPlanPath, config.TextPlanEnabled, now)
	mapResult := s.loadMapPlan(config.MapPlanPath, config.MapPlanEnabled, now)
	s.planMu.Lock()
	s.planStatus = result
	s.mapStatus = mapResult
	s.planMu.Unlock()
	s.mu.Lock()
	commercial := campaignSchedules(&s.state)
	s.mu.Unlock()
	// When both clocks fall on the same minute, the commercial block leads.
	// Each file stays independent: a bad MAPA cannot silence the music grade.
	extra := []Schedule{}
	if mapResult.Error == "" {
		extra = append(extra, mapResult.Blocks...)
	}
	extra = append(extra, commercial...)
	if result.Error == "" {
		extra = append(extra, result.Blocks...)
	}
	hasToday := func(status TextPlanStatus) bool {
		if !status.Enabled || status.Error != "" {
			return false
		}
		for _, block := range status.Blocks {
			for _, day := range block.Days {
				if day == int(now.Weekday()) {
					return true
				}
			}
		}
		return false
	}
	// MAPA is authoritative as soon as its reader is enabled. A missing TXT
	// must be reported, never silently replaced by an old ad scheduler.
	return s.dueWithPreference(now, extra, hasToday(result), config.MapPlanEnabled)
}
func (a *App) textPlanInfo(w http.ResponseWriter, r *http.Request) {
	a.store.mu.Lock()
	config := a.store.state.Settings
	a.store.mu.Unlock()
	send(w, a.store.loadTextPlan(config.TextPlanPath, config.TextPlanEnabled, time.Now()))
}
func (a *App) mapPlanInfo(w http.ResponseWriter, r *http.Request) {
	a.store.mu.Lock()
	config := a.store.state.Settings
	a.store.mu.Unlock()
	send(w, a.store.loadMapPlan(config.MapPlanPath, config.MapPlanEnabled, time.Now()))
}
func (a *App) checkTextPlan(w http.ResponseWriter, r *http.Request) {
	a.checkPlan(w, r, false)
}
func (a *App) checkMapPlan(w http.ResponseWriter, r *http.Request) {
	a.checkPlan(w, r, true)
}
func (a *App) checkPlan(w http.ResponseWriter, r *http.Request, commercial bool) {
	var q struct {
		Path string `json:"path"`
		Text string `json:"text"`
	}
	if !decode(w, r, &q) {
		return
	}
	if q.Text != "" {
		a.store.mu.Lock()
		tracks := planTracks(&a.store.state)
		a.store.mu.Unlock()
		blocks, e := parseTextPlan(q.Text, "editor.txt", tracks, nil)
		if e != nil {
			fail(w, e, 400)
			return
		}
		if commercial {
			for i := range blocks {
				blocks[i].BlockKind = "commercial"
			}
		}
		send(w, map[string]any{"blocks": blocks})
		return
	}
	var result TextPlanStatus
	if commercial {
		result = a.store.loadMapPlan(q.Path, true, time.Now())
	} else {
		result = a.store.loadTextPlan(q.Path, true, time.Now())
	}
	if result.Error != "" {
		fail(w, errors.New(result.Error), 400)
		return
	}
	send(w, result)
}
func (a *App) exportCodes(w http.ResponseWriter, r *http.Request) {
	w.Header().Set("Content-Type", "text/plain; charset=utf-8")
	w.Header().Set("Content-Disposition", "attachment; filename=catarina-codigos.txt")
	fmt.Fprint(w, "\ufeff# CODIGO | TITULO | CATEGORIA\r\n")
	a.store.mu.Lock()
	defer a.store.mu.Unlock()
	for _, t := range a.store.state.Tracks {
		fmt.Fprintf(w, "%s | %s | %s\r\n", t.Code, strings.NewReplacer("\r", " ", "\n", " ").Replace(t.Title), t.Kind)
	}
	fmt.Fprint(w, "\r\n# PASTAS: cada uso escolhe 1 audio sem repetir na rodada\r\n")
	for _, p := range a.store.state.AudioFolders {
		fmt.Fprintf(w, "%s | PASTA: %s | %s | %s\r\n", p.Code, p.Name, p.Kind, p.Path)
	}
	for _, c := range a.store.state.SpeechCommands {
		fmt.Fprintf(w, "%s | COMANDO TTS: %s\r\n", c.Code, c.Name)
	}
	for _, script := range a.store.state.SmartScripts {
		fmt.Fprintf(w, "%s | DROP INTELIGENTE: %s | %s\r\n", script.Code, script.Name, script.Policy)
	}
	for _, reading := range a.store.state.Readings {
		fmt.Fprintf(w, "%s | LEITURA AO VIVO (TXT): %s\r\n", reading.Code, reading.Title)
	}
	fmt.Fprint(w, "\r\n# COMANDOS: PAUSA = aguardar PLAY; HC = hora certa; MUSICA = musica automatica; VINHETA = vinheta automatica\r\n# VHT = atalho de VINHETA, desde que nao exista um arquivo cadastrado com codigo VHT\r\n# LINHAS TXT: 22:00 HC, VHT, MUSICA, VHT, MUSICA\r\n# MAPA TXT: 22:15 VHT, HC, CODIGO_COMERCIAL, VHT (substitua pelo codigo cadastrado)\r\n")
}
func (a *App) pickTXT(w http.ResponseWriter, r *http.Request) {
	path, e := chooseTXT(r.Context())
	if e != nil {
		fail(w, e, 400)
		return
	}
	send(w, map[string]string{"path": path})
}
