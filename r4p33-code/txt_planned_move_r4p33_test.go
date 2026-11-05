package main

import (
 "slices"
 "testing"
 "time"
)

func TestR4P33CommercialMovePreservesExactSelection(t *testing.T) {
 when := time.Date(2026, 11, 9, 10, 0, 0, 0, time.Local)
 id := "txt-mapa-test"
 before := []Schedule{{ID:id, At:"10:00", Days:[]int{int(when.Weekday())}, TrackIDs:[]string{"commercial-A","commercial-B"}}}
 after := []Schedule{{ID:id, At:"10:00", Days:[]int{int(when.Weekday())}, TrackIDs:[]string{"commercial-B","commercial-A"}}}
 key := id + "/" + when.Format("2006-01-02")
 state := &State{PlanChoicePins:map[string]PlanChoicePin{key:{References:[]string{"commercial-A","commercial-B"},Selected:[]string{"audio-A","audio-B"}}}}
 found, pin, err := validatePlannedMove(before, after, when, []string{"audio-B","audio-A"}, state)
 if err != nil { t.Fatal(err) }
 if found != key || !slices.Equal(pin.References, []string{"commercial-B","commercial-A"}) || !slices.Equal(pin.Selected, []string{"audio-B","audio-A"}) {
  t.Fatalf("commercial selections changed: key=%s pin=%+v",found,pin)
 }
}

func TestR4P33CommercialDeleteKeepsRemainingAudio(t *testing.T) {
 when := time.Date(2026, 11, 9, 10, 0, 0, 0, time.Local)
 id := "txt-mapa-delete"
 before := []Schedule{{ID:id, At:"10:00", Days:[]int{int(when.Weekday())}, TrackIDs:[]string{"commercial-A","commercial-B"}}}
 after := []Schedule{{ID:id, At:"10:00", Days:[]int{int(when.Weekday())}, TrackIDs:[]string{"commercial-B"}}}
 key := id + "/" + when.Format("2006-01-02")
 state := &State{PlanChoicePins:map[string]PlanChoicePin{key:{References:[]string{"commercial-A","commercial-B"},Selected:[]string{"audio-A","audio-B"}}}}
 _, pin, err := validatePlannedMove(before, after, when, []string{"audio-B"}, state)
 if err != nil { t.Fatal(err) }
 if !slices.Equal(pin.Selected, []string{"audio-B"}) { t.Fatalf("remaining audio replaced: %+v",pin) }
}
