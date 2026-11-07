//go:build windows

package main

import (
	"errors"
	"net/http"
	"strings"
	"time"
)

// officialVoiceBackground resolves and decodes the bed outside the WASAPI
// callback. A missing bed must never prevent a spoken announcement from airing.
func (a *App) officialVoiceBackground(t Track) (*mediaTrack, float64) {
	if (t.Kind != "voice" && t.Kind != "news") || t.BedID == "none" { return nil, 0 }
	a.store.mu.Lock()
	st := &a.store.state
	s := st.Settings
	if t.Kind == "news" && !s.VoiceBedNews { a.store.mu.Unlock(); return nil, 0 }
	if !s.VoiceBedEnabled && t.BedID == "" { a.store.mu.Unlock(); return nil, 0 }
	bedID := t.BedID
	if bedID == "" { bedID = s.VoiceBedID }
	var bed Track
	if !strings.HasPrefix(bedID, folderPrefix) {
		for _, candidate := range st.Tracks {
			if candidate.Kind == "bed" && (bedID != "" && candidate.ID == bedID || bedID == "" && candidate.Artist == "TRILHAS_LOCUCAO") {
				bed = candidate
				break
			}
		}
	}
	level := 0.10 // Standalone TTS bed, independent of regular grade track volume.
	if s.VoiceBedVolume != nil { level = *s.VoiceBedVolume }
	a.store.mu.Unlock()

	if strings.HasPrefix(bedID, folderPrefix) {
		// The existing registered-folder selector keeps a non-repeating random
		// rotation and persists the last used file between announcements.
		if err := a.store.update(func(st *State) error {
			var selectionErr error
			bed, selectionErr = a.store.selectFolder(st, bedID, false, time.Now())
			return selectionErr
		}); err != nil { return nil, 0 }
	}
	if bed.ID == "" || bed.Path == "" { return nil, 0 }
	decoded, err := officialPCMCache.load(bed.Path)
	if err != nil { return nil, 0 }
	clipped, err := nativeProgramClip(bed, decoded)
	if err != nil { return nil, 0 }
	if level < 0 { level = 0 }
	if level > 1 { level = 1 }
	return clipped, level
}

// Main real-queue WASAPI output. Unlike the historical isolated rehearsal,
// this channel consumes atomic /api/take entries and drives the station's
// selected physical endpoint. The browser transport remains an operator-
// selectable fallback in Settings.
var nativeOfficialSystem nativePreviewManager
var nativeOfficialRecovery nativeProgramRecovery

func officialAudioRunning() bool {
	mgr := &nativeOfficialSystem
	mgr.mu.Lock()
	defer mgr.mu.Unlock()
	if mgr.current == nil {
		return false
	}
	select {
	case err := <-mgr.current.done:
		if err != nil {
			mgr.lastErr = err.Error()
		}
		mgr.current = nil
		return false
	default:
		return true
	}
}

// Snapshot only: the continuity monitor never changes the audio transport.
func officialAudioSnapshot() (bool, nativeProgramProgress) {
	if !officialAudioRunning() {
		return false, nativeProgramProgress{}
	}
	mgr := &nativeOfficialSystem
	mgr.mu.Lock()
	current := mgr.current
	mgr.mu.Unlock()
	if current == nil {
		return false, nativeProgramProgress{}
	}
	return true, current.mixer.programProgress()
}

// Protected by nativeOfficialSystem.opMu. The only queued official track is
// recoverable until its PCM starts mixing into the physical output.
var nativeOfficialReserved *struct {
	item    nativeTakenTrack
	session string
}

func (a *App) nativeProgramHandler(w http.ResponseWriter, r *http.Request) {
	mgr := &nativeOfficialSystem
	if r.Method == http.MethodGet {
		if r.URL.Query().Get("levels") == "1" {
			// O VU consulta apenas a amplitude do ultimo bloco PCM. A leitura
			// nao deve esperar enumeracao de placas, recuperacao da grade ou
			// uma operacao de PLAY que esteja preparando o dispositivo.
			mgr.mu.Lock()
			p := mgr.current
			mgr.mu.Unlock()
			left, right := float64(0), float64(0)
			sourceLeft, sourceRight := float64(0), float64(0)
			if p != nil {
				left, right = p.mixer.levels()
				sourceLeft, sourceRight = p.mixer.sourceLevels()
			}
			send(w, map[string]any{"playing": p != nil, "rmsLeft": left, "rmsRight": right, "sourceRmsLeft": sourceLeft, "sourceRmsRight": sourceRight})
			return
		}
		mgr.opMu.Lock()
		defer mgr.opMu.Unlock()
		list := make([]map[string]any, 0)
		if r.URL.Query().Get("status") != "1" {
			devices, err := enumerateDevices()
			if err != nil {
				fail(w, err, 500)
				return
			}
			for i, d := range devices {
				list = append(list, map[string]any{"index": i + 1, "id": d.id, "name": d.name, "default": d.isDefault})
			}
		}
		mgr.mu.Lock()
		p := mgr.current
		if p != nil {
			select {
			case e := <-p.done:
				if e != nil {
					mgr.lastErr = e.Error()
				}
				mgr.current = nil
				p = nil
			default:
			}
		}
		session, device := "", ""
		progress := nativeProgramProgress{}
		if p != nil {
			session, device = p.session, p.device.name
			progress = p.mixer.programProgress()
		}
		lastErr := mgr.lastErr
		mgr.mu.Unlock()
		send(w, map[string]any{"supported": true, "mode": "official", "playing": p != nil, "device": device, "devices": list, "session": session, "lastError": lastErr, "currentEntry": progress.CurrentEntry, "nextEntry": progress.NextEntry, "looping": progress.Looping, "trackName": progress.TrackName, "elapsedSec": progress.ElapsedSec, "durationSec": progress.DurationSec, "remainingSec": progress.RemainingSec, "paused": progress.Paused, "queuedCount": progress.Queued, "transitions": progress.Transitions, "rmsLeft": progress.RMSLeft, "rmsRight": progress.RMSRight, "sourceRmsLeft": progress.SourceRMSLeft, "sourceRmsRight": progress.SourceRMSRight, "segueLeadSec": progress.SegueLeadSec, "active": nativeOfficialRecovery.lookup(session, progress.CurrentEntry), "pending": nativeOfficialRecovery.lookup(session, progress.NextEntry)})
		return
	}
	if !a.requireLease(w, r) {
		return
	}
	var q struct {
		Action      string  `json:"action"`
		EntryID     string  `json:"entryId"`
		TrackID     string  `json:"trackId"`
		Session     string  `json:"session"`
		DeviceID    string  `json:"deviceId"`
		Volume      int     `json:"volume"`
		FadeSec     float64 `json:"fadeSec"`
		PositionSec float64 `json:"positionSec"`
	}
	if !decode(w, r, &q) {
		return
	}
	action := strings.ToLower(strings.TrimSpace(q.Action))
	if action == "warmup" {
		// Only a track actually selected by a real upcoming queue entry can
		// be prefetched. Never accept a browser-supplied filesystem path.
		a.store.mu.Lock()
		var track Track
		found := false
		for _, entry := range a.store.state.Queue {
			if entry.ID == q.EntryID && (entry.TrackID == q.TrackID || entry.SelectedTrackID == q.TrackID) {
				track, found = a.store.trackLocked(q.TrackID)
				break
			}
		}
		a.store.mu.Unlock()
		if !found || track.Path == "" {
			fail(w, errors.New("áudio antecipado não está mais na fila"), 409)
			return
		}
		if _, err := officialPCMCache.load(track.Path); err != nil {
			fail(w, err, 400)
			return
		}
		send(w, map[string]any{"ok": true, "prepared": true, "entryId": q.EntryID})
		return
	}
	mgr.opMu.Lock()
	defer mgr.opMu.Unlock()
	mgr.mu.Lock()
	current := mgr.current
	mgr.mu.Unlock()
	if q.Session != "" && (current == nil || current.session != q.Session) {
		fail(w, errors.New("a sessão WASAPI oficial mudou; atualize o controle"), 409)
		return
	}
	switch action {
	case "unqueue":
		if current == nil || nativeOfficialReserved == nil || nativeOfficialReserved.session != current.session || nativeOfficialReserved.item.entry.ID != q.EntryID {
			fail(w, errors.New("a vinheta preparada mudou; selecione novamente"), 409)
			return
		}
		reserved := nativeOfficialReserved.item
		if err := current.mixer.cancelAuto(q.EntryID); err != nil {
			fail(w, err, 409)
			return
		}
		if err := a.store.update(func(st *State) error {
			if st.PauseHold {
				return errors.New("a grade entrou em pausa")
			}
			for _, en := range st.Queue {
				if en.ID == reserved.entry.ID {
					return errors.New("o áudio já voltou à grade")
				}
			}
			st.Queue = append([]Entry{reserved.entry}, st.Queue...)
			return nil
		}); err != nil {
			fail(w, err, 409)
			return
		}
		nativeOfficialReserved = nil
		send(w, map[string]any{"ok": true, "restored": true, "entryId": reserved.entry.ID})
		return
	case "restore":
		// TAKE already consumed the entry, but the physical output refused
		// it. Return it to the playlist before the operator tries again.
		item, err := getNativeTake(q.EntryID, q.TrackID)
		if err != nil {
			fail(w, err, 409)
			return
		}
		err = a.store.update(func(st *State) error {
			for _, existing := range st.Queue {
				if existing.ID == item.entry.ID {
					return errors.New("o item já está na fila")
				}
			}
			if st.PauseHold {
				return errors.New("grade em pausa; restauração manual necessária")
			}
			st.Queue = append([]Entry{item.entry}, st.Queue...)
			return nil
		})
		if err != nil {
			fail(w, err, 409)
			return
		}
		consumeNativeTake(q.EntryID)
		send(w, map[string]any{"ok": true, "restored": true})
		return
	case "stop":
		a.disarmQtContinuity()
		nativeOfficialReserved = nil
		nativeOfficialRecovery.reset("")
		mgr.mu.Lock()
		mgr.current = nil
		mgr.lastErr = ""
		mgr.mu.Unlock()
		if current != nil {
			current.close()
		}
		send(w, map[string]any{"ok": true})
		return
	case "pause", "resume", "volume", "skip", "seek":
		if current == nil {
			fail(w, errors.New("não há programa WASAPI ativo"), 409)
			return
		}
		if action == "seek" {
			if q.Session == "" {
				fail(w, errors.New("sessão WASAPI obrigatória para avançar o áudio"), 409)
				return
			}
			position, err := current.mixer.seekProgram(q.EntryID, q.PositionSec)
			if err != nil {
				fail(w, err, 409)
				return
			}
			send(w, map[string]any{"ok": true, "session": current.session, "entryId": q.EntryID, "elapsedSec": position})
			return
		} else if action == "skip" {
			if err := current.mixer.skipToQueued(); err != nil {
				fail(w, err, 409)
				return
			}
			// A reserva passou a ser o audio em execucao. Liberar a marca
			// evita que a proxima vinheta encontre um slot antigo ocupado.
			progress := current.mixer.programProgress()
			if nativeOfficialReserved != nil && nativeOfficialReserved.session == current.session && nativeOfficialReserved.item.entry.ID == progress.CurrentEntry {
				nativeOfficialReserved = nil
			}
		} else if action == "volume" {
			if q.Session != "" && q.Session != current.session {
				fail(w, errors.New("sessão WASAPI mudou; volume antigo ignorado"), 409)
				return
			}
			if q.Volume < 0 || q.Volume > 100 {
				fail(w, errors.New("volume entre 0 e 100"), 400)
				return
			}
			current.mixer.setVolume(q.Volume)
		} else {
			current.mixer.setPaused(action == "pause")
		}
		send(w, map[string]any{"ok": true, "session": current.session})
		return
	case "play", "queue", "enqueue":
		if q.FadeSec < 0 || q.FadeSec > 15 {
			fail(w, errors.New("crossfade entre 0 e 15 segundos"), 400)
			return
		}
		item, err := getNativeTake(q.EntryID, q.TrackID)
		if err != nil {
			fail(w, err, 409)
			return
		}
		if item.track.Kind == "reading" || item.track.Path == "" {
			fail(w, errors.New("comando de texto não pode ser enviado ao WASAPI"), 400)
			return
		}
		decoded, err := officialPCMCache.load(item.track.Path)
		if err != nil {
			fail(w, err, 400)
			return
		}
		decoded, err = nativeProgramClip(item.track, decoded)
		if err != nil {
			fail(w, err, 400)
			return
		}
		decoded.token = item.entry.ID
		decoded.voiceBed, decoded.voiceBedGain = a.officialVoiceBackground(item.track)
		if action == "queue" || action == "enqueue" {
			if current == nil {
				fail(w, errors.New("inicie primeiro a saída WASAPI oficial"), 409)
				return
			}
			if action == "queue" {
				err = current.mixer.queue(decoded, q.FadeSec)
			} else {
				err = current.mixer.enqueueAuto(decoded, q.FadeSec)
			}
			if err != nil {
				fail(w, err, 409)
				return
			}
			consumeNativeTake(q.EntryID)
			nativeOfficialRecovery.remember(current.session, item)
			if action == "enqueue" {
				nativeOfficialReserved = &struct {
					item    nativeTakenTrack
					session string
				}{item: item, session: current.session}
			}
			send(w, map[string]any{"ok": true, "queued": true, "session": current.session})
			return
		}
		if q.DeviceID == "" {
			fail(w, errors.New("escolha uma saída física para o PLAY WASAPI"), 400)
			return
		}
		devices, err := enumerateDevices()
		if err != nil {
			fail(w, err, 500)
			return
		}
		var device soundDevice
		for _, d := range devices {
			if d.id == q.DeviceID {
				device = d
				break
			}
		}
		if device.id == "" {
			fail(w, errors.New("placa WASAPI desconectada; escolha outra saída"), 409)
			return
		}
		volume := q.Volume
		if volume < 0 || volume > 100 {
			fail(w, errors.New("volume entre 0 e 100"), 400)
			return
		}
		mixer := newMediaMixer(decoded, decoded.fadeInSec, float64(volume)/100)
		// A GRADE pode iniciar por música e só depois chegar à trilha. O
		// mixer precisa reconhecer todos os beds durante a mesma sessão.
		mixer.officialBedLoops = true
		if item.track.Kind == "bed" {
			mixer.enableLoop(decoded, decoded, 0.1)
		}
		next, err := startNativePreview(device, mixer)
		if err != nil {
			fail(w, err, 500)
			return
		}
		// The next explicit PLAY always replaces the previous Qt automation
		// session; a new Qt session must be armed again after success.
		a.disarmQtContinuity()
		mgr.mu.Lock()
		old := mgr.current
		mgr.current = next
		mgr.lastErr = ""
		mgr.mu.Unlock()
		nativeOfficialReserved = nil
		nativeOfficialRecovery.reset(next.session)
		nativeOfficialRecovery.remember(next.session, item)
		if old != nil {
			old.close()
		}
		consumeNativeTake(q.EntryID)
		send(w, map[string]any{"ok": true, "session": next.session, "device": next.device.name})
		return
	default:
		fail(w, errors.New("ação desconhecida no WASAPI oficial"), 400)
	}
}
