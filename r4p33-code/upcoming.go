package main

import (
	"net/http"
	"os"
	"strings"
	"time"
)

type UpcomingBlock struct {
	Kind      string    `json:"kind"`
	At        time.Time `json:"at"`
	Name      string    `json:"name"`
	Source    string    `json:"source"`
	HardStart bool      `json:"hardStart"`
}

// The on-air queue puts commercials before music at the same clock minute.
// The next-block preview must use the same tie-breaker, even when the
// musical block has a hard-start marker and the commercial does not.
func prefersUpcoming(candidate UpcomingBlock, previous *UpcomingBlock) bool {
	if previous == nil || candidate.At.Before(previous.At) {
		return true
	}
	if candidate.At.After(previous.At) {
		return false
	}
	if (candidate.Kind == "commercial") != (previous.Kind == "commercial") {
		return candidate.Kind == "commercial"
	}
	return candidate.HardStart && !previous.HardStart
}

func scheduleTimestamp(at string, day time.Time) time.Time {
	parsed, e := time.Parse("15:04", at)
	if e != nil {
		return time.Time{}
	}
	return time.Date(day.Year(), day.Month(), day.Day(), parsed.Hour(), parsed.Minute(), 0, 0, day.Location())
}

func nextOccurrence(q Schedule, runs map[string]bool, now time.Time) (time.Time, bool) {
	if !q.Enabled {
		return time.Time{}, false
	}
	base := now
	if q.From != "" && q.From > now.Format("2006-01-02") {
		d, e := time.ParseInLocation("2006-01-02", q.From, now.Location())
		if e != nil {
			return time.Time{}, false
		}
		base = d
	}
	for offset := 0; offset < 8; offset++ {
		day := base.AddDate(0, 0, offset)
		date := day.Format("2006-01-02")
		if q.Until != "" && date > q.Until {
			break
		}
		if q.From != "" && date < q.From {
			continue
		}
		allowed := false
		for _, d := range q.Days {
			if d == int(day.Weekday()) {
				allowed = true
			}
		}
		if !allowed || runs[q.ID+"/"+date] {
			continue
		}
		t := scheduleTimestamp(q.At, day)
		if t.Before(now) && now.Sub(t) >= time.Minute {
			continue
		}
		return t, true
	}
	return time.Time{}, false
}
func (s *Store) nextUpcoming(now time.Time) (*UpcomingBlock, string) {
	s.mu.Lock()
	kinds := map[string]string{}
	for _, sc := range append(append([]Schedule{}, s.state.Schedules...), campaignSchedules(&s.state)...) {
		kinds[sc.ID] = referenceBlockKind(&s.state, sc.TrackIDs)
	}
	config := s.state.Settings
	schedules := append(append([]Schedule{}, s.state.Schedules...), campaignSchedules(&s.state)...)
	if config.MapPlanEnabled {
		kept := make([]Schedule, 0, len(schedules))
		for _, sc := range schedules {
			if kinds[sc.ID] != "commercial" && sc.BlockKind != "commercial" {
				kept = append(kept, sc)
			}
		}
		schedules = kept
	}
	runs := map[string]bool{}
	for k, v := range s.state.Runs {
		runs[k] = v
	}
	s.mu.Unlock()
	var nearest *UpcomingBlock
	consider := func(blocks []Schedule, source string) {
		for _, q := range blocks {
			if t, ok := nextOccurrence(q, runs, now); ok {
				kind := q.BlockKind
				if kind == "" {
					kind = kinds[q.ID]
				}
				if kind == "" {
					s.mu.Lock()
					kind = referenceBlockKind(&s.state, q.TrackIDs)
					s.mu.Unlock()
				}
				candidate := UpcomingBlock{Kind: kind, At: t, Name: q.Name, Source: source, HardStart: q.HardStart}
				if prefersUpcoming(candidate, nearest) {
					nearest = &candidate
				}
			}
		}
	}
	consider(schedules, "Grade")
	checkSource := func(path string, enabled bool, source, warningLabel string, loader func(string, bool, time.Time) TextPlanStatus) string {
		if !enabled {
			return ""
		}
		info, e := os.Stat(path)
		if e != nil {
			return warningLabel + ": " + e.Error()
		} else if !info.IsDir() {
			result := loader(path, true, now)
			if result.Error == "" {
				consider(result.Blocks, source)
			}
			if result.Error != "" {
				return warningLabel + ": " + result.Error
			}
		} else {
			warning := ""
			for i := 0; i < 8; i++ {
				day := now.AddDate(0, 0, i)
				result := loader(path, true, day)
				if i == 0 && result.Error != "" {
					warning = warningLabel + ": " + result.Error
				}
				if result.Error == "" {
					consider(result.Blocks, source)
				}
				if nearest != nil && nearest.At.Format("2006-01-02") <= day.Format("2006-01-02") {
					break
				}
			}
			return warning
		}
		return ""
	}
	warnings := []string{}
	if err := checkSource(config.TextPlanPath, config.TextPlanEnabled, "TXT", "GRADE TXT", s.loadTextPlan); err != "" {
		warnings = append(warnings, err)
	}
	if err := checkSource(config.MapPlanPath, config.MapPlanEnabled, "MAPA", "MAPA TXT", s.loadMapPlan); err != "" {
		warnings = append(warnings, err)
	}
	return nearest, strings.Join(warnings, " | ")
}
func (a *App) upcoming(w http.ResponseWriter, r *http.Request) {
	now := time.Now()
	next, planError := a.store.nextUpcoming(now)
	send(w, map[string]any{"next": next, "textError": planError, "serverTime": now.Format(time.RFC3339)})
}
