package main

import "errors"

// Operator rules are enforced by the API, not only by disabled buttons.
// These flags will later be resolved per authenticated locutor account.
func canRemoveBlock(st *State, kind string) error {
	switch kind {
	case "commercial":
		if !st.Settings.AllowRemoveAdBlocks {
			return errors.New("a exclusão de blocos comerciais está bloqueada em Ajustes > Regras")
		}
	case "musical", "music":
		if !st.Settings.AllowRemoveMusicBlocks {
			return errors.New("a exclusão de blocos musicais está bloqueada em Ajustes > Regras")
		}
	}
	return nil
}

func canRemoveEntry(st *State, entry Entry) error {
	if !st.Settings.AllowRemoveJingles {
		if gradeReferenceKind(st, entry.TrackID) == "jingle" || gradeReferenceKind(st, entry.SelectedTrackID) == "jingle" {
			return errors.New("a exclusão de vinhetas está bloqueada em Ajustes > Regras")
		}
		for _, item := range st.Tracks {
			if item.ID == entry.TrackID && item.Kind == "jingle" {
				return errors.New("a exclusão de vinhetas está bloqueada em Ajustes > Regras")
			}
		}
	}
	return nil
}

func canDiscardEntries(st *State, entries []Entry) error {
	checked := map[string]bool{}
	for _, entry := range entries {
		if err := canRemoveEntry(st, entry); err != nil {
			return err
		}
		if entry.BlockID == "" || checked[entry.BlockID] {
			continue
		}
		checked[entry.BlockID] = true
		if err := canRemoveBlock(st, entry.BlockKind); err != nil {
			return err
		}
	}
	return nil
}
