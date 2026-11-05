package main

import (
	"errors"
	"math"
)

// Apply the same IN/OUT markers selected by the automation before the song
// enters the real-time thread. Slicing is zero-copy and never alters the
// underlying decoded samples.
func nativeProgramClip(t Track, decoded *mediaTrack) (*mediaTrack, error) {
	if decoded == nil || decoded.sampleRate <= 0 || decoded.frames() == 0 {
		return nil, errors.New("áudio indisponível para o motor WASAPI")
	}
	copyTrack := *decoded
	copyTrack.token = ""
	copyTrack.kind = t.Kind
	copyTrack.segueLead = 0
	copyTrack.quietLead = 0
	copyTrack.cutAtEnd = false
	copyTrack.name = t.Title
	if copyTrack.name == "" {
		copyTrack.name = decoded.name
	}
	copyTrack.gain = 1
	copyTrack.hasGain = true
	if t.Edit == nil {
		copyTrack.quietLead = detectQuietTail(&copyTrack)
		return &copyTrack, nil
	}
	edit := t.Edit
	copyTrack.cutAtEnd = edit.TransitionSeconds != nil && *edit.TransitionSeconds == 0
	if !finite(edit.In) || !finite(edit.Out) || !finite(edit.Gain) || edit.In < 0 || edit.Out < 0 || edit.Gain < 0 || edit.Gain > 2 {
		return nil, errors.New("marcadores IN/OUT ou ganho inválidos no áudio")
	}
	start := int(math.Round(edit.In * float64(decoded.sampleRate)))
	end := decoded.frames()
	if edit.Out > 0 {
		end = int(math.Round(edit.Out * float64(decoded.sampleRate)))
	}
	if start < 0 || start >= decoded.frames() || end <= start || end > decoded.frames() {
		return nil, errors.New("trecho IN/OUT fora da duração do arquivo")
	}
	if len(copyTrack.pcm16) != 0 {
		copyTrack.pcm16 = copyTrack.pcm16[2*start : 2*end]
	} else {
		copyTrack.samples = copyTrack.samples[2*start : 2*end]
	}
	copyTrack.gain = edit.Gain
	if edit.FadeIn != nil && finite(*edit.FadeIn) && *edit.FadeIn >= 0 {
		copyTrack.fadeInSec = *edit.FadeIn
	}
	if edit.FadeOut != nil && finite(*edit.FadeOut) && *edit.FadeOut >= 0 {
		copyTrack.fadeOutSec = *edit.FadeOut
	}
	if edit.Segue > edit.In && edit.Segue < float64(end)/float64(decoded.sampleRate) {
		copyTrack.segueLead = float64(end)/float64(decoded.sampleRate) - edit.Segue
	}
	copyTrack.quietLead = detectQuietTail(&copyTrack)
	return &copyTrack, nil
}

// Native progress is derived from actual samples consumed in the WASAPI
// callback, rather than a JavaScript timer that might pause in the browser.
type nativeProgramProgress struct {
	CurrentEntry string  `json:"currentEntry"`
	NextEntry    string  `json:"nextEntry"`
	Looping      bool    `json:"looping"`
	TrackName    string  `json:"trackName"`
	ElapsedSec   float64 `json:"elapsedSec"`
	DurationSec  float64 `json:"durationSec"`
	RemainingSec float64 `json:"remainingSec"`
	Paused       bool    `json:"paused"`
	Queued       int     `json:"queuedCount"`
	Transitions  uint64  `json:"transitions"`
	RMSLeft        float64 `json:"rmsLeft"`
	RMSRight       float64 `json:"rmsRight"`
	SourceRMSLeft  float64 `json:"sourceRmsLeft"`
	SourceRMSRight float64 `json:"sourceRmsRight"`
	SegueLeadSec float64 `json:"segueLeadSec"`
}

func (m *mediaMixer) programProgress() nativeProgramProgress {
	m.mu.Lock()
	defer m.mu.Unlock()
	p := nativeProgramProgress{Paused: m.paused, Queued: len(m.autoQueue), Transitions: m.transitions, RMSLeft: m.rmsLeft, RMSRight: m.rmsRight, SourceRMSLeft: m.sourceRMSLeft, SourceRMSRight: m.sourceRMSRight}
	if m.main != nil && m.main.track != nil {
		p.CurrentEntry = m.main.track.token
		p.Looping = m.loopTracks[0] != nil && (m.main.track == m.loopTracks[0] || m.main.track == m.loopTracks[1])
		p.TrackName = m.main.track.name
		p.DurationSec = m.main.track.duration()
		p.ElapsedSec = m.main.position / float64(m.main.track.sampleRate)
		p.RemainingSec = math.Max(0, p.DurationSec-p.ElapsedSec)
		p.SegueLeadSec = cueLeadForTrack(m.main.track, 0)
	}
	if m.next != nil && m.next.track != nil {
		p.NextEntry = m.next.track.token
	} else if len(m.autoQueue) > 0 && m.autoQueue[0].track != nil {
		p.NextEntry = m.autoQueue[0].track.token
		p.SegueLeadSec = m.autoQueue[0].cueLeadSec
	}
	return p
}
