package main

import "testing"

func TestNextAudioCandidateNeverTreatsCommandsAsDirectAudio(t *testing.T) {
	tests := []struct {
		name   string
		entry  Entry
		track  Track
		exists bool
		pause  bool
		want   string
	}{
		{"grade vazia", Entry{}, Track{}, false, false, "sem_entrada"},
		{"pausa ativa", Entry{ID: "1", TrackID: "music-1"}, Track{}, false, true, "grade_em_pausa"},
		{"marcador de pausa", Entry{ID: "1", TrackID: "@PAUSA"}, Track{}, false, false, "comando_pausa"},
		{"pasta programada", Entry{ID: "1", TrackID: "@FOLDER:1", SelectedTrackID: "music-1"}, Track{ID: "music-1", Path: "song.mp3"}, true, false, "requer_resolucao_do_motor"},
		{"faixa preselecionada difere", Entry{ID: "1", TrackID: "music-1", SelectedTrackID: "music-2"}, Track{ID: "music-1", Path: "song.mp3"}, true, false, "requer_resolucao_do_motor"},
		{"tts", Entry{ID: "1", TrackID: "@TTS:1"}, Track{}, false, false, "requer_resolucao_do_motor"},
		{"hora certa", Entry{ID: "1", TrackID: "@HC"}, Track{}, false, false, "requer_resolucao_do_motor"},
		{"arquivo ausente", Entry{ID: "1", TrackID: "music-1"}, Track{}, false, false, "arquivo_nao_resolvido"},
		{"arquivo trocado", Entry{ID: "1", TrackID: "music-1"}, Track{ID: "music-2", Path: "song.mp3"}, true, false, "arquivo_nao_resolvido"},
		{"musica direta", Entry{ID: "1", TrackID: "music-1"}, Track{ID: "music-1", Kind: "music", Path: "song.mp3"}, true, false, "arquivo_direto"},
		{"comercial direto", Entry{ID: "1", TrackID: "ad-1"}, Track{ID: "ad-1", Kind: "commercial", Path: "ad.mp3"}, true, false, "arquivo_direto"},
		{"leitura manual", Entry{ID: "1", TrackID: "read-1"}, Track{ID: "read-1", Kind: "reading", Path: "text.txt"}, true, false, "leitura_manual"},
	}
	for _, tt := range tests {
		t.Run(tt.name, func(t *testing.T) {
			got := classifyNextAudioCandidate(tt.entry, tt.track, tt.exists, tt.pause)
			if got.Status != tt.want {
				t.Fatalf("status = %q, esperado %q", got.Status, tt.want)
			}
		})
	}
}
