package main

import (
	"strings"
	"time"
)

// An operator inserting a single audio or TTS inside a loaded TXT block is
// editing that on-air block. The added item inherits its group identity so no
// second header appears in the middle of the commercial or musical sequence.
// This is a queue edit; the source TXT is changed only through the TXT editor.
func copyQueueBlockContext(dst *Entry, src Entry) {
	if src.BlockID == "" {
		return
	}
	dst.BlockID = src.BlockID
	dst.BlockName = src.BlockName
	dst.BlockKind = src.BlockKind
	dst.ScheduledAt = src.ScheduledAt
	dst.ProgramName = src.ProgramName
	dst.Source = "Inserção manual · " + src.BlockName
	dst.PlanRevision = ""
	dst.PlanLength = 0
	dst.PlanIndex = 0
}

func repositionInBlock(dst *Entry, context Entry, st *State) {
	if context.BlockID != "" {
		copyQueueBlockContext(dst, context)
		return
	}
	dst.BlockID, dst.BlockName, dst.ProgramName, dst.ScheduledAt = "", "", "", ""
	dst.BlockKind, dst.Source, dst.PlanRevision, dst.PlanLength, dst.PlanIndex = referenceBlockKind(st, []string{dst.TrackID}), "Reposicionado manualmente", "", 0, 0
}

func selectedBlockContext(st *State, anchor QueueInsertion, at int) (Entry, bool) {
	if anchor.AfterPlaybackID != "" {
		if rec, ok := st.ActivePlaybacks[anchor.AfterPlaybackID]; ok && rec.BlockID != "" {
			for _, queued := range st.Queue {
				if queued.BlockID == rec.BlockID {
					return queued, true
				}
			}
			return Entry{BlockID: rec.BlockID, BlockName: rec.BlockName, BlockKind: rec.BlockKind, ScheduledAt: "", Source: rec.Source}, true
		}
	}
	if anchor.AfterID != "" && at > 0 && st.Queue[at-1].BlockID != "" {
		return st.Queue[at-1], true
	}
	if anchor.BeforeID != "" && at < len(st.Queue) && st.Queue[at].BlockID != "" {
		return st.Queue[at], true
	}
	return Entry{}, false
}

// When an insertion is itself a prebuilt block (saved template), move it to a
// boundary rather than splitting another block. For individual files, inherit
// the selected block instead; new entries remain in exactly the chosen order.
func insertWithBlockContext(st *State, at int, entries []Entry, anchor QueueInsertion) {
	if len(entries) == 0 {
		return
	}
	selected, found := selectedBlockContext(st, anchor, at)
	if found && entries[0].BlockID == "" {
		for i := range entries {
			copyQueueBlockContext(&entries[i], selected)
		}
	} else if found && entries[0].BlockID != "" {
		for at < len(st.Queue) && st.Queue[at].BlockID == selected.BlockID {
			at++
		}
	}
	insertEntries(st, at, entries)
}

func isTXTQueueEntry(en Entry) bool {
	return strings.HasPrefix(en.BlockID, "txt-") && en.ScheduledAt != ""
}

func compareTXTBlocks(a, b Entry) int {
	left, le := time.Parse(time.RFC3339, a.ScheduledAt)
	right, re := time.Parse(time.RFC3339, b.ScheduledAt)
	if le == nil && re == nil {
		if left.Before(right) {
			return -1
		}
		if left.After(right) {
			return 1
		}
	} else if a.ScheduledAt != b.ScheduledAt {
		if a.ScheduledAt < b.ScheduledAt {
			return -1
		}
		return 1
	}
	// At equal HH:MM, MAPA always leads, regardless of import order.
	if a.BlockKind == "commercial" && b.BlockKind != "commercial" {
		return -1
	}
	if b.BlockKind == "commercial" && a.BlockKind != "commercial" {
		return 1
	}
	return 0
}

// Inserts a complete TXT block at a group boundary. It repairs the common
// case of a MAPA entry being registered later than a musical block for the
// same minute, without sorting individual songs or splitting any block.
func insertTXTBlockOrdered(st *State, entries []Entry, preferFront bool) {
	if len(entries) == 0 {
		return
	}
	at := len(st.Queue)
	if preferFront {
		at = 0
	}
	for i, queued := range st.Queue {
		if !isTXTQueueEntry(queued) {
			continue
		}
		if compareTXTBlocks(entries[0], queued) < 0 {
			at = i
			for at > 0 && st.Queue[at-1].BlockID == queued.BlockID {
				at--
			}
			break
		}
		if preferFront { // Keep pending manual items after a clock-due TXT block.
			at = i + 1
			for at < len(st.Queue) && st.Queue[at].BlockID == queued.BlockID {
				at++
			}
		}
	}
	// Never insert a normal (non-!) block inside the unplayed tail of the
	// currently playing block. The on-air portion finishes as one unit.
	if at == 0 && len(st.Queue) > 0 {
		for _, active := range st.ActivePlaybacks {
			if active.BlockID != "" && active.BlockID == st.Queue[0].BlockID {
				for at < len(st.Queue) && st.Queue[at].BlockID == active.BlockID {
					at++
				}
				break
			}
		}
	}
	insertEntries(st, at, entries)
}

func scheduledGroups(entries []Entry) [][]Entry {
	groups := [][]Entry{}
	for _, en := range entries {
		if len(groups) == 0 || en.BlockID == "" || groups[len(groups)-1][0].BlockID != en.BlockID {
			groups = append(groups, []Entry{en})
		} else {
			groups[len(groups)-1] = append(groups[len(groups)-1], en)
		}
	}
	return groups
}

// Every block passed here is due at the same clock minute. This guarantees
// COMERCIAL -> MUSICAL even if the musical TXT uses ! and MAPA does not.
func commercialFirstGroups(entries []Entry) []Entry {
	groups := scheduledGroups(groupCommercialEntries(entries))
	ordered := make([]Entry, 0, len(entries))
	for _, commercial := range []bool{true, false} {
		for _, group := range groups {
			if (group[0].BlockKind == "commercial") == commercial {
				ordered = append(ordered, group...)
			}
		}
	}
	return ordered
}
