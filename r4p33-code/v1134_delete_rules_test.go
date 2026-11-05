package main

import "testing"

func TestV1134IndependentDeletionSettings(t *testing.T) {
	st := defaults()
	st.Tracks = []Track{{ID: "vinheta", Kind: "jingle"}, {ID: "musica", Kind: "music"}, {ID: "anuncio", Kind: "commercial"}}
	v := Entry{TrackID: "vinheta", BlockKind: "musical"}
	if canRemoveEntry(&st, v) != nil || canRemoveBlock(&st, "musical") != nil || canRemoveBlock(&st, "commercial") != nil {
		t.Fatal("configurações antigas devem permitir exclusão")
	}
	st.Settings.AllowRemoveJingles = false
	if canRemoveEntry(&st, v) == nil || canRemoveEntry(&st, Entry{TrackID: "musica"}) != nil {
		t.Fatal("regra de vinheta interferiu em música")
	}
	st.Settings.AllowRemoveMusicBlocks = false
	if canRemoveBlock(&st, "musical") == nil || canRemoveBlock(&st, "commercial") != nil {
		t.Fatal("regras de bloco musical não são independentes")
	}
	st.Settings.AllowRemoveAdBlocks = false
	if canRemoveBlock(&st, "commercial") == nil {
		t.Fatal("regra de bloco comercial não foi aplicada")
	}
}

func TestV1134DeleteRulesEnforcedByAPI(t *testing.T) {
	a, tracks := testApp(t)
	owner := "delete-rules-owner-123456789"
	request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true)
	if err := a.store.update(func(st *State) error {
		st.Tracks[0].Kind = "jingle"
		st.Tracks[1].Kind = "commercial"
		st.Settings.AllowRemoveJingles = false
		st.Settings.AllowRemoveMusicBlocks = false
		st.Settings.AllowRemoveAdBlocks = false
		st.Queue = []Entry{
			{ID: "vinheta", TrackID: tracks[0].ID, BlockID: "musical-test", BlockKind: "musical"},
			{ID: "comercial", TrackID: tracks[1].ID, BlockID: "comercial-test", BlockKind: "commercial"},
		}
		return nil
	}); err != nil {
		t.Fatal(err)
	}
	for _, payload := range []map[string]any{
		{"action": "remove", "entryId": "vinheta"},
		{"action": "remove-block", "blockId": "musical-test"},
		{"action": "remove-block", "blockId": "comercial-test"},
		{"action": "clear"},
		{"action": "start-from", "entryId": "comercial"},
	} {
		resp := request(t, a, "POST", "/api/queue", payload, "", owner, true)
		if resp.Code == 200 || len(a.store.state.Queue) != 2 {
			t.Fatalf("remoção indevida: %+v: %s", payload, resp.Body.String())
		}
	}
}
