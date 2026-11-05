package main

import "time"

type namedClockSchedule struct {
	Source string
	Kind   string
	Block  Schedule
}

// Reuse schedule recurrence/date rules and the same commercial-first order
// as the visible queue. This is a forecast, never permission to run TAKE.
func imminentClockPriority(now, until time.Time, runs map[string]bool, planned []namedClockSchedule) *UpcomingBlock {
	var nearest *UpcomingBlock
	for _, scheduled := range planned {
		at, ok := nextOccurrence(scheduled.Block, runs, now)
		if !ok || at.After(until) {
			continue
		}
		candidate := UpcomingBlock{
			Kind: scheduled.Kind, At: at, Name: scheduled.Block.Name,
			Source: scheduled.Source, HardStart: scheduled.Block.HardStart,
		}
		if prefersUpcoming(candidate, nearest) {
			nearest = &candidate
		}
	}
	return nearest
}

func (a *App) imminentClock(now time.Time, remainingSec float64) *UpcomingBlock {
	if remainingSec <= 0 || remainingSec > 86400 {
		return nil
	}
	until := now.Add(time.Duration(remainingSec * float64(time.Second)))
	a.store.mu.Lock()
	st := &a.store.state
	settings := st.Settings
	runs := make(map[string]bool, len(st.Runs))
	for k, v := range st.Runs {
		runs[k] = v
	}
	planned := make([]namedClockSchedule, 0, len(st.Schedules)+len(st.Campaigns))
	add := func(source string, q Schedule) {
		kind := q.BlockKind
		if kind == "" {
			kind = referenceBlockKind(st, q.TrackIDs)
		}
		planned = append(planned, namedClockSchedule{Source: source, Kind: kind, Block: q})
	}
	for _, q := range st.Schedules {
		if settings.MapPlanEnabled && (q.BlockKind == "commercial" || referenceBlockKind(st, q.TrackIDs) == "commercial") {
			continue
		}
		add("AGENDAMENTO", q)
	}
	for _, q := range campaignSchedules(st) {
		q.BlockKind = "commercial"
		add("CAMPANHA", q)
	}
	a.store.mu.Unlock()
	a.store.planMu.Lock()
	if settings.TextPlanEnabled {
		for _, q := range a.store.planStatus.Blocks {
			planned = append(planned, namedClockSchedule{Source: "GRADE", Kind: "musical", Block: q})
		}
	}
	if settings.MapPlanEnabled {
		for _, q := range a.store.mapStatus.Blocks {
			planned = append(planned, namedClockSchedule{Source: "MAPA", Kind: "commercial", Block: q})
		}
	}
	a.store.planMu.Unlock()
	// Crossing midnight requires the next day's TXT scan. Avoid warming
	// a now-obsolete music selection before that independent scan occurs.
	if settings.TextPlanEnabled || settings.MapPlanEnabled {
		if now.Format("2006-01-02") != until.Format("2006-01-02") {
			return &UpcomingBlock{Kind: "aguardando_txt", At: until, Source: "DIA_SEGUINTE"}
		}
	}
	return imminentClockPriority(now, until, runs, planned)
}
