package main

import (
	"math"
	"strings"
	"testing"
)

func TestNativeProgramTakesRequireExactSelectedEntryAndTrack(t *testing.T) {
	entry := Entry{ID: uid(), TrackID: "musica-cadastrada", Source: "Bloco musical"}
	track := Track{ID: "musica-cadastrada", Path: "C:/musicas/teste.mp3", Title: "Música aprovada", Kind: "music"}
	rememberNativeTake(entry, track)
	defer consumeNativeTake(entry.ID)
	if _, err := getNativeTake(entry.ID, "outra-musica"); err == nil {
		t.Fatal("um item arbitrario substituiu a selecao atomica da grade")
	}
	selected, err := getNativeTake(entry.ID, track.ID)
	if err != nil || selected.track.Path != track.Path || selected.entry.ID != entry.ID {
		t.Fatalf("referencia original nao preservada: %+v %v", selected, err)
	}
	consumeNativeTake(entry.ID)
	if _, err := getNativeTake(entry.ID, track.ID); err == nil {
		t.Fatal("uma autorizacao consumida permitiu repetir a faixa")
	}
	rememberNativeTake(Entry{ID: uid()}, Track{ID: "sem-arquivo"})
}

func TestNativeProgramClippingAndGain(t *testing.T) {
	pcm := make([]int16, 100*2)
	for i := range pcm {
		pcm[i] = 16384
	}
	decoded := &mediaTrack{sampleRate: 10, pcm16: pcm, name: "original.wav"}
	start, end := 2.0, 7.0
	fadeIn, fadeOut := .2, .3
	tk := Track{Title: "Vinheta curta", Kind: "jingle", Edit: &AudioEdit{In: start, Out: end, Gain: 0.75, FadeIn: &fadeIn, FadeOut: &fadeOut}}
	clipped, err := nativeProgramClip(tk, decoded)
	if err != nil {
		t.Fatal(err)
	}
	if clipped.frames() != 50 || math.Abs(clipped.duration()-5) > .00001 || clipped.name != tk.Title || clipped.fadeInSec != fadeIn || clipped.fadeOutSec != fadeOut {
		t.Fatalf("metadados do trecho incorretos: %+v", clipped)
	}
	if clipped.gain != .75 || !clipped.hasGain || len(decoded.pcm16) != 200 {
		t.Fatal("gain incorreto ou fonte original modificada")
	}
	if _, err := nativeProgramClip(Track{Edit: &AudioEdit{In: 20, Gain: 1}}, decoded); err == nil {
		t.Fatal("IN fora do arquivo foi aceito")
	}
	if _, err := nativeProgramClip(Track{Edit: &AudioEdit{In: 7, Out: 1, Gain: 1}}, decoded); err == nil || !strings.Contains(err.Error(), "IN/OUT") {
		t.Fatalf("OUT antes de IN foi aceito: %v", err)
	}
}

func TestNativeProgramAutoQueueSwitchesTrackTokenWithoutGap(t *testing.T) {
	makeTrack := func(token string) *mediaTrack {
		pcm := make([]int16, 100*2)
		for i := range pcm {
			pcm[i] = 10000
		}
		return &mediaTrack{name: token, token: token, sampleRate: 100, pcm16: pcm}
	}
	first, second := makeTrack("primeira"), makeTrack("segunda")
	mixer := newMediaMixer(first, 0, 1)
	if err := mixer.enqueueAuto(second, .1); err != nil {
		t.Fatal(err)
	}
	format := pcmFormat{sampleRate: 100, channels: 2, bits: 16, validBits: 16, blockAlign: 4}
	buffer := make([]byte, 4*20)
	changed := false
	for i := 0; i < 20; i++ {
		if _, err := mixer.renderAudio(buffer, format); err != nil {
			t.Fatal(err)
		}
		p := mixer.programProgress()
		if p.CurrentEntry == "segunda" {
			changed = true
			if p.Transitions == 0 {
				t.Fatal("a transicao nativa nao foi registrada")
			}
			if p.RMSLeft <= 0 || p.RMSRight <= 0 {
				t.Fatal("VU nativo nao acompanhou o audio de saida")
			}
			break
		}
	}
	if !changed {
		t.Fatal("fila nativa nao iniciou a proxima musica")
	}
}

func TestNativeProgramSeekKeepsExactEntryPauseAndNextQueue(t *testing.T) {
	first := &mediaTrack{name: "música atual", token: "item-atual", sampleRate: 100, pcm16: make([]int16, 1000*2)}
	next := &mediaTrack{name: "próxima", token: "item-seguinte", sampleRate: 100, pcm16: make([]int16, 100*2)}
	mixer := newMediaMixer(first, 0, 1)
	if err := mixer.enqueueAuto(next, 0); err != nil {
		t.Fatal(err)
	}
	mixer.setPaused(true)
	position, err := mixer.seekProgram("item-atual", 4.25)
	if err != nil || math.Abs(position-4.25) > .000001 {
		t.Fatalf("seek válido falhou: %.3f %v", position, err)
	}
	progress := mixer.programProgress()
	if !progress.Paused || progress.CurrentEntry != "item-atual" || progress.NextEntry != "item-seguinte" || math.Abs(progress.ElapsedSec-4.25) > .000001 {
		t.Fatalf("seek modificou pausa, fila ou posição: %+v", progress)
	}
	if _, err := mixer.seekProgram("item-seguinte", 2); err == nil {
		t.Fatal("seek aceitou outro item da programação")
	}
	if _, err := mixer.seekProgram("item-atual", math.NaN()); err == nil {
		t.Fatal("seek aceitou NaN")
	}
	position, err = mixer.seekProgram("item-atual", 10)
	if err != nil || position > 9.76 || position < 9.74 {
		t.Fatalf("seek no fim não preservou margem de segurança: %.3f %v", position, err)
	}
	if err := mixer.queue(next, .2); err != nil {
		t.Fatal(err)
	}
	if _, err := mixer.seekProgram("item-atual", 1); err == nil {
		t.Fatal("seek interrompeu crossfade ativo")
	}
}
