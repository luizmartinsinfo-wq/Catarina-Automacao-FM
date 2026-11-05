package main

import "testing"

func TestOfficialAutoQueueMayBeCancelledBeforeItStarts(t *testing.T) {
	current := &mediaTrack{token: "song", sampleRate: 44100, pcm16: []int16{1, 1, 2, 2}}
	vinheta := &mediaTrack{token: "vinheta", sampleRate: 44100, pcm16: []int16{3, 3, 4, 4}}
	m := newMediaMixer(current, 0, 1)
	if err := m.enqueueAuto(vinheta, 1); err != nil {
		t.Fatal(err)
	}
	if err := m.cancelAuto("vinheta"); err != nil {
		t.Fatalf("a vinheta ainda nao comecou: %v", err)
	}
	if len(m.autoQueue) != 0 || m.main.track.token != "song" {
		t.Fatal("a musica atual foi alterada ou a reserva nao foi removida")
	}
	if err := m.cancelAuto("vinheta"); err == nil {
		t.Fatal("a reserva removida nao pode ser removida novamente")
	}
}

func TestOfficialAutoQueueCannotBeCancelledAfterTransitionBegins(t *testing.T) {
	current := &mediaTrack{token: "song", sampleRate: 44100, pcm16: []int16{1, 1, 2, 2}}
	vinheta := &mediaTrack{token: "vinheta", sampleRate: 44100, pcm16: []int16{3, 3, 4, 4}}
	m := newMediaMixer(current, 0, 1)
	m.next = &mediaVoice{track: vinheta}
	if err := m.cancelAuto("vinheta"); err == nil {
		t.Fatal("o motor deve proteger a transicao ja iniciada")
	}
	if m.next.track != vinheta {
		t.Fatal("o proximo audio foi interrompido")
	}
}
