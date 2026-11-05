package main

import (
	"bytes"
	"math"
	"os"
	"testing"
)

func editBodyForTest(t Track, edit *AudioEdit) map[string]any {
	return map[string]any{"id": t.ID, "title": t.Title, "artist": t.Artist, "kind": t.Kind, "duration": t.Duration, "code": t.Code, "edit": edit}
}
func TestAudioEditsPersistWithoutChangingFileOrIdentity(t *testing.T) {
	a, tr := testApp(t)
	original, _ := os.ReadFile(tr[0].Path)
	tr[0].Duration = .1
	body := editBodyForTest(tr[0], &AudioEdit{Gain: .65, In: .01, Out: .08})
	r := request(t, a, "POST", "/api/track", body, "", "", true)
	if r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	again, e := openStore(a.store.dir)
	if e != nil {
		t.Fatal(e)
	}
	got := again.state.Tracks[0]
	now, _ := os.ReadFile(got.Path)
	if !bytes.Equal(original, now) || got.ID != tr[0].ID || got.Code != tr[0].Code || got.Edit == nil || got.Edit.Gain != .65 || math.Abs(effectiveDuration(got)-.07) > .0001 || got.Duration != .1 {
		t.Fatal("source or identity changed", got)
	}
}
func TestAudioEditValidationRejectsInvalidMarksAndPreservesLastGoodEdit(t *testing.T) {
	a, tr := testApp(t)
	tr[0].Duration = 10
	good := &AudioEdit{Gain: .5, In: 1, Out: 4}
	r := request(t, a, "POST", "/api/track", editBodyForTest(tr[0], good), "", "", true)
	if r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	for _, bad := range []*AudioEdit{{Gain: -1}, {Gain: 2.01}, {Gain: 1, In: -.1}, {Gain: 1, In: 5, Out: 4}, {Gain: 1, In: 3, Out: 3.01}, {Gain: 1, In: 10}, {Gain: 1, Out: 11}} {
		r = request(t, a, "POST", "/api/track", editBodyForTest(tr[0], bad), "", "", true)
		if r.Code != 400 || a.store.state.Tracks[0].Edit.Out != 4 {
			t.Fatal("invalid edit replaced good markers", r.Body.String())
		}
	}
	for _, bad := range []*AudioEdit{{Gain: math.NaN()}, {Gain: 1, In: math.Inf(1)}} {
		if validateAudioEdit(bad, 10) == nil {
			t.Fatal("non-finite mark accepted")
		}
	}
}
func TestMetadataUpdatesAndDurationProbePreserveEditsAndRestoreWorks(t *testing.T) {
	a, tr := testApp(t)
	tr[0].Duration = 10
	request(t, a, "POST", "/api/track", editBodyForTest(tr[0], &AudioEdit{Gain: 0, In: 1, Out: 4}), "", "", true)
	body := editBodyForTest(tr[0], nil)
	delete(body, "edit")
	body["title"] = "Título novo"
	request(t, a, "POST", "/api/track", body, "", "", true)
	request(t, a, "POST", "/api/durations", map[string]any{"items": []map[string]any{{"id": tr[0].ID, "duration": 12}}}, "", "", true)
	got := a.store.state.Tracks[0]
	if got.Edit == nil || got.Edit.Gain != 0 || got.Edit.In != 1 || got.Title != "Título novo" || effectiveDuration(got) != 3 {
		t.Fatal("metadata update lost edit", got)
	}
	body = editBodyForTest(got, nil)
	body["clearEdit"] = true
	request(t, a, "POST", "/api/track", body, "", "", true)
	if a.store.state.Tracks[0].Edit != nil || a.store.state.Tracks[0].Duration != 12 {
		t.Fatal("restore did not keep source duration")
	}
}
func TestEditedDurationUsesSourceEndWhenOutIsZero(t *testing.T) {
	for _, q := range []struct {
		t    Track
		want float64
	}{{Track{Duration: 12}, 12}, {Track{Duration: 12, Edit: &AudioEdit{Gain: 1, In: 2}}, 10}, {Track{Duration: 12, Edit: &AudioEdit{Gain: 1, In: 2, Out: 5}}, 3}, {Track{Duration: 8, Edit: &AudioEdit{Gain: 1, In: 2, Out: 12}}, 6}} {
		if effectiveDuration(q.t) != q.want {
			t.Fatal("wrong edited duration", q)
		}
	}
	if validateAudioEdit(&AudioEdit{Gain: 1.2, In: 1.1, Out: 1.15}, 2) != nil {
		t.Fatal("rounding rejected a 50 ms region")
	}
}
