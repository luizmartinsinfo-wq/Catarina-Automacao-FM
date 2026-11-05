package main

import (
	"errors"
	"time"
)

var errInsertionChanged = errors.New("o item selecionado saiu da programação; selecione novamente o local de inserção")

// Anchors are resolved in the SAME store update as the insertion. In particular,
// an audio finishing during a double-click must never silently append elsewhere.
type QueueInsertion struct {
	BeforeID        string `json:"beforeId"`
	AfterID         string `json:"afterId"`
	AfterPlaybackID string `json:"afterPlaybackId"`
}

func insertionPosition(st *State, a QueueInsertion) (int, error) {
	n := 0
	for _, id := range []string{a.BeforeID, a.AfterID, a.AfterPlaybackID} {
		if id != "" {
			n++
		}
	}
	if n > 1 {
		return 0, errors.New("informe somente um local de inserção")
	}
	if a.BeforeID != "" || a.AfterID != "" {
		for i, en := range st.Queue {
			if en.ID == a.BeforeID {
				return i, nil
			}
			if en.ID == a.AfterID {
				return i + 1, nil
			}
		}
		if a.AfterID != "" {
			return 0, errInsertionChanged
		}
		return 0, errors.New("a fila mudou durante o arraste; tente novamente")
	}
	if a.AfterPlaybackID != "" {
		var last PlaybackRecord
		for _, rec := range st.ActivePlaybacks {
			at, _ := time.Parse(time.RFC3339Nano, rec.StartedAt)
			previous, _ := time.Parse(time.RFC3339Nano, last.StartedAt)
			if last.EntryID == "" || at.After(previous) {
				last = rec
			}
		}
		if last.EntryID != a.AfterPlaybackID {
			return 0, errInsertionChanged
		}
		return 0, nil
	}
	return len(st.Queue), nil
}
func insertEntries(st *State, position int, entries []Entry) {
	next := append([]Entry{}, st.Queue[:position]...)
	next = append(next, entries...)
	st.Queue = append(next, st.Queue[position:]...)
}
