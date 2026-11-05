//go:build windows

package main

import (
	"errors"
	"fmt"
	"net/http"
	"path/filepath"
	"strconv"
	"strings"
	"sync"
	"time"
)

// Isolated WASAPI playback for non-program channels. These managers never
// consume queue entries from the official automation transport.
type nativePreview struct {
	mu      sync.Mutex
	session string
	device  soundDevice
	mixer   *mediaMixer
	decodeStop func() // cancellation of progressive CUE MP3 decoding only
	stop    chan struct{}
	done    chan error
	once    sync.Once
}

func (p *nativePreview) close() {
	if p != nil {
		p.once.Do(func() { close(p.stop) })
	}
}

type nativePreviewManager struct {
	opMu    sync.Mutex
	mu      sync.Mutex
	current *nativePreview
	lastErr string
	request uint64
	pending chan struct{}
}

// STOP is deliberately independent of opMu: decoding a long MP3 or opening
// a USB WASAPI device must never hold the user's Stop button hostage.
func (m *nativePreviewManager) cancelCurrent() {
	m.mu.Lock()
	m.request++
	if m.pending != nil { close(m.pending); m.pending = nil }
	old := m.current
	m.current = nil
	m.lastErr = ""
	m.mu.Unlock()
	if old != nil { old.close() }
	if old != nil && old.decodeStop != nil { old.decodeStop() }
}

func (m *nativePreviewManager) nextRequest() uint64 {
	m.mu.Lock()
	m.request++
	if m.pending != nil { close(m.pending); m.pending = nil }
	ticket := m.request
	m.mu.Unlock()
	return ticket
}

func (m *nativePreviewManager) requestActive(ticket uint64) bool {
	m.mu.Lock()
	active := m.request == ticket
	m.mu.Unlock()
	return active
}

var nativePreviewSystem nativePreviewManager

// Independent cart stream. Neither stops the program nor borrows the CUE stream.
var nativeCartTestSystem nativePreviewManager

// 24 slots are truly independent WASAPI shared-mode players. The original
// diagnostics endpoint (without a slot) is left untouched for compatibility.
var nativeCartSlots [24]nativePreviewManager

// AUX is independent of the buttons bus, so both may play simultaneously.
var nativeAuxSystem nativePreviewManager

// Third WASAPI channel, strictly a rehearsal: never linked to the actual broadcast PLAY.
var nativeGradeTestSystem nativePreviewManager

func startNativePreview(device soundDevice, mixer *mediaMixer) (*nativePreview, error) {
	return startNativePreviewWithOptions(device, mixer, nil, false)
}

func startNativePreviewWithOptions(device soundDevice, mixer *mediaMixer, cancel <-chan struct{}, fastCue bool) (*nativePreview, error) {
	p := &nativePreview{session: uid(), device: device, mixer: mixer, stop: make(chan struct{}), done: make(chan error, 1)}
	ready := make(chan error, 1)
	go func() { p.done <- playWASAPIWithMode(device.id, mixer.renderAudio, p.stop, ready, fastCue) }()
	select {
	case err := <-ready:
		if err != nil {
			p.close()
			return nil, err
		}
		return p, nil
	case <-cancel:
		p.close()
		return nil, errors.New("início cancelado pelo operador")
	case <-time.After(7 * time.Second):
		p.close()
		return nil, fmt.Errorf("a placa %q demorou para responder", device.name)
	}
}

func (a *App) nativeAudioHandler(w http.ResponseWriter, r *http.Request) {
	manager := &nativePreviewSystem
	channel := "cue"
	if r.URL.Path == "/api/native-cart" {
		manager = &nativeCartTestSystem
		channel = "buttons"
	} else if r.URL.Path == "/api/native-aux" {
		manager = &nativeAuxSystem
		channel = "aux"
	} else if r.URL.Path == "/api/native-grade-test" {
		manager = &nativeGradeTestSystem
		channel = "grade-rehearsal"
	}
	if (channel == "buttons" || channel == "aux") && r.URL.Query().Has("slot") {
		slot, err := strconv.Atoi(r.URL.Query().Get("slot"))
		if err != nil || slot < 0 || slot >= len(nativeCartSlots) {
			fail(w, errors.New("botão de áudio inválido"), 400)
			return
		}
		manager = &nativeCartSlots[slot]
	}
	if r.Method == http.MethodGet {
		// Frequent VU updates must not enumerate all Windows devices each time.
		list := make([]map[string]any, 0)
		if !r.URL.Query().Has("levels") {
			devices, err := enumerateDevices()
			if err != nil {
				fail(w, err, 500)
				return
			}
			for i, d := range devices {
				list = append(list, map[string]any{"index": i + 1, "id": d.id, "name": d.name, "default": d.isDefault})
			}
		}
		manager.mu.Lock()
		if p := manager.current; p != nil {
			select {
			case endedErr := <-p.done:
				if endedErr != nil {
					manager.lastErr = endedErr.Error()
				}
				manager.current = nil
			default:
			}
		}
		playing := manager.current != nil
		device := ""
		status := ""
		session := ""
		remaining, queued, paused := float64(0), 0, false
		trackName, nextName := "", ""
		elapsed, duration := float64(0), float64(0)
		rmsLeft, rmsRight := float64(0), float64(0)
		sourceLeft, sourceRight := float64(0), float64(0)
		if p := manager.current; p != nil {
			device = p.device.name
			status = p.mixer.status()
			session = p.session
			remaining, queued, paused = p.mixer.rehearsalProgress()
			trackName, nextName, elapsed, duration = p.mixer.rehearsalNowPlaying()
			if !paused {
				rmsLeft, rmsRight = p.mixer.levels()
				sourceLeft, sourceRight = p.mixer.sourceLevels()
			}
		}
		lastErr := manager.lastErr
		manager.mu.Unlock()
		send(w, map[string]any{"supported": true, "mode": "off-air-only", "channel": channel, "devices": list, "playing": playing, "device": device, "status": status, "session": session, "lastError": lastErr, "remainingSec": remaining, "queuedCount": queued, "paused": paused, "trackName": trackName, "nextName": nextName, "elapsedSec": elapsed, "durationSec": duration, "rmsLeft": rmsLeft, "rmsRight": rmsRight, "sourceRmsLeft": sourceLeft, "sourceRmsRight": sourceRight})
		return
	}
	if !a.requireLease(w, r) {
		return
	}
	var input struct {
		Action      string  `json:"action"`
		TrackID     string  `json:"trackId"`
		Device      int     `json:"device"`
		DeviceID    string  `json:"deviceId"`
		Volume      int     `json:"volume"`
		Loop        bool    `json:"loop"`
		FadeSec     float64 `json:"fadeSec"`
		FolderIndex int     `json:"folderIndex"`
		FileIndex   int     `json:"fileIndex"`
		FileName    string  `json:"fileName"`
		LegacyIndex int     `json:"legacyIndex"`
		LegacyTitle string  `json:"legacyTitle"`
		LegacyKind  string  `json:"legacyKind"`
		Session     string  `json:"session"`
	}
	if !decode(w, r, &input) {
		return
	}
	action := strings.ToLower(strings.TrimSpace(input.Action))
	if action == "warmup" {
		// Prepare registered media for CUE or a specific WASAPI button.
		// No device is opened, no transport is started, and AR is untouched.
		if channel != "cue" && !((channel == "buttons" || channel == "aux") && r.URL.Query().Has("slot")) {
			fail(w, errors.New("pré-carregamento indisponível neste canal"), 400)
			return
		}
		a.store.mu.Lock()
		selected, found := a.store.trackLocked(input.TrackID)
		a.store.mu.Unlock()
		if !found || strings.EqualFold(selected.Kind, "reading") || !strings.HasSuffix(strings.ToLower(selected.Path), ".mp3") && !strings.HasSuffix(strings.ToLower(selected.Path), ".wav") {
			fail(w, errors.New("áudio não encontrado na biblioteca"), 404)
			return
		}
		cache := &officialPCMCache
		if channel == "buttons" || channel == "aux" { cache = &buttonsPCMCache }
		if _, err := cache.load(selected.Path); err != nil {
			fail(w, err, 400)
			return
		}
		send(w, map[string]bool{"ok": true, "ready": true})
		return
	}
	if action == "pause" || action == "resume" {
		if channel != "grade-rehearsal" {
			fail(w, errors.New("pausa nativa disponível somente no ensaio da grade"), 400)
			return
		}
		manager.opMu.Lock()
		defer manager.opMu.Unlock()
		manager.mu.Lock()
		current := manager.current
		manager.mu.Unlock()
		if current == nil {
			fail(w, errors.New("nenhum ensaio em reprodução"), 409)
			return
		}
		if input.Session != "" && input.Session != current.session {
			fail(w, errors.New("a sessão de ensaio mudou"), 409)
			return
		}
		current.mixer.setPaused(action == "pause")
		send(w, map[string]any{"ok": true, "status": current.mixer.status()})
		return
	}
	if action == "skip" {
		if channel != "grade-rehearsal" {
			fail(w, errors.New("PRÓXIMO nativo disponível somente no ensaio da grade"), 400)
			return
		}
		manager.opMu.Lock()
		defer manager.opMu.Unlock()
		manager.mu.Lock()
		current := manager.current
		manager.mu.Unlock()
		if current == nil {
			fail(w, errors.New("nenhum ensaio nativo ativo"), 409)
			return
		}
		if input.Session != "" && input.Session != current.session {
			fail(w, errors.New("a sessão de ensaio mudou"), 409)
			return
		}
		if err := current.mixer.skipToQueued(); err != nil {
			fail(w, err, 409)
			return
		}
		send(w, map[string]any{"ok": true, "status": current.mixer.status(), "session": current.session})
		return
	}
	if action == "queue" || action == "autoqueue" || action == "autoqueuefolder" || action == "autoqueuelegacy" || action == "autoqueuelegacyshort" {
		if channel != "grade-rehearsal" {
			fail(w, errors.New("fila WASAPI disponível somente no ensaio da grade"), 400)
			return
		}
		if input.FadeSec < 0 || input.FadeSec > 15 {
			fail(w, errors.New("transição deve estar entre 0 e 15 segundos"), 400)
			return
		}
		manager.opMu.Lock()
		defer manager.opMu.Unlock()
		manager.mu.Lock()
		current := manager.current
		manager.mu.Unlock()
		if current == nil {
			fail(w, errors.New("inicie o ensaio da grade antes"), 409)
			return
		}
		if input.Session != "" && input.Session != current.session {
			fail(w, errors.New("sessão de ensaio substituída"), 409)
			return
		}
		trackPath := ""
		if action == "autoqueuelegacy" || action == "autoqueuelegacyshort" {
			var err error
			trackPath, err = a.legacyGradeFile(input.LegacyIndex, input.LegacyTitle)
			if err != nil {
				fail(w, err, 404)
				return
			}
		} else if action == "autoqueuefolder" {
			var err error
			trackPath, err = a.nativeFolderFile(input.FolderIndex, input.FileIndex, input.FileName)
			if err != nil {
				fail(w, err, 404)
				return
			}
		} else {
			a.store.mu.Lock()
			track, found := a.store.trackLocked(input.TrackID)
			a.store.mu.Unlock()
			if !found || strings.ToLower(track.Kind) == "reading" {
				fail(w, errors.New("MP3 não encontrado"), 404)
				return
			}
			trackPath = track.Path
		}
		decoded, err := decodeMP3(trackPath)
		if err != nil {
			fail(w, err, 400)
			return
		}
		if action == "autoqueuelegacyshort" {
			decoded = shortNativeRehearsalTrack(decoded, strings.EqualFold(input.LegacyKind, "music"))
		}
		if action == "queue" {
			err = current.mixer.queue(decoded, input.FadeSec)
		} else {
			err = current.mixer.enqueueAuto(decoded, input.FadeSec)
		}
		if err != nil {
			fail(w, err, 409)
			return
		}
		send(w, map[string]any{"ok": true, "status": current.mixer.status()})
		return
	}
	if action == "volume" {
		if input.Volume < 0 || input.Volume > 100 {
			fail(w, errors.New("volume deve estar entre 0 e 100"), 400)
			return
		}
		manager.opMu.Lock()
		defer manager.opMu.Unlock()
		manager.mu.Lock()
		current := manager.current
		manager.mu.Unlock()
		if current == nil {
			fail(w, errors.New("nenhum áudio neste canal"), 409)
			return
		}
		current.mixer.setVolume(input.Volume)
		send(w, map[string]any{"ok": true, "volume": input.Volume})
		return
	}
	if action == "loop" {
		if (channel != "buttons" && channel != "aux") || !r.URL.Query().Has("slot") {
			fail(w, errors.New("LOOP individual disponível somente nos botões"), 400)
			return
		}
		manager.mu.Lock()
		current := manager.current
		manager.mu.Unlock()
		if current == nil { fail(w, errors.New("botão não está tocando"), 409); return }
		current.mixer.setRepeatSingle(input.Loop)
		send(w, map[string]any{"ok": true, "loop": input.Loop})
		return
	}
	if action == "stop" {
		manager.cancelCurrent()
		send(w, map[string]bool{"ok": true})
		return
	}
	if action != "play" && action != "switch" && action != "playfolder" && action != "playlegacy" && action != "playlegacyshort" {
		fail(w, errors.New("ação inválida"), 400)
		return
	}
	ticket := manager.nextRequest()
	devices, err := enumerateDevices()
	if err != nil {
		fail(w, err, 500)
		return
	}
	var device soundDevice
	if input.DeviceID != "" {
		for _, available := range devices {
			if available.id == input.DeviceID {
				device = available
				break
			}
		}
	} else if input.Device >= 1 && input.Device <= len(devices) {
		// Backwards-compatible index for the legacy isolated audio diagnostics.
		device = devices[input.Device-1]
	}
	if device.id == "" {
		fail(w, errors.New("placa WASAPI indisponível; escolha a saída novamente"), 409)
		return
	}
	manager.opMu.Lock()
	defer manager.opMu.Unlock()
	if !manager.requestActive(ticket) {
		fail(w, errors.New("início cancelado pelo operador"), 409)
		return
	}
	var mixer *mediaMixer
	var stopDecode func()
	transferred := false
	defer func() {
		if !transferred && stopDecode != nil && action != "switch" { stopDecode() }
	}()
	if action == "play" || action == "playfolder" || action == "playlegacy" || action == "playlegacyshort" {
		// Only tracks the application already knows about may be opened;
		// the endpoint does not accept arbitrary filesystem paths.
		trackPath := ""
		var registeredTrack Track
		if action == "playlegacy" || action == "playlegacyshort" {
			if channel != "grade-rehearsal" {
				fail(w, errors.New("grade anterior somente no ensaio"), 400)
				return
			}
			var err error
			trackPath, err = a.legacyGradeFile(input.LegacyIndex, input.LegacyTitle)
			if err != nil {
				fail(w, err, 404)
				return
			}
		} else if action == "playfolder" {
			if channel != "grade-rehearsal" {
				fail(w, errors.New("pastas somente no ensaio da grade"), 400)
				return
			}
			var err error
			trackPath, err = a.nativeFolderFile(input.FolderIndex, input.FileIndex, input.FileName)
			if err != nil {
				fail(w, err, 404)
				return
			}
		} else {
			a.store.mu.Lock()
			track, ok := a.store.trackLocked(input.TrackID)
			a.store.mu.Unlock()
			if !ok {
				fail(w, errors.New("música não encontrada na biblioteca"), 404)
				return
			}
			if strings.ToLower(track.Kind) == "reading" {
				fail(w, errors.New("item não é áudio"), 400)
				return
			}
			registeredTrack = track
			trackPath = track.Path
		}
		var decoded *mediaTrack
		// Use predecoded PCM for ready carts. If their background warmup is
		// still running, do not wait for its lock: start the MP3 progressively.
		// The official grade, WAV files and edited clips remain unchanged.
		if action == "play" && registeredTrack.Edit == nil && strings.EqualFold(filepath.Ext(trackPath), ".mp3") {
			if channel == "cue" {
				decoded, stopDecode, _ = startProgressiveCue(trackPath)
			} else if channel == "buttons" || channel == "aux" {
				if cached, ok := buttonsPCMCache.ready(trackPath); ok {
					decoded = cached
				} else {
					decoded, stopDecode, _ = startProgressiveCue(trackPath)
				}
			}
		}
		if decoded == nil {
			cache := &officialPCMCache
			if channel == "buttons" || channel == "aux" { cache = &buttonsPCMCache }
			decoded, err = cache.load(trackPath)
			if err != nil {
				fail(w, err, 400)
				return
			}
		}
		if action == "play" {
			if stopDecode != nil {
				decoded.name = registeredTrack.Title
				decoded.kind = registeredTrack.Kind
				decoded.gain = 1
				decoded.hasGain = true
			} else {
				decoded, err = nativeProgramClip(registeredTrack, decoded)
				if err != nil {
					fail(w, err, 400)
					return
				}
			}
		}
		if action == "playlegacyshort" {
			decoded = shortNativeRehearsalTrack(decoded, strings.EqualFold(input.LegacyKind, "music"))
		}
		initialVolume := 80
		if input.Volume >= 0 && input.Volume <= 100 && input.DeviceID != "" {
			initialVolume = input.Volume
		}
		mixer = newMediaMixer(decoded, decoded.fadeInSec, float64(initialVolume)/100)
		mixer.repeatSingle = input.Loop && (channel == "buttons" || channel == "aux") && r.URL.Query().Has("slot")
	} else {
		manager.mu.Lock()
		previous := manager.current
		if previous != nil {
			select {
			case <-previous.done:
				manager.current = nil
			default:
				mixer = previous.mixer.clone()
		stopDecode = previous.decodeStop
			}
		}
		manager.mu.Unlock()
		if mixer == nil {
			fail(w, errors.New("inicie a pré-escuta primeiro"), 409)
			return
		}
	}
	// Abort an in-flight startup as soon as Stop or a newer Play arrives.
	// The on-air program has a separate manager and is never interrupted.
	manager.mu.Lock()
	if manager.request != ticket {
		manager.mu.Unlock()
		fail(w, errors.New("início cancelado pelo operador"), 409)
		return
	}
	cancel := make(chan struct{})
	manager.pending = cancel
	manager.mu.Unlock()
	next, err := startNativePreviewWithOptions(device, mixer, cancel, channel == "cue")
	if next != nil { next.decodeStop = stopDecode }
	manager.mu.Lock()
	if manager.request == ticket { manager.pending = nil }
	valid := manager.request == ticket
	manager.mu.Unlock()
	if err != nil {
		if !valid { fail(w, errors.New("início cancelado pelo operador"), 409); return }
		fail(w, err, 500)
		return
	}
	manager.mu.Lock()
	if manager.request != ticket {
		manager.mu.Unlock()
		next.close()
		fail(w, errors.New("início cancelado pelo operador"), 409)
		return
	}
	old := manager.current
	manager.current = next
	manager.lastErr = ""
	manager.mu.Unlock()
	transferred = true
	if old != nil {
		old.close()
		if action != "switch" && old.decodeStop != nil { old.decodeStop() }
	}
	send(w, map[string]any{"ok": true, "device": device.name, "status": mixer.status(), "session": next.session})
}
