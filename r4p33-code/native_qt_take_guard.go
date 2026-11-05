package main

import (
	"errors"
	"strings"
	"time"
)

// The initial Qt PLAY supports a real audio file or a folder-code selection.
// PAUSA, readings, clock announcements and TTS must remain visible in the
// queue until the native UI can honor their full operational semantics.
func validateQtTakeHead(st *State, expectedEntryID string) error {
	if st.PauseHold {
		return errors.New("grade em PAUSA; conclua o comando na interface atual")
	}
	if expectedEntryID == "" || len(st.Queue) == 0 || st.Queue[0].ID != expectedEntryID {
		return errors.New("a fila mudou antes do PLAY Qt; atualize o estúdio")
	}
	ref := st.Queue[0].TrackID
	if ref == "@HC" {
		if st.Queue[0].SelectedTrackID == "" {
			if _, ready := qtFileClockTrack(st, time.Now()); ready {
				return nil
			}
		}
		return errors.New("HC Qt requer arquivo HHMM.mp3 valido no banco de horas configurado")
	}
	if strings.HasPrefix(ref, speechPrefix) || strings.HasPrefix(ref, smartPrefix) {
		if _, ready := qtPreparedVoice(st, st.Queue[0], time.Now()); ready {
			return nil
		}
		return errors.New("TTS ainda nao gerado, expirado ou com trilha; prepare na interface atual")
	}
	if strings.HasPrefix(ref, "@") && !strings.HasPrefix(ref, folderPrefix) {
		return errors.New("esta entrada requer PAUSA, leitura, TTS ou outro comando da interface atual")
	}
	return nil
}
