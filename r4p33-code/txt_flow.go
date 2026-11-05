package main

import (
	"time"
)

// Soft TXT blocks are a continuous sequence, including across midnight. Keep
// enough real entries in the on-air queue without crossing an upcoming hard
// start (!HH:MM). A change of calendar date is not a pause command: the next
// day's soft blocks can play early when the station is ahead of schedule.
// Hard blocks still enter through dueAll at their exact minute.
func (s *Store) feedTXT(now time.Time) (int, error) {
	return s.feedTXTFrom(now, now, false)
}

// Used only on a cold start. A soft block from a few minutes ago can be the
// closest to the clock, but overdue hard-start blocks cannot fire late.
func (s *Store) feedTXTOnStartup(now, anchor time.Time) (int, error) {
	return s.feedTXTFrom(now, anchor, true)
}

func (s *Store) feedTXTFrom(now, anchor time.Time, startup bool) (int, error) {
	s.mu.Lock()
	settings := s.state.Settings
	// An interview can leave an older block at the head of the queue. Use
	// the last scheduled block as a catch-up cursor; otherwise a later tick
	// would load only upcoming hours and silently omit the intervening TXT.
	windowStart := anchor
	latestScheduled := time.Time{}
	for _, entry := range s.state.Queue {
		when, err := time.Parse(time.RFC3339, entry.ScheduledAt)
		if err == nil && when.Format("2006-01-02") == now.Format("2006-01-02") && when.Before(now) && when.After(latestScheduled) {
			latestScheduled = when
		}
	}
	if !latestScheduled.IsZero() {
		windowStart = latestScheduled
	}
	if (!settings.TextPlanEnabled && !settings.MapPlanEnabled) || s.state.PauseHold || len(s.state.Queue) >= 12 || (len(s.state.Queue) > 0 && !s.lastTXTFeed.IsZero() && now.Sub(s.lastTXTFeed) >= 0 && now.Sub(s.lastTXTFeed) < 8*time.Second) {
		s.mu.Unlock()
		return 0, nil
	}
	s.lastTXTFeed = now
	s.mu.Unlock()

	// Serialize with the TXT editor so the preview and the queued sequence are
	// always based on one consistent version of the saved files.
	s.planWriteMu.Lock()
	defer s.planWriteMu.Unlock()
	// The operator's preview horizon must not limit the actual playlist.
	// Search at least 24 hours so an early finish near midnight still finds
	// the next day's soft block even when the preview shows only 1 hour.
	feedHours := settings.PlanHours
	if feedHours < 24 {
		feedHours = 24
	}
	view := s.planWindow(windowStart, feedHours)
	chosen := []PlanWindowBlock{}
	items := 0
	for _, block := range view.Blocks {
		// The planning view retains disabled/removed placeholders so the DJ
		// can restore them. They must NEVER return to playout until restored.
		if block.Disabled || block.Removed {
			continue
		}
		at, err := time.Parse(time.RFC3339, block.At)
		// Tomorrow's early-morning blocks may follow tonight's final song
		// without silence. Never enqueue a block almost 24 hours away simply
		// because the operator enabled a 24-hour planning preview: that would
		// insert tomorrow evening's MAPA into tonight's running sequence.
		// Today's entries keep their normal continuous-feed semantics.
		if err == nil && at.Format("2006-01-02") != now.Format("2006-01-02") && at.After(now.Add(8*time.Hour)) {
			break
		}
		if startup && err == nil && block.Hard && at.Before(now.Truncate(time.Minute)) {
			continue // !HH:MM never starts after its exact minute.
		}
		if err != nil || (block.Hard && !at.Before(now)) {
			break
		}
		if len(chosen) >= 8 || items >= 24 {
			break
		}
		chosen = append(chosen, block)
		items += len(block.TrackIDs)
	}
	// Fresh starts begin with upcoming TXT blocks. Already queued overdue
	// blocks are preserved by the ordering routine above.
	if len(chosen) == 0 {
		return 0, nil
	}
	added := 0
	err := s.update(func(st *State) error {
		if st.PauseHold || len(st.Queue) >= 12 || (!st.Settings.TextPlanEnabled && !st.Settings.MapPlanEnabled) {
			return nil
		}
		for _, block := range chosen {
			if (block.Source == "GRADE" && (!st.Settings.TextPlanEnabled || st.Settings.TextPlanPath != settings.TextPlanPath)) || (block.Source == "MAPA" && (!st.Settings.MapPlanEnabled || st.Settings.MapPlanPath != settings.MapPlanPath)) {
				continue
			}
			// The key must identify the scheduled civil day, even when a
			// tomorrow soft block is played before midnight today. Otherwise
			// dueAll could play it again at 00:00 or hide today's block.
			runAt, parseErr := time.Parse(time.RFC3339, block.At)
			if parseErr != nil {
				continue
			}
			runKey := block.ScheduleID + "/" + runAt.Format("2006-01-02")
			if st.PlanOverrides[runKey] != "" {
				continue
			}
			if st.Runs[runKey] {
				continue
			}
			clock := block.At[11:16]
			kind := block.Kind
			name := "Grade musical · " + clock
			if kind == "commercial" {
				name = "Bloco comercial · " + clock
			}
			ids := block.TrackIDs
			entries := make([]Entry, 0, len(ids))
			positions, _, _ := txtDurationPositions(st, ids, block.ChosenTrackIDs, kind)
			for _, index := range positions {
				ref := ids[index]
				if !entryExists(st, ref) {
					continue
				}
				if checkGradePlacement(st, kind, ref) != nil {
					continue
				}
				preselected := ""
				if index < len(block.ChosenTrackIDs) {
					preselected = block.ChosenTrackIDs[index]
				}
				entries = append(entries, Entry{ID: uid(), TrackID: ref, SelectedTrackID: preselected, PlanRevision: block.Revision, PlanLength: len(ids), PlanIndex: index, Source: block.Source + " TXT · " + clock, BlockID: runKey, BlockName: name, ProgramName: block.ProgramName, BlockKind: kind, ScheduledAt: block.At})
			}
			numberTXTEntries(entries)
			if when, e := time.Parse(time.RFC3339, block.At); e == nil {
				entries = autoLocutionEntries(st, when, entries)
			}
			insertTXTBlockOrdered(st, entries, false)
			st.Runs[runKey] = true
			added++
		}
		preselectQueuedAudio(st, now)
		return nil
	})
	if err == nil && added > 0 && !runningGoTests() {
		// A new GRADE can contain a recently registered or newly copied
		// folder. Fill its SelectedTrackID outside the on-air critical path.
		go s.refreshUnresolvedQueuedFolders(now)
	}
	return added, err
}
