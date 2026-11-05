package main

import (
	"reflect"
	"sort"
	"time"
)

// Restore chronological order without losing an overdue block. The operator
// may deliberately delay playout for an interview; only an explicit exclusion
// or "começar daqui" is allowed to discard pending entries.
func sortClockQueue(st *State) {
	type group struct {
		entries   []Entry
		scheduled bool
		at        time.Time
		kind      string
	}
	groups := []group{}
	index := map[string]int{}
	for _, en := range st.Queue {
		when, err := time.Parse(time.RFC3339, en.ScheduledAt)
		scheduled := en.ScheduledAt != "" && err == nil
		// Only scheduled entries with the same block id are coalesced. Standalone
		// manual entries are preserved in their operator-selected relative order.
		if scheduled && en.BlockID != "" {
			if i, ok := index[en.BlockID]; ok {
				groups[i].entries = append(groups[i].entries, en)
				continue
			}
			index[en.BlockID] = len(groups)
		}
		groups = append(groups, group{entries: []Entry{en}, scheduled: scheduled, at: when, kind: en.BlockKind})
	}
	// Manual, unscheduled entries keep their operator-chosen positions. Sort
	// only the timestamped group slots, keeping each complete block together.
	scheduledGroups := make([]group, 0, len(groups))
	for _, g := range groups {
		if g.scheduled {
			scheduledGroups = append(scheduledGroups, g)
		}
	}
	sort.SliceStable(scheduledGroups, func(i, j int) bool {
		a, b := scheduledGroups[i], scheduledGroups[j]
		if !a.at.Equal(b.at) {
			return a.at.Before(b.at)
		}
		if a.kind != b.kind {
			return a.kind == "commercial"
		}
		return false
	})
	st.Queue = make([]Entry, 0, len(st.Queue))
	next := 0
	for _, g := range groups {
		if g.scheduled {
			g = scheduledGroups[next]
			next++
		}
		st.Queue = append(st.Queue, g.entries...)
	}
}

// The clock watcher runs while the application is open but idle, not only
// after its first launch. Keep I/O out of the steady-state tick when the
// chronological order is already correct.
func (s *Store) alignClockQueueIfIdle(_ time.Time) (bool, error) {
	s.mu.Lock()
	if len(s.state.ActivePlaybacks) > 0 || s.state.PauseHold || len(s.state.Queue) == 0 {
		s.mu.Unlock()
		return false, nil
	}
	before := append([]Entry{}, s.state.Queue...)
	candidate := State{Queue: append([]Entry{}, before...)}
	sortClockQueue(&candidate)
	changed := !reflect.DeepEqual(before, candidate.Queue)
	s.mu.Unlock()
	if !changed {
		return false, nil
	}
	err := s.update(func(st *State) error {
		if len(st.ActivePlaybacks) == 0 && !st.PauseHold {
			sortClockQueue(st)
		}
		return nil
	})
	return err == nil, err
}
