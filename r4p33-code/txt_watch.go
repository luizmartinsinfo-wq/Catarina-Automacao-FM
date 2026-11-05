package main

import (
	"os"
	"path/filepath"
	"sort"
	"strings"
	"time"
)

const txtScanInterval = 5 * time.Second

// TXTWatchResult is returned by the 1-second studio tick; a real disk scan
// happens every five seconds, or immediately when the operator asks for one.
type TXTWatchResult struct {
	Checked     bool     `json:"checked"`
	Changed     []string `json:"changed"`
	Replaced    int      `json:"replaced"`
	CheckedAt   string   `json:"checkedAt"`
	NextCheckAt string   `json:"nextCheckAt"`
	CheckCount  int      `json:"checkCount"`
}

// Reads today's GRADE and the shared MAPA and also watches tomorrow's GRADE
// near midnight. Hashing contents (not only modtime) detects Notepad saves,
// replacement by another TXT and removal/re-creation.
func (s *Store) scanTXT(now time.Time, force bool) (TXTWatchResult, error) {
	s.mu.Lock()
	last := s.lastTXTCheck
	count := s.txtCheckCount
	s.mu.Unlock()
	if !force && !last.IsZero() && now.Sub(last) >= 0 && now.Sub(last) < txtScanInterval {
		return TXTWatchResult{Changed: []string{}, CheckedAt: last.Format(time.RFC3339), NextCheckAt: last.Add(txtScanInterval).Format(time.RFC3339), CheckCount: count}, nil
	}
	s.planWriteMu.Lock()
	defer s.planWriteMu.Unlock()
	s.mu.Lock()
	settings := s.state.Settings
	previous := s.txtRevisions
	s.mu.Unlock()
	current := map[string]string{}
	changed := []string{}
	firstScan := previous == nil
	for _, source := range []struct {
		label   string
		path    string
		enabled bool
		pick    func(string, time.Time) (string, []int, error)
	}{
		{"GRADE", settings.TextPlanPath, settings.TextPlanEnabled, textPlanFile},
		{"MAPA", settings.MapPlanPath, settings.MapPlanEnabled, mapPlanFile},
	} {
		if !source.enabled {
			continue
		}
		days := []time.Time{now}
		if source.label == "GRADE" {
			days = append(days, now.AddDate(0, 0, 1))
		}
		for _, day := range days {
			key := source.label + "/" + day.Format("2006-01-02")
			file, _, err := source.pick(source.path, day)
			value := ""
			if err != nil {
				value = "ERRO: " + err.Error() + "/" + source.path
			} else if data, readErr := os.ReadFile(file); readErr != nil {
				value = "ERRO: " + readErr.Error()
			} else {
				value = filepath.Clean(file) + ":" + txtRevision(data)
			}
			current[key] = value
			if !firstScan && previous[key] != value {
				changed = append(changed, source.label+" · "+weekdayNames[day.Weekday()])
			}
		}
	}
	s.mu.Lock()
	s.txtRevisions = current
	s.lastTXTCheck = now
	s.txtCheckCount++
	count = s.txtCheckCount
	s.mu.Unlock()
	replaced := 0
	if firstScan || len(changed) > 0 {
		var err error
		replaced, err = s.reconcileTXTQueue(now, settings, false)
		if err != nil {
			return TXTWatchResult{}, err
		}
		// A newly added hour should be considered on this same studio tick,
		// not held back by the 8-second low-queue refill throttle.
		s.mu.Lock()
		s.lastTXTFeed = time.Time{}
		s.mu.Unlock()
	}
	sort.Strings(changed)
	return TXTWatchResult{Checked: true, Changed: changed, Replaced: replaced, CheckedAt: now.Format(time.RFC3339), NextCheckAt: now.Add(txtScanInterval).Format(time.RFC3339), CheckCount: count}, nil
}

// Replace only complete, not-yet-started TXT blocks. If the operator moved or
// edited a block, or some of it has aired, it belongs to the operator and is
// left untouched. A changed TXT can never silently cut the on-air program.
func (s *Store) reconcileTXTQueue(now time.Time, settings Settings, force bool) (int, error) {
	day := now.Format("2006-01-02")
	byID := map[string]struct {
		q                Schedule
		revision, source string
	}{}
	readable := map[string]bool{}
	for _, source := range []struct {
		label, path string
		enabled     bool
		load        func(string, bool, time.Time) TextPlanStatus
	}{
		{"GRADE", settings.TextPlanPath, settings.TextPlanEnabled, s.loadTextPlan},
		{"MAPA", settings.MapPlanPath, settings.MapPlanEnabled, s.loadMapPlan},
	} {
		if !source.enabled {
			continue
		}
		status := source.load(source.path, true, now)
		if status.Error != "" {
			continue
		} // Preserve last valid on-air queue.
		data, err := os.ReadFile(status.File)
		if err != nil {
			continue
		}
		readable[source.label] = true
		for _, q := range status.Blocks {
			byID[q.ID+"/"+day] = struct {
				q                Schedule
				revision, source string
			}{q, txtRevision(data), source.label}
		}
	}
	count := 0
	err := s.update(func(st *State) error {
		queue := make([]Entry, 0, len(st.Queue))
		for i := 0; i < len(st.Queue); {
			entry := st.Queue[i]
			autoVoice := strings.HasPrefix(entry.Source, "Locução automática")
			txtEntry := entry.PlanRevision != "" && (strings.HasPrefix(entry.Source, "GRADE TXT") || strings.HasPrefix(entry.Source, "MAPA TXT"))
			if (!autoVoice && !txtEntry) || !strings.HasSuffix(entry.BlockID, "/"+day) {
				queue = append(queue, entry)
				i++
				continue
			}
			end := i + 1
			for end < len(st.Queue) && st.Queue[end].BlockID == entry.BlockID {
				end++
			}
			group := st.Queue[i:end]
			planned := make([]Entry, 0, len(group))
			for _, item := range group {
				if item.PlanRevision != "" && (strings.HasPrefix(item.Source, "GRADE TXT") || strings.HasPrefix(item.Source, "MAPA TXT")) {
					planned = append(planned, item)
				}
			}
			if len(planned) == 0 {
				queue = append(queue, group...)
				i = end
				continue
			}
			primary := planned[0]
			original, found := byID[entry.BlockID]
			if found && primary.PlanRevision == original.revision && !force {
				queue = append(queue, group...)
				i = end
				continue
			}
			// Preserve manually rearranged, partial, or started blocks.
			canReplace := len(planned) == primary.PlanLength && primary.PlanLength > 0
			for pos, g := range group {
				_ = pos
				if g.BlockID != entry.BlockID {
					canReplace = false
				}
				if _, active := st.ActivePlaybacks[g.ID]; active {
					canReplace = false
				}
				for _, played := range st.Played {
					if played.EntryID == g.ID {
						canReplace = false
						break
					}
				}
			}
			for pos, g := range planned {
				if g.PlanRevision != primary.PlanRevision || g.PlanLength != primary.PlanLength || g.PlanIndex != pos {
					canReplace = false
				}
			}
			if !canReplace {
				queue = append(queue, group...)
				i = end
				continue
			}
			if !found { // A deleted slot disappears only if its original source is still readable.
				label := "GRADE"
				if strings.HasPrefix(primary.Source, "MAPA") {
					label = "MAPA"
				}
				if !readable[label] {
					queue = append(queue, group...)
					i = end
					continue
				}
				delete(st.Runs, entry.BlockID)
				count++
				i = end
				continue
			}
			q := original.q
			if q.HardStart { // !HH:MM is a timed event; do not play it early.
				delete(st.Runs, entry.BlockID)
				count++
				i = end
				continue
			}
			choices := chosenTXTTracks(st, q.TrackIDs, q.ID, day)
			if selected, ok := s.livePlanChoicesLocked(q.ID+"/"+day, q.TrackIDs); ok {
				choices = selected
			}
			kind := "musical"
			if original.source == "MAPA" {
				kind = "commercial"
			}
			name := "Grade musical · " + q.At
			if kind == "commercial" {
				name = "Bloco comercial · " + q.At
			}
			replacement := make([]Entry, 0, len(q.TrackIDs))
			positions, _, _ := txtDurationPositions(st, q.TrackIDs, choices, kind)
			for _, pos := range positions {
				ref := q.TrackIDs[pos]
				if !entryExists(st, ref) {
					continue
				}
				selected := ""
				if pos < len(choices) {
					selected = choices[pos]
				}
				replacement = append(replacement, Entry{ID: uid(), TrackID: ref, SelectedTrackID: selected, PlanRevision: original.revision, PlanLength: len(q.TrackIDs), PlanIndex: pos, Source: original.source + " TXT · " + q.At, BlockID: entry.BlockID, BlockName: name, ProgramName: q.ProgramName, BlockKind: kind, ScheduledAt: scheduleTimestamp(q.At, now).Format(time.RFC3339)})
			}
			numberTXTEntries(replacement)
			queue = append(queue, autoLocutionEntries(st, scheduleTimestamp(q.At, now), replacement)...)
			count++
			i = end
		}
		st.Queue = queue
		return nil
	})
	return count, err
}
