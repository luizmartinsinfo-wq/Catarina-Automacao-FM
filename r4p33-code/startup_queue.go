package main

import (
	"strings"
	"time"
)

// On first launch, a recent block can be closer in MINUTES than the next
// appointment. Never jump one full hour just because 18:00:10 is ten seconds
// after 18:00. Cap backward selection so an abandoned morning block cannot
// restart many hours later; PAUSA still preserves the entire pending queue.
const startupPastTolerance = 15 * time.Minute

func (s *Store) startupClockAnchor(now time.Time) time.Time {
	minute := now.Truncate(time.Minute)
	today := time.Date(minute.Year(), minute.Month(), minute.Day(), 0, 0, 0, 0, minute.Location())
	s.mu.Lock()
	settings := s.state.Settings
	queued := append([]Entry(nil), s.state.Queue...)
	runs := make(map[string]bool, len(s.state.Runs))
	for key, played := range s.state.Runs {
		runs[key] = played
	}
	overrides := make(map[string]string, len(s.state.PlanOverrides))
	for key, mode := range s.state.PlanOverrides {
		overrides[key] = mode
	}
	s.mu.Unlock()

	best := time.Time{}
	nearest := time.Duration(1<<63 - 1)
	consider := func(at time.Time, hard bool) {
		at = at.In(minute.Location())
		if at.Before(today) || at.YearDay() != minute.YearDay() || at.Year() != minute.Year() {
			return
		}
		delta := at.Sub(minute)
		if delta < -startupPastTolerance || (hard && delta < 0) {
			return
		}
		distance := delta
		if distance < 0 {
			distance = -distance
		}
		if best.IsZero() || distance < nearest || (distance == nearest && !at.Before(minute) && best.Before(minute)) {
			best, nearest = at, distance
		}
	}
	for _, entry := range queued {
		at, err := time.Parse(time.RFC3339, entry.ScheduledAt)
		if err == nil {
			consider(at, false)
		}
	}
	for _, source := range []struct {
		path    string
		enabled bool
		load    func(string, bool, time.Time) TextPlanStatus
	}{
		{settings.MapPlanPath, settings.MapPlanEnabled, s.loadMapPlan},
		{settings.TextPlanPath, settings.TextPlanEnabled, s.loadTextPlan},
	} {
		if !source.enabled {
			continue
		}
		status := source.load(source.path, true, now)
		if status.Error != "" {
			continue
		}
		for _, block := range status.Blocks {
			day := today.Format("2006-01-02")
			todayAllowed := false
			for _, weekday := range block.Days {
				if weekday == int(today.Weekday()) {
					todayAllowed = true
					break
				}
			}
			if !block.Enabled || !todayAllowed || (block.From != "" && day < block.From) || (block.Until != "" && day > block.Until) || overrides[block.ID+"/"+day] != "" || runs[block.ID+"/"+day] {
				continue
			}
			valid := false
			s.mu.Lock()
			for _, id := range block.TrackIDs {
				if entryExists(&s.state, id) && !isTXTPlaceholder(id) {
					valid = true
					break
				}
			}
			s.mu.Unlock()
			if valid {
				consider(scheduleTimestamp(block.At, today), block.HardStart)
			}
		}
	}
	// Future blocks still start from the present; only a closer, recent block
	// may shift the initial read cursor back. At an equal distance, go forward.
	if !best.IsZero() && best.Before(minute) {
		return best
	}
	return minute
}

func (s *Store) alignStartupQueue(now time.Time) (int, error) {
	return s.alignStartupQueueAt(now, s.startupClockAnchor(now))
}

func (s *Store) alignStartupQueueAt(now, cutoff time.Time) (int, error) {
	s.mu.Lock()
	stale := 0
	for _, item := range s.state.Queue {
		if staleStartupClockEntry(item, cutoff) {
			stale++
		}
	}
	held := s.state.PauseHold || s.state.HoldEntry != nil
	s.mu.Unlock()
	if stale == 0 && !held {
		return 0, nil
	}
	err := s.update(func(st *State) error {
		kept := make([]Entry, 0, len(st.Queue))
		for _, item := range st.Queue {
			if !staleStartupClockEntry(item, cutoff) {
				kept = append(kept, item)
			}
		}
		st.Queue = kept
		// The audio engine is always stopped in a newly launched process.
		st.PauseHold = false
		st.HoldEntry = nil
		sortClockQueue(st)
		return nil
	})
	return stale, err
}

func staleStartupClockEntry(item Entry, cutoff time.Time) bool {
	if item.ScheduledAt == "" || (item.BlockID == "" && !strings.HasPrefix(item.Source, "GRADE TXT") && !strings.HasPrefix(item.Source, "MAPA TXT")) {
		return false
	}
	when, err := time.Parse(time.RFC3339, item.ScheduledAt)
	return err == nil && when.Before(cutoff)
}

// PARAR TUDO starts a new clock-based session too. Only PAUSA keeps the
// delayed queue intact; all skipped items remain accessible in the original
// GRADE/MAPA through Buscar data/hora.
func discardPastClockBlocks(st *State, now time.Time) int {
	kept := make([]Entry, 0, len(st.Queue))
	removed := 0
	for _, item := range st.Queue {
		if staleStartupClockEntry(item, now) {
			removed++
		} else {
			kept = append(kept, item)
		}
	}
	st.Queue = kept
	sortClockQueue(st)
	return removed
}
