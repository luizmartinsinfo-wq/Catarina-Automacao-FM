package main

import "math"

// TXT limits act on complete items only. They never edit the source TXT,
// trim a recording, or affect manually inserted blocks. Zero disables a limit.
// An oversized first recording remains intact rather than leaving a silent slot.
// An explicit PAUSA is always preserved, including after discarded recordings.
// GRADE musical may skip an oversized candidate and continue looking for a
// shorter later recording that fits, without changing their relative order.
// MAPA commercial retains strict prefix order to avoid prioritizing a later
// paid spot over an earlier one.
func txtDurationPositions(st *State, references, chosen []string, kind string) ([]int, float64, int) {
	minutes := st.Settings.GradeBlockMinutes
	if kind == "commercial" {
		minutes = st.Settings.MapBlockMinutes
	}
	positions := make([]int, 0, len(references))
	total := 0.0
	if minutes == 0 {
		for i, ref := range references {
			positions = append(positions, i)
			total += txtReferenceSeconds(st, ref, selectedAt(chosen, i))
		}
		return positions, total, 0
	}
	limit := float64(minutes * 60)
	maximum := limit + float64(st.Settings.BlockOverrunSeconds)
	finished := false
	discarded := 0
	for i, ref := range references {
		if finished && ref != "@PAUSA" {
			discarded++
			continue
		}
		seconds := txtReferenceSeconds(st, ref, selectedAt(chosen, i))
		if ref != "@PAUSA" && seconds > 0 && total > 0 && total+seconds > maximum+0.001 {
			if kind != "musical" {
				finished = true
			}
			discarded++
			continue
		}
		positions = append(positions, i)
		total += seconds
		if total >= limit {
			finished = true
		}
	}
	return positions, total, discarded
}

func selectedAt(chosen []string, index int) string {
	if index >= 0 && index < len(chosen) {
		return chosen[index]
	}
	return ""
}

func txtReferenceSeconds(st *State, reference, selected string) float64 {
	if selected != "" {
		reference = selected
	}
	for _, track := range st.Tracks {
		if track.ID == reference {
			seconds := effectiveDuration(track)
			if seconds > 0 && !math.IsNaN(seconds) && !math.IsInf(seconds, 0) {
				return seconds
			}
			break
		}
	}
	return 0
}

// Only registered files can have unknown fixed durations. Dynamic commands
// such as HC/TTS are excluded because their runtime length is not yet known.
func txtUnknownDurations(st *State, references, chosen []string, positions []int) int {
	unknown := 0
	for _, i := range positions {
		ref := references[i]
		if selected := selectedAt(chosen, i); selected != "" {
			ref = selected
		}
		for _, track := range st.Tracks {
			if track.ID == ref {
				if effectiveDuration(track) <= 0 {
					unknown++
				}
				break
			}
		}
	}
	return unknown
}

// Reconciliation identifies complete TXT blocks by their dense PlanIndex and
// PlanLength fields. Recompute those after excluding any overflow positions.
func numberTXTEntries(entries []Entry) {
	for i := range entries {
		entries[i].PlanIndex = i
		entries[i].PlanLength = len(entries)
	}
}
