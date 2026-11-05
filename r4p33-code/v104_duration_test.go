package main

import (
	"testing"
	"time"
)

func TestV104MetadataRefreshTrimsUntouchedTXTInQueue(t *testing.T) {
	a, tr := testApp(t)
	today := time.Now()
	grade := makeTXTFolder(t, a.store.dir, "GRADE", weekdayNames[today.Weekday()], "10:05 "+tr[0].Code+", "+tr[1].Code+", "+tr[2].Code+"\n")
	if err := a.store.update(func(st *State) error {
		st.Settings.TextPlanEnabled, st.Settings.TextPlanPath = true, grade
		st.Settings.GradeBlockMinutes = 10
		st.Settings.BlockOverrunSeconds = 60
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	planTime := time.Date(today.Year(), today.Month(), today.Day(), 10, 0, 0, 0, today.Location())
	before := a.store.planWindow(planTime, 1)
	if len(before.Blocks) != 1 || before.Blocks[0].UnknownDurations != 3 || before.Blocks[0].PlannedSeconds != 0 {
		t.Fatal("preview must flag missing audio metadata", before.Blocks)
	}
	if n, err := a.store.feedTXT(planTime); err != nil || n != 1 || len(a.store.state.Queue) != 3 {
		t.Fatal("unknown durations must not silently discard audio", n, err, a.store.state.Queue)
	}
	items := []map[string]any{
		{"id": tr[0].ID, "duration": 300},
		{"id": tr[1].ID, "duration": 300},
		{"id": tr[2].ID, "duration": 300},
	}
	r := request(t, a, "POST", "/api/durations", map[string]any{"items": items}, "", "", true)
	if r.Code != 200 || len(a.store.state.Queue) != 2 {
		t.Fatal("learning file duration should recalculate an unplayed block", r.Body.String(), a.store.state.Queue)
	}
	for i, q := range a.store.state.Queue {
		if q.PlanLength != 2 || q.PlanIndex != i {
			t.Fatal("metadata recalculation broke source revision indices", a.store.state.Queue)
		}
	}
	// The queued block is already marked loaded; its metadata can still be
	// inspected using the same selection helper without changing the TXT.
	refs := []string{tr[0].ID, tr[1].ID, tr[2].ID}
	indices, total, discarded := txtDurationPositions(&a.store.state, refs, nil, "musical")
	if len(indices) != 2 || total != 600 || discarded != 1 || txtUnknownDurations(&a.store.state, refs, nil, indices) != 0 {
		t.Fatal("new duration calculation incorrect", indices, total, discarded)
	}
}
