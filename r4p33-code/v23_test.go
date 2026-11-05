package main

import (
	"encoding/json"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

func TestV23EditorChangesOneGradeLineAndKeepsCommentsAndBackup(t *testing.T) {
	a, _ := testApp(t)
	original := "\ufeff# Grade musical de sábado\r\n22:00 HC, VHT, M87 # primeiro bloco\r\n22:30 HC, MUSICA # segundo bloco\r\n"
	grade := makeTXTFolder(t, a.store.dir, "GRADE", "SABADO", original)
	a.store.update(func(st *State) error { st.Settings.TextPlanEnabled, st.Settings.TextPlanPath = true, grade; return nil })
	file := filepath.Join(grade, "SABADO.txt")
	before, _ := os.ReadFile(file)
	date := time.Date(2026, 10, 24, 21, 45, 0, 0, time.FixedZone("BRT", -3*3600))
	view := a.store.planWindow(date, 1)
	if len(view.Blocks) != 2 || len(view.Blocks[0].Codes) != 3 || view.Blocks[0].Codes[2] != "M87" || view.Blocks[0].Revision != txtRevision(before) {
		t.Fatal("the editor did not receive original code order and hash", view)
	}
	newCodes := []string{"VHT", "FARMACIA", "MUSICA", "HC"}
	r := request(t, a, "POST", "/api/plan-block/edit", map[string]any{"source": "GRADE", "at": view.Blocks[0].At, "revision": view.Blocks[0].Revision, "codes": newCodes}, "", "", true)
	if r.Code != 200 {
		t.Fatal("saving TXT sequence failed", r.Code, r.Body.String())
	}
	after, err := os.ReadFile(file)
	if err != nil || !strings.Contains(string(after), "22:00 VHT, FARMACIA, MUSICA, HC # primeiro bloco\r\n") || !strings.Contains(string(after), "22:30 HC, MUSICA # segundo bloco\r\n") || !strings.HasPrefix(string(after), "\ufeff# Grade musical de sábado\r\n") {
		t.Fatal("TXT content or line endings damaged", err, string(after))
	}
	backupFiles, err := filepath.Glob(file + ".backup-*")
	if err != nil || len(backupFiles) != 1 {
		t.Fatal("no TXT backup created", err, backupFiles)
	}
	backup, _ := os.ReadFile(backupFiles[0])
	if string(backup) != original {
		t.Fatal("backup differs from original")
	}
	// A stale editor must not overwrite a later Notepad save.
	r = request(t, a, "POST", "/api/plan-block/edit", map[string]any{"source": "GRADE", "at": view.Blocks[0].At, "revision": view.Blocks[0].Revision, "codes": []string{"HC"}}, "", "", true)
	if r.Code != 409 || !strings.Contains(r.Body.String(), "mudou") {
		t.Fatal("stale revision overwrote edited TXT", r.Code, r.Body.String())
	}
	unchanged, _ := os.ReadFile(file)
	if string(unchanged) != string(after) {
		t.Fatal("stale editor altered the file")
	}
}

func TestV23MapEditorRespectsDaySectionsAndEmptySlot(t *testing.T) {
	a, _ := testApp(t)
	mapDir := makeTXTFolder(t, a.store.dir, "MAPA", "MAPA", "[SABADO]\n22:15 VHT, FARMACIA\n[DOMINGO]\n22:15\n")
	a.store.update(func(st *State) error { st.Settings.MapPlanEnabled, st.Settings.MapPlanPath = true, mapDir; return nil })
	file := filepath.Join(mapDir, "MAPA.txt")
	content, _ := os.ReadFile(file)
	sunday := time.Date(2026, 10, 25, 22, 15, 0, 0, time.FixedZone("BRT", -3*3600)).Format(time.RFC3339)
	r := request(t, a, "POST", "/api/plan-block/edit", map[string]any{"source": "MAPA", "at": sunday, "revision": txtRevision(content), "codes": []string{"MERCADO", "HC", "PADARIA"}}, "", "", true)
	if r.Code != 200 {
		t.Fatal("editing shared MAPA failed", r.Code, r.Body.String())
	}
	changed, _ := os.ReadFile(file)
	if !strings.Contains(string(changed), "[SABADO]\n22:15 VHT, FARMACIA") || !strings.Contains(string(changed), "[DOMINGO]\n22:15 MERCADO, HC, PADARIA") {
		t.Fatal("editing Sunday changed Saturday or failed to fill blank Sunday", string(changed))
	}
	blocks, err := parseTextPlan(string(changed), file, nil, nil)
	if err != nil || len(blocks) != 2 || len(blocks[1].TrackIDs) != 3 {
		t.Fatal("edited MAPA no longer parses correctly", err, blocks)
	}
	var response map[string]any
	if json.Unmarshal(r.Body.Bytes(), &response) != nil || response["backup"] == nil {
		t.Fatal("response does not include backup", r.Body.String())
	}
}

func TestV23RejectInvalidCodesWithoutChangingTXT(t *testing.T) {
	a, _ := testApp(t)
	mapDir := makeTXTFolder(t, a.store.dir, "MAPA", "MAPA", "22:15 HC, VHT\n")
	a.store.update(func(st *State) error { st.Settings.MapPlanEnabled, st.Settings.MapPlanPath = true, mapDir; return nil })
	file := filepath.Join(mapDir, "MAPA.txt")
	contents, _ := os.ReadFile(file)
	r := request(t, a, "POST", "/api/plan-block/edit", map[string]any{"source": "MAPA", "at": "2026-10-25T22:15:00-03:00", "revision": txtRevision(contents), "codes": []string{"HC", "INVALID CODE"}}, "", "", true)
	if r.Code != 400 {
		t.Fatal("invalid code was accepted", r.Body.String())
	}
	after, _ := os.ReadFile(file)
	if string(after) != string(contents) {
		t.Fatal("TXT changed despite invalid code")
	}
	// Inserting no codes is allowed and represents a visible empty hour.
	r = request(t, a, "POST", "/api/plan-block/edit", map[string]any{"source": "MAPA", "at": "2026-10-25T22:15:00-03:00", "revision": txtRevision(contents), "codes": []string{}}, "", "", true)
	if r.Code != 200 {
		t.Fatal("empty slot not supported", r.Code, r.Body.String())
	}
	after, _ = os.ReadFile(file)
	if string(after) != "22:15\n" {
		t.Fatal("empty slot was not saved", string(after))
	}
}
