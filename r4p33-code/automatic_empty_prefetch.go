package main

import (
	"errors"
)

// Only a known entry already in the queue may be reserved for PCM overlap.
// Autonomous empty-queue draw is intentionally unavailable in LAB 2L.
func validateOverlapTake(st *State, allowOverlap, autoEmpty, nativeOfficial bool, expectedEntryID string) error {
	if !allowOverlap {
		if autoEmpty {
			return errors.New("antecipacao automatica exige uma transicao WASAPI ativa")
		}
		return nil
	}
	if autoEmpty {
		return errors.New("seleção independente da GRADE removida; aguarde os blocos TXT")
	}
	if len(st.Queue) == 0 || st.Queue[0].ID != expectedEntryID {
		return errors.New("a proxima entrada mudou; aguarde o termino")
	}
	return nil
}
