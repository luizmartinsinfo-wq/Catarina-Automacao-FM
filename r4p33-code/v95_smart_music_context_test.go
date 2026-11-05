package main

import (
	"context"
	"strings"
	"testing"
	"time"
)

func TestV95NextSongFromSelectedTXTFolderTrack(t *testing.T) {
	st := State{
		Tracks: []Track{
			{ID: "sertanejo", Title: "Saudade Sua", Artist: "Lauana Prado", Kind: "music"},
			{ID: "outro", Title: "Música posterior", Kind: "music"},
		},
		Queue: []Entry{
			{ID: "drop", TrackID: smartPrefix + "musical"},
			{ID: "folder", TrackID: folderPrefix + "sertanejas", SelectedTrackID: "sertanejo", BlockKind: "musical"},
			{ID: "later", TrackID: "outro"},
		},
	}
	previous, selected, signature := smartMusicContext(&st, "drop")
	if previous == "" || selected.ID != "sertanejo" || selected.Title != "Saudade Sua" || signature == "" {
		t.Fatalf("não identificou o MP3 escolhido dentro da pasta: %+v, %q", selected, previous)
	}

	// The spoken preview should name the selected track, never the folder.
	a := &App{}
	st.TTSPresets = []TTSPreset{{ID: "voz", Name: "Locutor", Provider: "google", Voice: "Kore", Speed: 1}}
	st.SpeechAutomation.DefaultPresetID = "voz"
	script := SmartScript{ID: "musical", Mode: "template", Text: "A seguir: {{proxima_musica}}."}
	draft, err := a.smartDraftForEntry(context.Background(), st, script, time.Now(), "drop")
	if err != nil || !strings.Contains(draft.Text, "Lauana Prado") || !strings.Contains(draft.Text, "Saudade Sua") || strings.Contains(draft.Text, "Pasta") {
		t.Fatalf("TTS não usou a próxima música da grade: %q, %v", draft.Text, err)
	}

	// Replanning a folder to another song must invalidate cached speech.
	st.Queue[1].SelectedTrackID = "outro"
	_, other, modifiedSignature := smartMusicContext(&st, "drop")
	if other.ID != "outro" || signature == modifiedSignature {
		t.Fatalf("replanejamento não atualizou música/assinatura: %q, %q", other.ID, modifiedSignature)
	}
}

func TestV95NextSongRespectsQueuePositionAndUnknownSelection(t *testing.T) {
	st := State{
		Tracks: []Track{
			{ID: "before", Title: "Anterior", Kind: "music"},
			{ID: "after", Title: "Seguinte", Kind: "music"},
			{ID: "ad", Title: "Publicidade", Kind: "commercial"},
		},
		Queue: []Entry{
			{ID: "previous", TrackID: "before"},
			{ID: "drop", TrackID: smartPrefix + "musical"},
			{ID: "commercial", TrackID: "ad"},
			{ID: "unknown", TrackID: folderPrefix + "sem-selecao", SelectedTrackID: "inexistente"},
			{ID: "song", TrackID: "after"},
		},
	}
	_, next, _ := smartMusicContext(&st, "drop")
	if next.ID != "after" {
		t.Fatalf("a próxima música precisa ser após o drop e ignorar seleção sem MP3: %+v", next)
	}
	_, next, _ = smartMusicContext(&st, "")
	if next.ID != "before" {
		t.Fatalf("prévia geral deve considerar a primeira faixa da fila: %+v", next)
	}
}
