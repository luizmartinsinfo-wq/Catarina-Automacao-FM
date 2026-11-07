package main

import (
	"encoding/binary"
	"errors"
	"fmt"
	"io"
	"math"
	"os"
	"path/filepath"
	"strings"
	"sync"
	"sync/atomic"

	"github.com/hajimehoshi/go-mp3"
)

// The native engine stores MP3 PCM in 16-bit samples rather than expanding
// the whole recording to float32. This halves the decoded working set and
// allows longer recordings without the previous 10-minute pilot limit.
const maxDecodedPCMBytes = 220 * 1024 * 1024

// mediaTrack is immutable stereo PCM. Decoding happens before the real-time
// WASAPI callback; production tracks use compact int16 while old test tracks
// can still supply float32 samples.
type mediaTrack struct {
	name       string
	token      string  // unique queue-entry ID for on-air WASAPI status
	kind       string  // music, jingle, commercial... used only for automatic segue
	segueLead  float64 // explicit seconds before the playable OUT marker
	quietLead  float64 // measured fade/silence tail; calculated outside audio thread
	cutAtEnd   bool    // operator deliberately selected zero overlap
	sampleRate int
	samples    []float32 // synthetic and legacy test tracks; interleaved L/R
	pcm16      []int16   // decoded production tracks; interleaved L/R
	gain       float64
	hasGain    bool
	fadeInSec  float64
	fadeOutSec float64
	// Optional immutable voice background, decoded outside the real-time thread.
	voiceBed *mediaTrack
	voiceBedGain float64
	// Only CUE can fill this immutable-sized PCM buffer progressively. Official
	// playback still uses fully decoded tracks and the proven WASAPI path.
	stream     *cuePCMProgress
}

type cuePCMProgress struct {
	readyFrames atomic.Int64
	finished    atomic.Bool
}

func (t *mediaTrack) frames() int {
	if t == nil {
		return 0
	}
	if len(t.pcm16) != 0 {
		if t.stream != nil && t.stream.finished.Load() {
			return min(len(t.pcm16)/2, int(t.stream.readyFrames.Load()))
		}
		return len(t.pcm16) / 2
	}
	return len(t.samples) / 2
}

func (t *mediaTrack) sample(index int) float64 {
	if len(t.pcm16) != 0 {
		return float64(t.pcm16[index]) / 32768
	}
	return float64(t.samples[index])
}

func (t *mediaTrack) duration() float64 {
	if t == nil || t.sampleRate <= 0 {
		return 0
	}
	return float64(t.frames()) / float64(t.sampleRate)
}

func decodeMP3(path string) (*mediaTrack, error) {
	ext := strings.ToLower(filepath.Ext(path))
	if ext != ".mp3" && ext != ".wav" {
		return nil, errors.New("o motor WASAPI aceita arquivos MP3 e WAV")
	}
	if !filepath.IsAbs(path) {
		if _, statErr := os.Stat(path); statErr != nil {
			if executable, exeErr := os.Executable(); exeErr == nil {
				path = filepath.Join(filepath.Dir(executable), path)
			}
		}
	}
	f, err := os.Open(path)
	if err != nil {
		return nil, fmt.Errorf("não foi possível abrir o áudio: %w", err)
	}
	defer f.Close()
	if ext == ".wav" {
		return decodeNativeWAV(f, path)
	}
	decoder, err := mp3.NewDecoder(f)
	if err != nil {
		return nil, fmt.Errorf("não foi possível decodificar o MP3: %w", err)
	}
	rate := decoder.SampleRate()
	if rate < 8000 || rate > 192000 {
		return nil, errors.New("taxa de amostragem MP3 não suportada")
	}
	// Decode directly into the retained 16-bit buffer. Reading the whole PCM
	// into a byte slice and then copying it to samples temporarily tripled
	// memory use on long programs, contributing to playback stalls.
	capacity := int(decoder.Length() / 2)
	if capacity < 0 || capacity > maxDecodedPCMBytes/2 {
		capacity = 0
	}
	samples := make([]int16, 0, capacity)
	buffer := make([]byte, 64*1024)
	bytesRead := 0
	for {
		n, readErr := io.ReadFull(decoder, buffer)
		if readErr != nil && readErr != io.EOF && readErr != io.ErrUnexpectedEOF {
			return nil, fmt.Errorf("falha lendo o MP3: %w", readErr)
		}
		bytesRead += n
		if bytesRead > maxDecodedPCMBytes {
			return nil, errors.New("MP3 muito longo para o WASAPI; o arquivo excede o limite de pré-carregamento")
		}
		if n%4 != 0 {
			return nil, errors.New("o MP3 não contém amostras estéreo válidas")
		}
		for j := 0; j < n; j += 2 {
			samples = append(samples, int16(binary.LittleEndian.Uint16(buffer[j:j+2])))
		}
		if readErr == io.EOF || readErr == io.ErrUnexpectedEOF {
			break
		}
	}
	if len(samples) == 0 {
		return nil, errors.New("o MP3 não contém amostras estéreo válidas")
	}
	return &mediaTrack{name: filepath.Base(path), sampleRate: rate, pcm16: samples}, nil
}

type mediaVoice struct {
	track     *mediaTrack
	position  float64
	playedSec float64
	fadeInSec float64
}

func (v *mediaVoice) nextSample(deviceRate int) (left, right float64, available bool) {
	if v == nil || v.track == nil || v.position >= float64(v.track.frames()) {
		return 0, 0, false
	}
	i := int(v.position)
	if v.track.stream != nil {
		ready := int(v.track.stream.readyFrames.Load())
		if i+1 >= ready {
			if v.track.stream.finished.Load() && i >= ready {
				return 0, 0, false
			}
			// Decoder temporarily behind the headphones: fill silence without
			// advancing the source cursor, then resume from the exact same frame.
			if !v.track.stream.finished.Load() {
				return 0, 0, true
			}
		}
	}
	frac := v.position - float64(i)
	next := i + 1
	if next >= v.track.frames() {
		next = i
	}
	left = v.track.sample(2*i)*(1-frac) + v.track.sample(2*next)*frac
	right = v.track.sample(2*i+1)*(1-frac) + v.track.sample(2*next+1)*frac
	if v.track.hasGain {
		left, right = left*v.track.gain, right*v.track.gain
	}
	v.position += float64(v.track.sampleRate) / float64(deviceRate)
	v.playedSec += 1 / float64(deviceRate)
	if v.fadeInSec > 0 {
		gain := math.Min(1, v.playedSec/v.fadeInSec)
		left, right = left*gain, right*gain
	}
	if v.track.fadeOutSec > 0 {
		remaining := (float64(v.track.frames()) - v.position) / float64(v.track.sampleRate)
		gain := math.Max(0, math.Min(1, remaining/v.track.fadeOutSec))
		left, right = left*gain, right*gain
	}
	return left, right, true
}

type mediaMixer struct {
	mu              sync.Mutex
	main            *mediaVoice
	voiceBed        *mediaVoice
	voiceBedOwner   string
	next            *mediaVoice
	autoQueue       []queuedTrack
	loopTracks      [2]*mediaTrack
	loopFadeSec     float64
	// Only the official playout enables automatic looping for beds that arrive
	// from the GRADE after a song. Rehearsal mixers keep their explicit loops.
	officialBedLoops bool
	// Independent quick-play cart: repeat a single clip without queue changes.
	repeatSingle     bool
	transitions     uint64
	transitionSec   float64
	transitionStage float64
	volume          float64
	paused          bool
	fadeOutSec      float64
	fadeOutStage    float64
	silenceFrames   int
	rmsLeft         float64
	rmsRight        float64
	sourceRMSLeft   float64
	sourceRMSRight  float64
}

type queuedTrack struct {
	track        *mediaTrack
	crossfadeSec float64
	cueLeadSec   float64
}

// The station's automatic SEGUE starts 2s before the end of a music track.
// A sustained quiet tail below -34 dBFS may move it earlier (up to 12s).
// Analyze only decoded PCM outside the realtime callback. Never treat a
// short musical pause as an ending and never apply this rule to station IDs.
const (
	autoSegueSeconds = 2.0
	autoSegueMaxLead = 12.0
	quietRMSLimit    = 0.01995262315 // -34 dBFS
)

func detectQuietTail(t *mediaTrack) float64 {
	if t == nil || t.kind != "music" || t.sampleRate <= 0 || t.duration() < 4 {
		return 0
	}
	window := int(float64(t.sampleRate) * .1)
	if window < 1 {
		window = 1
	}
	end := t.frames()
	first := end - int(float64(t.sampleRate)*autoSegueMaxLead)
	if first < 0 {
		first = 0
	}
	quietFrames := 0
	foundAudibleBoundary := false
	for hi := end; hi > first; {
		lo := hi - window
		if lo < first {
			lo = first
		}
		var power float64
		// A sparse RMS estimate is sufficient to detect a sustained tail;
		// each window scans both channels but never changes PCM samples.
		step := (hi - lo) / 256
		if step < 1 {
			step = 1
		}
		count := 0
		for f := lo; f < hi; f += step {
			l, r := t.sample(2*f), t.sample(2*f+1)
			power += l*l + r*r
			count += 2
		}
		if count == 0 || math.Sqrt(power/float64(count)) > quietRMSLimit {
			foundAudibleBoundary = count > 0
			break
		}
		quietFrames += hi - lo
		hi = lo
	}
	quiet := float64(quietFrames) / float64(t.sampleRate)
	if quiet < .45 || quiet >= t.duration()-1 || !foundAudibleBoundary {
		return 0
	}
	// A little guard before the quiet starts prevents a fragment of silence.
	return math.Min(autoSegueMaxLead, quiet+.2)
}

func cueLeadForTrack(outgoing *mediaTrack, crossfadeSec float64) float64 {
	if outgoing == nil {
		return math.Max(0, crossfadeSec)
	}
	lead := math.Max(0, crossfadeSec)
	if outgoing.segueLead > 0 {
		// The operator's purple marker wins even if a saved crossfade is longer.
		// renderAudio shortens that crossfade to the remaining running time.
		lead = outgoing.segueLead
	} else if outgoing.kind == "music" && !outgoing.cutAtEnd {
		lead = math.Max(lead, math.Max(autoSegueSeconds, outgoing.quietLead))
	}
	// Short recordings must keep a recognizable portion of the recording.
	return math.Min(lead, math.Max(0, outgoing.duration()-.05))
}

func newMediaMixer(track *mediaTrack, fadeInSec float64, volume float64) *mediaMixer {
	return &mediaMixer{main: &mediaVoice{track: track, fadeInSec: fadeInSec}, volume: volume}
}

func copyVoice(v *mediaVoice) *mediaVoice {
	if v == nil {
		return nil
	}
	clone := *v // Track data is immutable and can be safely shared.
	return &clone
}

func (m *mediaMixer) clone() *mediaMixer {
	m.mu.Lock()
	defer m.mu.Unlock()
	return &mediaMixer{
		main:            copyVoice(m.main),
		next:            copyVoice(m.next),
		autoQueue:       append([]queuedTrack(nil), m.autoQueue...),
		loopTracks:      m.loopTracks,
		loopFadeSec:     m.loopFadeSec,
		officialBedLoops: m.officialBedLoops,
		repeatSingle:    m.repeatSingle,
		transitions:     m.transitions,
		transitionSec:   m.transitionSec,
		transitionStage: m.transitionStage,
		volume:          m.volume,
		paused:          m.paused,
		fadeOutSec:      m.fadeOutSec,
		fadeOutStage:    m.fadeOutStage,
		silenceFrames:   m.silenceFrames,
		rmsLeft:         m.rmsLeft,
		rmsRight:        m.rmsRight,
		sourceRMSLeft:   m.sourceRMSLeft,
		sourceRMSRight:  m.sourceRMSRight,
	}
}

// levels reports the RMS of the samples actually sent to this output.
// Every native channel owns a mixer, so no other bus can contaminate its VU.
func (m *mediaMixer) levels() (left, right float64) {
	m.mu.Lock()
	defer m.mu.Unlock()
	return m.rmsLeft, m.rmsRight
}

// sourceLevels are measured before the output volume. Individual input VUs
// keep showing the playing signal when the GERAL master is muted.
func (m *mediaMixer) sourceLevels() (left, right float64) {
	m.mu.Lock()
	defer m.mu.Unlock()
	return m.sourceRMSLeft, m.sourceRMSRight
}

func (m *mediaMixer) enableLoop(first, second *mediaTrack, fadeSec float64) {
	m.mu.Lock()
	defer m.mu.Unlock()
	m.loopTracks = [2]*mediaTrack{first, second}
	m.loopFadeSec = fadeSec
}

// syncOfficialBedLoopLocked follows the track actually on air, not the kind
// of the very first PLAY in the WASAPI session. A bed can also arrive via an
// automatic segue or the operator's PRÓXIMO command.
func (m *mediaMixer) syncOfficialBedLoopLocked() {
	if !m.officialBedLoops || m.main == nil || m.main.track == nil {
		return
	}
	if m.main.track.kind == "bed" {
		if m.loopTracks[0] != m.main.track || m.loopTracks[1] != m.main.track {
			m.loopTracks = [2]*mediaTrack{m.main.track, m.main.track}
			m.loopFadeSec = 0.1
		}
	} else if m.loopTracks[0] != nil && m.loopTracks[0] == m.loopTracks[1] {
		m.loopTracks = [2]*mediaTrack{}
	}
}

func (m *mediaMixer) officialBedLoopActiveLocked() bool {
	return m.main != nil && m.main.track != nil && m.loopTracks[0] != nil &&
		m.loopTracks[0] == m.loopTracks[1] && m.main.track == m.loopTracks[0] && m.fadeOutSec == 0
}

// enqueueAuto prepares a track without touching the current music. The audio
// callback starts it only when the current track is near its end.
func (m *mediaMixer) enqueueAuto(track *mediaTrack, crossfadeSec float64) error {
	m.mu.Lock()
	defer m.mu.Unlock()
	if m.main == nil && m.next == nil {
		return errors.New("o canal não tem música em reprodução")
	}
	if len(m.autoQueue) >= 50 {
		return errors.New("fila cheia (máximo 50 músicas)")
	}
	var outgoing *mediaTrack
	if m.main != nil {
		outgoing = m.main.track
	} else if m.next != nil {
		outgoing = m.next.track
	}
	m.autoQueue = append(m.autoQueue, queuedTrack{track: track, crossfadeSec: crossfadeSec, cueLeadSec: cueLeadForTrack(outgoing, crossfadeSec)})
	return nil
}

// cancelAuto removes only a track that has not begun mixing. It is used when
// the operator inserts a new item (notably PAUSA) before a prepared jingle.
// Once a transition starts, this refuses to rewrite the on-air audio.
func (m *mediaMixer) cancelAuto(token string) error {
	m.mu.Lock()
	defer m.mu.Unlock()
	if token == "" {
		return errors.New("identificação de pré-carga vazia")
	}
	if m.next != nil && m.next.track != nil && m.next.track.token == token {
		return errors.New("a transição com o áudio antecipado já começou; aguarde para editar")
	}
	if m.main != nil && m.main.track != nil && m.main.track.token == token {
		return errors.New("o áudio antecipado já está tocando")
	}
	for i, item := range m.autoQueue {
		if item.track != nil && item.track.token == token {
			m.autoQueue = append(m.autoQueue[:i], m.autoQueue[i+1:]...)
			return nil
		}
	}
	return errors.New("o áudio preparado já iniciou ou não está mais reservado")
}

func (m *mediaMixer) queue(track *mediaTrack, crossfadeSec float64) error {
	m.mu.Lock()
	defer m.mu.Unlock()
	if m.main == nil {
		return errors.New("o canal não tem música em reprodução")
	}
	if m.next != nil {
		return errors.New("aguarde terminar a transição antes de inserir outra música")
	}
	// Reservar um áudio durante a trilha não é autorização para encerrá-la.
	// O operador precisa usar PRÓXIMO; só então a reserva entra no ar.
	if m.officialBedLoopActiveLocked() {
		if len(m.autoQueue) >= 50 {
			return errors.New("fila cheia (máximo 50 músicas)")
		}
		m.autoQueue = append(m.autoQueue, queuedTrack{track: track, crossfadeSec: crossfadeSec})
		return nil
	}
	m.next = &mediaVoice{track: track, fadeInSec: track.fadeInSec}
	m.transitionSec = math.Max(0, crossfadeSec)
	m.transitionStage = 0
	m.fadeOutSec = 0
	m.fadeOutStage = 0
	return nil
}

func (m *mediaMixer) setVolume(percent int) {
	m.mu.Lock()
	m.volume = float64(percent) / 100
	m.mu.Unlock()
}

// Updating a quick cart LOOP must not replace its playback stream or timeline.
func (m *mediaMixer) setRepeatSingle(value bool) {
	m.mu.Lock()
	m.repeatSingle = value
	m.mu.Unlock()
}

func (m *mediaMixer) setPaused(paused bool) {
	m.mu.Lock()
	m.paused = paused
	m.mu.Unlock()
}

// seekProgram moves only the exact on-air entry, in seconds relative to its
// playable IN/OUT excerpt. The queue and the decoded PCM are never modified.
// A transition already mixing two tracks must finish before a manual seek.
func (m *mediaMixer) seekProgram(entryID string, seconds float64) (float64, error) {
	m.mu.Lock()
	defer m.mu.Unlock()
	if m.main == nil || m.main.track == nil || entryID == "" || m.main.track.token != entryID {
		return 0, errors.New("o áudio em reprodução mudou; tente novamente")
	}
	if m.next != nil || m.fadeOutSec > 0 {
		return 0, errors.New("aguarde o término da transição para avançar o áudio")
	}
	if math.IsNaN(seconds) || math.IsInf(seconds, 0) || seconds < 0 {
		return 0, errors.New("posição de reprodução inválida")
	}
	track := m.main.track
	if track.sampleRate <= 0 || track.frames() <= 1 {
		return 0, errors.New("áudio sem duração válida para avançar")
	}
	// Never seek to EOF: it could unexpectedly start the next scheduled item.
	end := math.Max(0, track.duration()-math.Min(.25, track.duration()*.1))
	position := math.Min(end, seconds)
	m.main.position = math.Min(float64(track.frames()-1), position*float64(track.sampleRate))
	m.main.playedSec = position
	m.silenceFrames = 0
	return m.main.position / float64(track.sampleRate), nil
}

// skipToQueued advances only the isolated native rehearsal. Already decoded
// queued audio is reused, so NEXT never opens an arbitrary filesystem path.
func (m *mediaMixer) skipToQueued() error {
	m.mu.Lock()
	defer m.mu.Unlock()
	if m.next != nil {
		m.main = m.next
		m.next = nil
	} else if len(m.autoQueue) > 0 {
		m.main = &mediaVoice{track: m.autoQueue[0].track, fadeInSec: m.autoQueue[0].track.fadeInSec}
		m.autoQueue = m.autoQueue[1:]
	} else {
		return errors.New("próximo áudio ainda não foi preparado; aguarde alguns segundos")
	}
	m.transitionSec, m.transitionStage = 0, 0
	m.fadeOutSec, m.fadeOutStage = 0, 0
	m.silenceFrames = 0
	m.paused = false
	// PRÓXIMO encerra a repetição da trilha anterior: a música seguinte
	// nunca deve reabrir o antigo LOOP quando sua própria fila terminar.
	if m.loopTracks[0] != nil && m.main != nil && m.main.track != m.loopTracks[0] && m.main.track != m.loopTracks[1] {
		m.loopTracks = [2]*mediaTrack{}
	}
	m.syncOfficialBedLoopLocked()
	m.transitions++
	return nil
}

func (m *mediaMixer) fadeOut(sec float64) {
	m.mu.Lock()
	m.loopTracks = [2]*mediaTrack{}
	m.autoQueue = nil
	m.fadeOutSec = sec
	m.fadeOutStage = 0
	m.mu.Unlock()
}

func (m *mediaMixer) status() string {
	m.mu.Lock()
	defer m.mu.Unlock()
	if m.main == nil {
		return "sem música ativa"
	}
	result := fmt.Sprintf("%s (%.0f/%.0fs) - volume %.0f%%", m.main.track.name,
		m.main.position/float64(m.main.track.sampleRate), m.main.track.duration(), m.volume*100)
	if m.paused {
		result += " | PAUSADO"
	}
	if m.next != nil {
		result += " → " + m.next.track.name
	}
	if len(m.autoQueue) > 0 {
		result += fmt.Sprintf(" | fila automática: %d, próxima %s", len(m.autoQueue), m.autoQueue[0].track.name)
	}
	if m.loopTracks[0] != nil {
		result += fmt.Sprintf(" | CICLO contínuo | transições: %d", m.transitions)
	}
	return result
}

// A small read-only snapshot lets the off-air UI progressively enqueue full
// tracks instead of decoding an entire program in advance.
func (m *mediaMixer) rehearsalProgress() (remaining float64, queued int, paused bool) {
	m.mu.Lock()
	defer m.mu.Unlock()
	if m.main != nil && m.main.track != nil {
		remaining = (float64(m.main.track.frames()) - m.main.position) / float64(m.main.track.sampleRate)
		if remaining < 0 {
			remaining = 0
		}
	}
	return remaining, len(m.autoQueue), m.paused
}

// rehearsalNowPlaying supplies structured read-only metadata for the studio
// monitor. It never changes mixer state or the on-air playlist.
func (m *mediaMixer) rehearsalNowPlaying() (name, next string, elapsed, duration float64) {
	m.mu.Lock()
	defer m.mu.Unlock()
	if m.main != nil && m.main.track != nil {
		name = m.main.track.name
		elapsed = m.main.position / float64(m.main.track.sampleRate)
		duration = m.main.track.duration()
		if elapsed > duration {
			elapsed = duration
		}
	}
	if m.next != nil && m.next.track != nil {
		next = m.next.track.name
	} else if len(m.autoQueue) > 0 && m.autoQueue[0].track != nil {
		next = m.autoQueue[0].track.name
	}
	return
}

// renderAudio is called only by a WASAPI playback thread. The mutex protects
// edits from the console while keeping the audio samples independent of UI.
// It returns true after the song and a short drain of the audio device buffer.
func (m *mediaMixer) renderAudio(destination []byte, cfg pcmFormat) (bool, error) {
	m.mu.Lock()
	defer m.mu.Unlock()
	if len(destination)%cfg.blockAlign != 0 {
		return false, errors.New("buffer não está alinhado ao formato do dispositivo")
	}
	if m.paused {
		clear(destination)
		m.rmsLeft, m.rmsRight = 0, 0
		m.sourceRMSLeft, m.sourceRMSRight = 0, 0
		// Silence is not end-of-stream. Returning true here caused the WASAPI
		// worker to exit on PAUSE, losing the exact playback position.
		return false, nil
	}
	m.syncOfficialBedLoopLocked()
	count := len(destination) / cfg.blockAlign
	var powerLeft, powerRight, sourcePowerLeft, sourcePowerRight float64
	for i := 0; i < count; i++ {
		if m.repeatSingle && m.main != nil && m.next == nil && m.fadeOutSec == 0 &&
			m.main.position >= float64(m.main.track.frames()) {
			m.main = &mediaVoice{track: m.main.track, fadeInSec: m.main.fadeInSec}
			m.transitions++
		}
		// Uma trilha oficial em LOOP aponta duas vezes para o MESMO PCM.
		// Reinicie-a diretamente, sem inserir uma copia na fila automatica:
		// essa copia tinha o mesmo entryId e podia ser confundida com a
		// proxima faixa real no painel e no comando PRÓXIMO do operador.
		if m.officialBedLoopActiveLocked() && m.next == nil &&
			m.main.position >= float64(m.main.track.frames()) {
			m.main = &mediaVoice{track: m.loopTracks[0], fadeInSec: m.loopTracks[0].fadeInSec}
			m.transitions++
		}
		// O ensaio antigo também suporta ciclos de duas faixas diferentes.
		if m.main != nil && m.next == nil && len(m.autoQueue) == 0 && m.loopTracks[0] != nil &&
			m.loopTracks[0] != m.loopTracks[1] && m.fadeOutSec == 0 {
			upcoming := m.loopTracks[0]
			if m.main.track == upcoming {
				upcoming = m.loopTracks[1]
			}
			m.autoQueue = append(m.autoQueue, queuedTrack{track: upcoming, crossfadeSec: m.loopFadeSec, cueLeadSec: m.loopFadeSec})
		}
		if m.main != nil && m.next == nil && len(m.autoQueue) > 0 && m.fadeOutSec == 0 && !m.officialBedLoopActiveLocked() {
			item := m.autoQueue[0]
			remaining := (float64(m.main.track.frames()) - m.main.position) / float64(m.main.track.sampleRate)
			// Short files start the transition immediately when they cannot
			// accommodate the desired crossfade length.
			if remaining <= item.cueLeadSec+1/float64(cfg.sampleRate) {
				m.autoQueue = m.autoQueue[1:]
				m.next = &mediaVoice{track: item.track, fadeInSec: item.track.fadeInSec}
				m.transitionSec = math.Min(item.crossfadeSec, math.Max(0, remaining))
				m.transitionStage = 0
			}
		}
		var l, r float64
		if m.main != nil {
			var ok bool
			l, r, ok = m.main.nextSample(cfg.sampleRate)
			if !ok {
				m.main = nil
			}
		}
		if m.next != nil {
			nL, nR, ok := m.next.nextSample(cfg.sampleRate)
			if !ok {
				m.next = nil
			} else {
				t := 1.0
				if m.transitionSec > 0 {
					t = math.Min(1, m.transitionStage/m.transitionSec)
				}
				outgoingGain := math.Cos(t * math.Pi / 2)
				incomingGain := math.Sin(t * math.Pi / 2)
				// A vinheta entra imediatamente no nivel definido pelo seu
				// proprio editor. O crossfade retira a musica anterior, sem
				// acrescentar outro fade-in ao audio da vinheta. Caso o operador
				// tenha programado um fade-in individual, nextSample ja o aplica.
				if m.next.track.kind == "jingle" {
					incomingGain = 1
				}
				l, r = l*outgoingGain+nL*incomingGain,
					r*outgoingGain+nR*incomingGain
				m.transitionStage += 1 / float64(cfg.sampleRate)
				if t >= 1 || m.main == nil {
					m.main, m.next = m.next, nil
					m.transitionSec, m.transitionStage = 0, 0
					m.transitions++
					m.syncOfficialBedLoopLocked()
					if m.loopTracks[0] != nil && m.main != nil && m.main.track != m.loopTracks[0] && m.main.track != m.loopTracks[1] {
						m.loopTracks = [2]*mediaTrack{}
					}
				}
			}
		}
		// Voice beds follow the actual PCM track on air. The legacy browser
		// VoiceBed is not audible on the independent official WASAPI output.
		// This overlay never touches the queue, musical LOOP or commercials.
		if m.main == nil || m.main.track == nil || m.main.track.voiceBed == nil {
			m.voiceBed, m.voiceBedOwner = nil, ""
		} else {
			voice := m.main.track
			if m.voiceBed == nil || m.voiceBedOwner != voice.token {
				m.voiceBed = &mediaVoice{track: voice.voiceBed}
				m.voiceBedOwner = voice.token
			}
			if m.voiceBed != nil {
				bl, br, ok := m.voiceBed.nextSample(cfg.sampleRate)
				if !ok { // The voice continues; the background repeats seamlessly.
					m.voiceBed = &mediaVoice{track: voice.voiceBed}
					bl, br, ok = m.voiceBed.nextSample(cfg.sampleRate)
				}
				if ok {
					gain := voice.voiceBedGain
					if remaining := voice.frames() - int(m.main.position); remaining < int(.4*float64(voice.sampleRate)) {
						gain *= math.Max(0, float64(remaining)/(.4*float64(voice.sampleRate)))
					}
					l += bl*gain
					r += br*gain
				}
			}
		}
		if m.fadeOutSec > 0 {
			gain := math.Max(0, 1-m.fadeOutStage/m.fadeOutSec)
			l, r = l*gain, r*gain
			m.fadeOutStage += 1 / float64(cfg.sampleRate)
			if m.fadeOutStage >= m.fadeOutSec {
				m.main, m.next = nil, nil
			}
		}
		sourcePowerLeft += l * l
		sourcePowerRight += r * r
		l, r = l*m.volume, r*m.volume
		powerLeft += l * l
		powerRight += r * r
		writeStereoFrame(destination, cfg, i, l, r)
		if m.main == nil && m.next == nil {
			m.silenceFrames++
		} else {
			m.silenceFrames = 0
		}
	}
	if count > 0 {
		m.rmsLeft = math.Sqrt(powerLeft / float64(count))
		m.rmsRight = math.Sqrt(powerRight / float64(count))
		m.sourceRMSLeft = math.Sqrt(sourcePowerLeft / float64(count))
		m.sourceRMSRight = math.Sqrt(sourcePowerRight / float64(count))
	}
	// 0.65 s of silence ensures the shared-mode WASAPI buffer has drained.
	return m.silenceFrames >= int(float64(cfg.sampleRate)*0.65), nil
}
