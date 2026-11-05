package main

import (
	"errors"
	"net/http"
	"strings"
	"time"
)

// A one-day operator override: neither GRADE TXT nor MAPA TXT is written.
// "removed" hides the contents but retains a compact restorable placeholder;
// "disabled" leaves the future contents visible but out of playout.
func (a *App) operateTXTPlanBlock(w http.ResponseWriter, r *http.Request) {
	if !a.requireLease(w, r) {
		return
	}
	var q struct {
		Action     string `json:"action"`
		ScheduleID string `json:"scheduleId"`
		At         string `json:"at"`
		Source     string `json:"source"`
	}
	if !decode(w, r, &q) {
		return
	}
	if q.Action != "disable" && q.Action != "remove" && q.Action != "enable" && q.Action != "start" {
		fail(w, errors.New("ação de bloco inválida"), 400)
		return
	}
	// Check against actual TXT, never trust an arbitrary name in the browser.
	// Starting from an earlier hour (e.g. 08:30 when it is already 09:00) is
	// permitted only when playback is stopped; browsing never changes playback.
	window := a.store.planWindow(time.Now(), 24)
	if q.Action == "start" {
		when, err := time.Parse(time.RFC3339, q.At)
		if err != nil {
			fail(w, errors.New("horário inválido para retornar na programação"), 400)
			return
		}
		day := when.In(time.Local)
		day = time.Date(day.Year(), day.Month(), day.Day(), 0, 0, 0, 0, time.Local)
		today := time.Now().In(time.Local)
		today = time.Date(today.Year(), today.Month(), today.Day(), 0, 0, 0, 0, time.Local)
		if day.Before(today.AddDate(0, 0, -7)) || day.After(today.AddDate(0, 0, 3)) {
			fail(w, errors.New("o retorno manual permite consultar até 7 dias anteriores"), 400)
			return
		}
		window = a.store.planWindowIncludingRuns(day, 24, true)
	}
	var target PlanWindowBlock
	found := false
	for _, candidate := range window.Blocks {
		if candidate.ScheduleID == q.ScheduleID && candidate.At == q.At && candidate.Source == q.Source {
			target = candidate
			found = true
			break
		}
	}
	if !found {
		fail(w, errors.New("este bloco mudou ou não foi encontrado no TXT; atualize a grade"), 409)
		return
	}
	when, err := time.Parse(time.RFC3339, target.At)
	if err != nil {
		fail(w, errors.New("horário do bloco inválido"), 400)
		return
	}
	key := target.ScheduleID + "/" + when.Format("2006-01-02")
	removed := 0
	err = a.store.update(func(st *State) error {
		if q.Action == "remove" {
			if err := canRemoveBlock(st, target.Kind); err != nil {
				return err
			}
			for _, en := range st.Queue {
				if en.BlockID == key {
					if err := canRemoveEntry(st, en); err != nil {
						return err
					}
				}
			}
		}
		if st.PlanOverrides == nil {
			st.PlanOverrides = map[string]string{}
		}
		if q.Action == "start" {
			toDiscard := []Entry{}
			for _, en := range st.Queue {
				date, e := time.Parse(time.RFC3339, en.ScheduledAt)
				if en.BlockID != key && (en.ScheduledAt == "" || e != nil || !date.After(when)) {
					toDiscard = append(toDiscard, en)
				}
			}
			if err := canDiscardEntries(st, toDiscard); err != nil {
				return err
			}
			if st.PauseHold || len(st.ActivePlaybacks) > 0 {
				return errors.New("pare o áudio no ar e conclua a PAUSA antes de iniciar de outro ponto")
			}
			if len(target.TrackIDs) == 0 {
				return errors.New("este bloco não possui arquivos para iniciar a programação")
			}
			entries := make([]Entry, 0, len(target.TrackIDs))
			positions, _, _ := txtDurationPositions(st, target.TrackIDs, target.ChosenTrackIDs, target.Kind)
			for _, i := range positions {
				ref := target.TrackIDs[i]
				if !entryExists(st, ref) {
					return errors.New("um dos arquivos do bloco não está cadastrado; atualize a grade")
				}
				picked := ""
				if i < len(target.ChosenTrackIDs) {
					picked = target.ChosenTrackIDs[i]
				}
				entries = append(entries, Entry{ID: uid(), TrackID: ref, SelectedTrackID: picked, PlanRevision: target.Revision, PlanLength: len(target.TrackIDs), PlanIndex: i, Source: target.Source + " TXT · " + when.Format("15:04"), BlockID: key, BlockName: target.Name, ProgramName: target.ProgramName, BlockKind: target.Kind, ScheduledAt: target.At})
			}
			numberTXTEntries(entries)
			// Skipping earlier future slots is a one-off, never a TXT edit.
			for _, previous := range window.Blocks {
				if previous.At < target.At && !previous.Removed {
					date, e := time.Parse(time.RFC3339, previous.At)
					if e == nil && !date.Before(time.Now()) {
						st.PlanOverrides[previous.ScheduleID+"/"+date.Format("2006-01-02")] = "removed"
					}
				}
			}
			kept := make([]Entry, 0, len(st.Queue))
			for _, en := range st.Queue {
				date, e := time.Parse(time.RFC3339, en.ScheduledAt)
				if en.ScheduledAt == "" || e != nil || !date.After(when) || en.BlockID == key {
					removed++
					if strings.HasPrefix(en.BlockID, "txt-") && en.BlockID != key {
						st.PlanOverrides[en.BlockID] = "removed"
					}
					continue
				}
				kept = append(kept, en)
			}
			st.Queue = append(entries, kept...)
			delete(st.PlanOverrides, key)
			st.Runs[key] = true
			return nil
		}
		if q.Action == "enable" {
			anchor, previouslyQueued := st.DisabledBlockAnchors[key]
			// A second click or a concurrent feeder must never duplicate an
			// already queued block when the operator restores it.
			for _, queued := range st.Queue {
				if queued.BlockID == key {
					delete(st.PlanOverrides, key)
					delete(st.DisabledBlockAnchors, key)
					st.Runs[key] = true
					return nil
				}
			}
			// A grey disabled block remains visible in its original slot after
			// playout has passed it. Never bring those old items back at the
			// current queue tail: that would repeat commercials on air.
			if previouslyQueued && !disabledBlockAnchorStillAhead(st, anchor) {
				return errors.New("este bloco já passou na reprodução; continua desativado na posição original")
			}
			if !previouslyQueued && when.Before(time.Now()) {
				return errors.New("o horário deste bloco já passou; não será reexecutado automaticamente")
			}
			delete(st.PlanOverrides, key)
			delete(st.Runs, key) // Future blocks may enter the normal clock again.
			// A previously queued block may already be past its clock minute.
			// Restore its actual entries now, or the normal forward-only feeder
			// would never pick it up and "Restaurar" would appear to do nothing.
			if when.Before(time.Now()) || previouslyQueued {
				entries := make([]Entry, 0, len(target.TrackIDs))
				if previouslyQueued && len(anchor.Pending) > 0 {
					for _, pending := range anchor.Pending {
						if entryExists(st, pending.TrackID) {
							entries = append(entries, pending)
						}
					}
				} else {
					positions, _, _ := txtDurationPositions(st, target.TrackIDs, target.ChosenTrackIDs, target.Kind)
					for _, i := range positions {
						ref := target.TrackIDs[i]
						if !entryExists(st, ref) {
							continue
						}
						picked := ""
						if i < len(target.ChosenTrackIDs) {
							picked = target.ChosenTrackIDs[i]
						}
						entries = append(entries, Entry{ID: uid(), TrackID: ref, SelectedTrackID: picked, PlanRevision: target.Revision, PlanLength: len(target.TrackIDs), PlanIndex: i, Source: target.Source + " TXT · " + when.Format("15:04"), BlockID: key, BlockName: target.Name, ProgramName: target.ProgramName, BlockKind: target.Kind, ScheduledAt: target.At})
					}
					numberTXTEntries(entries)
				}
				if len(entries) == 0 {
					return errors.New("os áudios deste bloco não estão mais cadastrados")
				}
				if !restoreDisabledBlockAtAnchor(st, key, entries) {
					insertTXTBlockOrdered(st, entries, false)
				}
				st.Runs[key] = true
			}
			delete(st.DisabledBlockAnchors, key)
			return nil
		}
		mode := "disabled"
		if q.Action == "remove" {
			mode = "removed"
			delete(st.DisabledBlockAnchors, key)
		} else {
			rememberDisabledBlockAnchor(st, key)
		}
		st.PlanOverrides[key] = mode
		remaining := make([]Entry, 0, len(st.Queue))
		for _, en := range st.Queue {
			if en.BlockID == key {
				removed++
				continue
			}
			remaining = append(remaining, en)
		}
		st.Queue = remaining
		return nil
	})
	if err != nil {
		fail(w, err, 400)
		return
	}
	send(w, map[string]any{"ok": true, "removed": removed})
}
