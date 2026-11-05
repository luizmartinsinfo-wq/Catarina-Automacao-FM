package main

import "testing"

func TestV50OnlyTransitionSecondsAreNotDiscarded(t *testing.T) {
	for _, kind := range []string{"music", "jingle", "commercial"} {
		t.Run(kind, func(t *testing.T) {
			a, tracks := testApp(t)
			original := tracks[0]
			original.Kind = kind
			five := 5.0
			body := editBodyForTest(original, &AudioEdit{Gain: 1, TransitionSeconds: &five})
			if r := request(t, a, "POST", "/api/track", body, "", "", true); r.Code != 200 {
				t.Fatal(r.Body.String())
			}
			edited := a.store.state.Tracks[0].Edit
			if edited == nil || edited.TransitionSeconds == nil || *edited.TransitionSeconds != five {
				t.Fatalf("tempo de transição foi descartado para %s: %+v", kind, edited)
			}
		})
	}
}

func TestV50SegueAndMixAreIndependent(t *testing.T) {
	a, tracks := testApp(t)
	original := tracks[0]
	original.Kind = "commercial"
	original.Duration = 20
	cut := 0.0
	body := editBodyForTest(original, &AudioEdit{Gain: 1, In: 2, Out: 18, Segue: 13, TransitionSeconds: &cut})
	if r := request(t, a, "POST", "/api/track", body, "", "", true); r.Code != 200 {
		t.Fatal(r.Body.String())
	}
	edited := a.store.state.Tracks[0].Edit
	if edited == nil || edited.Segue != 13 || edited.Out != 18 || edited.TransitionSeconds == nil || *edited.TransitionSeconds != 0 {
		t.Fatalf("SEGUE, fim e duração de mistura se confundiram: %+v", edited)
	}
}
