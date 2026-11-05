package main

import (
	"context"
	"encoding/json"
	"fmt"
	"net/http"
	"net/http/httptest"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

func TestV36GoogleTextCanBeSelectedWithoutChangingVoiceService(t *testing.T) {
	a, _ := testApp(t)
	if err := a.store.saveCredential("google", "AIza-test-google-text-and-tts", false); err != nil {
		t.Fatal(err)
	}
	if err := a.store.saveCredential("openai", "sk-test-openai-independent-text", false); err != nil {
		t.Fatal(err)
	}
	server := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		if r.Header.Get("x-goog-api-key") != "AIza-test-google-text-and-tts" || r.Header.Get("Authorization") != "" {
			t.Error("wrong credential for Google text")
		}
		var data struct {
			Tools []map[string]json.RawMessage `json:"tools"`
		}
		_ = json.NewDecoder(r.Body).Decode(&data)
		if len(data.Tools) != 1 {
			t.Error("Google search was not requested")
		}
		_, _ = w.Write([]byte(`{"candidates":[{"content":{"parts":[{"text":"Na Catarina FM, notícia confirmada."}]},"groundingMetadata":{"groundingChunks":[{"web":{"uri":"https://example.org/noticia"}}]}}]}`))
	}))
	defer server.Close()
	old := smartGoogleTextEndpoint
	smartGoogleTextEndpoint = server.URL
	defer func() { smartGoogleTextEndpoint = old }()
	spoken, source, err := a.smartGooglePrompt(context.Background(), "Pesquise notícias atuais", true)
	if err != nil || !strings.Contains(spoken, "Catarina FM") || source != "https://example.org/noticia" {
		t.Fatalf("Google text failed: %q %q %v", spoken, source, err)
	}
	if key, err := a.store.loadCredential("openai"); err != nil || key != "sk-test-openai-independent-text" {
		t.Fatal("OpenAI key changed while generating with Google")
	}
}

func TestV36QueueDeleteWholeBlockDoesNotChangeMediaOrOtherBlocks(t *testing.T) {
	a, tr := testApp(t)
	block := "txt-map/2026-10-26"
	_ = a.store.update(func(st *State) error {
		st.Queue = []Entry{{ID: "ad1", TrackID: tr[0].ID, BlockID: block}, {ID: "ad2", TrackID: tr[1].ID, BlockID: block}, {ID: "music", TrackID: tr[0].ID, BlockID: "txt-grade/2026-10-26"}}
		return nil
	})
	r := request(t, a, "POST", "/api/queue", map[string]string{"action": "remove-block", "blockId": block}, "", "", true)
	if r.Code != 200 || len(a.store.state.Queue) != 1 || a.store.state.Queue[0].ID != "music" || a.store.state.PlanOverrides[block] != "removed" || len(a.store.state.Tracks) != len(tr) {
		t.Fatalf("block removal damaged the queue/acervo: %v, %s", a.store.state.Queue, r.Body.String())
	}
}

func TestV36StartFromSelectedQueueEntryIsSafeAndPreservesOrder(t *testing.T) {
	a, tr := testApp(t)
	_ = a.store.update(func(st *State) error {
		st.Queue = []Entry{{ID: "first", TrackID: tr[0].ID, BlockID: "txt-map/2026-10-26"}, {ID: "middle", TrackID: tr[0].ID, BlockID: "txt-grade/2026-10-26"}, {ID: "last", TrackID: tr[1].ID, BlockID: "txt-grade/2026-10-26"}}
		return nil
	})
	r := request(t, a, "POST", "/api/queue", map[string]string{"action": "start-from", "entryId": "middle"}, "", "", true)
	if r.Code != 200 || len(a.store.state.Queue) != 2 || a.store.state.Queue[0].ID != "middle" || a.store.state.PlanOverrides["txt-map/2026-10-26"] != "removed" {
		t.Fatalf("start-from broke the order: %s", r.Body.String())
	}
	_ = a.store.update(func(st *State) error {
		st.ActivePlaybacks["onair"] = PlaybackRecord{EntryID: "onair", Status: "tocando"}
		return nil
	})
	r = request(t, a, "POST", "/api/queue", map[string]string{"action": "start-from", "entryId": "last"}, "", "", true)
	if r.Code != 400 || len(a.store.state.Queue) != 2 {
		t.Fatal("start-from altered the queue while on air")
	}
}

func TestV36FutureTXTBlockCanBeDisabledAndStartedWithoutEditingTXT(t *testing.T) {
	a, tr := testApp(t)
	owner := "operator-v36-test-123"
	if r := request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	day := time.Now().Add(3 * time.Minute)
	t1 := day.Format("15:04")
	t2 := day.Add(time.Minute).Format("15:04")
	dir := t.TempDir()
	path := filepath.Join(dir, weekdayNames[day.Weekday()]+".txt")
	original := fmt.Sprintf("%s %s\n%s %s\n", t1, tr[0].Code, t2, tr[1].Code)
	if err := os.WriteFile(path, []byte(original), 0600); err != nil {
		t.Fatal(err)
	}
	_ = a.store.update(func(st *State) error { st.Settings.TextPlanEnabled = true; st.Settings.TextPlanPath = dir; return nil })
	view := a.store.planWindow(time.Now(), 24)
	if len(view.Blocks) < 2 {
		t.Fatalf("future slots unavailable: %+v", view)
	}
	first, second := view.Blocks[0], view.Blocks[1]
	requestBody := func(block PlanWindowBlock, action string) map[string]string {
		return map[string]string{"action": action, "scheduleId": block.ScheduleID, "at": block.At, "source": block.Source}
	}
	r := request(t, a, "POST", "/api/plan-block/operate", requestBody(first, "disable"), "", owner, true)
	if r.Code != 200 {
		t.Fatalf("disable failed: %s", r.Body.String())
	}
	view = a.store.planWindow(time.Now(), 24)
	if !view.Blocks[0].Disabled {
		t.Fatal("disabled block was not highlighted")
	}
	r = request(t, a, "POST", "/api/plan-block/operate", requestBody(second, "start"), "", owner, true)
	if r.Code != 200 || len(a.store.state.Queue) == 0 || a.store.state.Queue[0].BlockID != second.ScheduleID+"/"+day.Format("2006-01-02") {
		t.Fatalf("future start failed: %s", r.Body.String())
	}
	readback, err := os.ReadFile(path)
	if err != nil || string(readback) != original {
		t.Fatal("original TXT was unexpectedly changed")
	}
}
