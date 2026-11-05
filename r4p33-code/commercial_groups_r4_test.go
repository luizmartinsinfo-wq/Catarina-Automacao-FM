package main

import (
	"os"
	"path/filepath"
	"testing"
	"time"
)

func TestR4GroupCommercialValidityAndCodeMigration(t *testing.T) {
	dir := t.TempDir()
	first := filepath.Join(dir, "C043 spot 1.mp3")
	second := filepath.Join(dir, "C043 spot 2.mp3")
	for _, path := range []string{first, second} {
		if err := os.WriteFile(path, []byte("MP3"), 0600); err != nil {
			t.Fatal(err)
		}
	}
	st := defaults()
	st.Tracks = []Track{{ID: "spot1", Path: first, Code: "C043", Kind: "commercial"}, {ID: "spot2", Path: second, Kind: "commercial"}}
	st.CommercialGroups = []CommercialGroup{{ID: "g43", Code: "C043", Name: "Anunciante 43", Enabled: true, From: "2026-11-01", Until: "2026-11-30", Items: []CommercialGroupItem{
		{ID: "um", TrackID: "spot1", Enabled: true},
		{ID: "dois", TrackID: "spot2", Enabled: true, From: "2026-11-02", Until: "2026-11-02"},
	}}}
	if _, err := ensureTrackCodes(&st); err != nil {
		t.Fatal(err)
	}
	if st.Tracks[0].Code == "C043" || st.Tracks[1].Code == "C043" || referenceForTXTCode(&st, "C043") != commercialGroupPrefix+"g43" {
		t.Fatal("C043 não reservou o grupo; código individual confundido")
	}
	if err := validCommercialGroups(&st); err != nil {
		t.Fatal(err)
	}
	if count := len(commercialGroupChoices(&st, commercialGroupPrefix+"g43", "2026-11-01")); count != 1 {
		t.Fatalf("início do segundo item ignorado: %d", count)
	}
	if count := len(commercialGroupChoices(&st, commercialGroupPrefix+"g43", "2026-11-02")); count != 2 {
		t.Fatalf("rodízio do dia não inclui os dois comerciais: %d", count)
	}
	if count := len(commercialGroupChoices(&st, commercialGroupPrefix+"g43", "2026-12-01")); count != 0 {
		t.Fatalf("grupo vencido ainda disponível: %d", count)
	}
	st.Queue = []Entry{{ID: "fila1", TrackID: commercialGroupPrefix + "g43"}, {ID: "fila2", TrackID: commercialGroupPrefix + "g43"}, {ID: "fila3", TrackID: commercialGroupPrefix + "g43"}}
	if !preselectQueuedAudio(&st, time.Date(2026, 11, 2, 13, 0, 0, 0, time.Local)) {
		t.Fatal("não antecipou o sorteio")
	}
	for i, e := range st.Queue {
		if e.SelectedTrackID == "" || (i > 0 && e.SelectedTrackID == st.Queue[i-1].SelectedTrackID) {
			t.Fatalf("rodízio com repetição consecutiva na posição %d: %+v", i, st.Queue)
		}
	}
}

func TestR4GroupCommercialRejectsDuplicateCodesAndInvalidDates(t *testing.T) {
	st := defaults()
	st.CommercialGroups = []CommercialGroup{{ID: "um", Code: "C999", Name: "Um", Enabled: true}, {ID: "dois", Code: "C999", Name: "Dois", Enabled: true}}
	if err := validCommercialGroups(&st); err == nil {
		t.Fatal("código de grupo repetido aceito")
	}
	st.CommercialGroups = st.CommercialGroups[:1]
	st.CommercialGroups[0].From, st.CommercialGroups[0].Until = "2026-12-01", "2026-11-01"
	if err := validCommercialGroups(&st); err == nil {
		t.Fatal("validade invertida aceita")
	}
}
