package main

// The anchor is usable only until its neighbouring playback position has
// passed. A time-of-day alone is insufficient: soft blocks may run late.
func disabledBlockAnchorStillAhead(st *State, anchor DisabledBlockAnchor) bool {
 if anchor.AfterID != "" {
  if _, onAir := st.ActivePlaybacks[anchor.AfterID]; onAir { return false }
  for _, played := range st.Played {
   if played.EntryID == anchor.AfterID { return false }
  }
 }
 for _, entry := range st.Queue {
  if entry.ID == anchor.AfterID && anchor.AfterID != "" { return true }
  if entry.ID == anchor.BeforeID && anchor.BeforeID != "" { return true }
 }
 // The previous item is still on air: activating after it is safe.
 if anchor.AfterID == "" && anchor.BeforeID != "" {
  if _, onAir := st.ActivePlaybacks[anchor.BeforeID]; onAir { return true }
 }
 // Both neighbours have disappeared. Never insert an old block at the
 // current queue tail: that would replay a time slot already passed.
 return false
}

// Disabled-block anchors are display metadata only. The actual on-air queue
// still excludes disabled audio, so the WASAPI transport never plays it.
func rememberDisabledBlockAnchor(st *State, blockID string) {
	if st.DisabledBlockAnchors == nil {
		st.DisabledBlockAnchors = make(map[string]DisabledBlockAnchor)
	}
	first, last := -1, -1
	for i, en := range st.Queue {
		if en.BlockID == blockID {
			if first < 0 {
				first = i
			}
			last = i
		}
	}
	if first < 0 {
		return
	}
	anchor := DisabledBlockAnchor{Position: first}
	for _, entry := range st.Queue {
		if entry.BlockID == blockID {
			anchor.Pending = append(anchor.Pending, entry)
		}
	}
	if first > 0 {
		anchor.BeforeID = st.Queue[first-1].ID
	}
	if last+1 < len(st.Queue) {
		anchor.AfterID = st.Queue[last+1].ID
	}
	st.DisabledBlockAnchors[blockID] = anchor
}

func restoreDisabledBlockAtAnchor(st *State, blockID string, entries []Entry) bool {
	anchor, ok := st.DisabledBlockAnchors[blockID]
	if !ok || len(entries) == 0 {
		return false
	}
	delete(st.DisabledBlockAnchors, blockID)
	for i, en := range st.Queue {
		if anchor.AfterID != "" && en.ID == anchor.AfterID {
			insertEntries(st, i, entries)
			return true
		}
	}
	for i, en := range st.Queue {
		if anchor.BeforeID != "" && en.ID == anchor.BeforeID {
			insertEntries(st, i+1, entries)
			return true
		}
	}
	// Both neighbours may have finished while the block was disabled.
	// Let the normal chronological insertion decide in that situation.
	return false
}
