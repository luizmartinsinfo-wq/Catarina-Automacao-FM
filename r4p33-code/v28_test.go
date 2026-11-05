package main

import (
	"encoding/json"
	"path/filepath"
	"testing"
	"time"
)

func TestV28ReadingBedPersistsAndIsReturnedToPlayback(t *testing.T) {
	a, tracks := testApp(t)
	owner := "reading-bed-operator"
	if err := a.store.update(func(st *State) error {
		for i := range st.Tracks {
			if st.Tracks[i].ID == tracks[0].ID {
				st.Tracks[i].Kind = "bed"
			}
		}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	if r := request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	payload := map[string]string{"code": "ABERTURA_87", "title": "Abertura", "text": "Bom dia!", "bedId": tracks[0].ID}
	if r := request(t, a, "POST", "/api/reading", payload, "", owner, true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	if changed, err := a.store.syncReadings(time.Now(), true); err != nil || changed {
		t.Fatal("trilha perdida na sincronização", changed, err)
	}
	response := request(t, a, "GET", "/api/reading/ABERTURA_87", nil, "", owner, true)
	var data struct {
		BedID string `json:"bedId"`
	}
	if response.Code != 200 || json.Unmarshal(response.Body.Bytes(), &data) != nil || data.BedID != tracks[0].ID {
		t.Fatal(response.Body.String())
	}
	reloaded, err := openStore(filepath.Clean(a.store.dir))
	if err != nil {
		t.Fatal(err)
	}
	got, err := reloaded.loadReading(&reloaded.state, "ABERTURA_87")
	if err != nil || got.BedID != tracks[0].ID {
		t.Fatal("trilha não persistiu", got.BedID, err)
	}
	payload["bedId"] = "trilha-inexistente"
	if r := request(t, a, "POST", "/api/reading", payload, "", owner, true); r.Code != 400 {
		t.Fatal("trilha inválida aceita", r.Code)
	}
}
