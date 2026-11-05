package main

import (
	"context"
	"log"
	"strings"
	"time"
)

// automationTickResult keeps the /api/tick contract unchanged while allowing
// the program clock to run without a browser window. The audio transport is
// deliberately not controlled by this worker.
type automationTickResult struct {
	Inserted         int            `json:"inserted"`
	ClockBlocks      int            `json:"clockBlocks"`
	ContinuousBlocks int            `json:"continuousBlocks"`
	Interrupt        bool           `json:"interrupt"`
	TextError        string         `json:"textError"`
	TextFile         string         `json:"textFile"`
	MapError         string         `json:"mapError"`
	MapFile          string         `json:"mapFile"`
	TXTWatch         TXTWatchResult `json:"txtWatch"`
	ReadingsChanged  bool           `json:"readingsChanged"`
}

// Read-only visibility for the next phase of server-side playout control.
// No queue entries are consumed and no transport commands are issued here.
type automationHealthResult struct {
	Mode           string             `json:"mode"`
	AudioPlaying   bool               `json:"audioPlaying"`
	AudioPaused    bool               `json:"audioPaused"`
	Looping        bool               `json:"looping"`
	CurrentEntry   string             `json:"currentEntry"`
	PreparedEntry  string             `json:"preparedEntry"`
	QueueLength    int                `json:"queueLength"`
	RemainingSec   float64            `json:"remainingSec"`
	LeaseAgeSec    float64            `json:"leaseAgeSec"`
	NeedsAttention bool               `json:"needsAttention"`
	QtContinuity   bool               `json:"qtContinuity"`
	QtNextReady    bool               `json:"qtNextReady"`
	QtHeldReading  bool               `json:"qtHeldReading"`
	NextCandidate  nextAudioCandidate `json:"nextCandidate"`
	UpcomingClock  *UpcomingBlock     `json:"upcomingClock,omitempty"`
	// Internal optimistic guard, deliberately omitted from HTTP diagnostics.
	schedulerFingerprint string
}

func classifyAutomationHealth(lastLease, now time.Time, playing bool, progress nativeProgramProgress, queueLength int) automationHealthResult {
	result := automationHealthResult{Mode: "sem_audio", AudioPlaying: playing, AudioPaused: progress.Paused, Looping: progress.Looping,
		CurrentEntry: progress.CurrentEntry, PreparedEntry: progress.NextEntry, QueueLength: queueLength, RemainingSec: progress.RemainingSec}
	if !lastLease.IsZero() {
		result.LeaseAgeSec = now.Sub(lastLease).Seconds()
		if result.LeaseAgeSec < 0 {
			result.LeaseAgeSec = 0
		}
	}
	if !playing {
		return result
	}
	if progress.Paused {
		result.Mode = "pausado"
		return result
	}
	if progress.Looping {
		result.Mode = "trilha_em_loop"
		return result
	}
	if !shouldRunDetachedClock(lastLease, now, playing) {
		result.Mode = "interface_ativa"
		return result
	}
	result.Mode = "relogio_independente"
	if progress.NextEntry == "" && queueLength > 0 {
		result.Mode = "sem_proximo_preparado"
		result.NeedsAttention = true
	}
	return result
}

func (a *App) automationHealth(now time.Time) automationHealthResult {
	playing, progress := officialAudioSnapshot()
	a.store.mu.Lock()
	lastLease := a.store.leaseAt
	queueLength := len(a.store.state.Queue)
	fingerprint := schedulerFingerprint(&a.store.state)
	a.store.mu.Unlock()
	result := classifyAutomationHealth(lastLease, now, playing, progress, queueLength)
	result.QtContinuity = a.qtContinuityEnabled()
	result.schedulerFingerprint = fingerprint
	result.NextCandidate = a.nextAudioCandidate()
	if a.nativeShell {
		a.store.mu.Lock()
		result.QtHeldReading = a.store.state.PauseHold && a.store.state.HoldEntry != nil &&
			strings.HasPrefix(a.store.state.HoldEntry.TrackID, readingPrefix)
		if len(a.store.state.Queue) > 0 && !a.store.state.PauseHold {
			_, result.QtNextReady = a.qtResolvedTrackAtLocked(a.store.state.Queue[0],
				qtProjectedPlayTime(now, result.RemainingSec))
		}
		a.store.mu.Unlock()
	}
	if result.AudioPlaying && !result.AudioPaused {
		result.UpcomingClock = a.imminentClock(now, result.RemainingSec)
	}
	if result.NeedsAttention && result.NextCandidate.Status == "comando_pausa" {
		// A queued pause is intentional; it is not an audio-continuity failure.
		result.Mode = "pausa_programada"
		result.NeedsAttention = false
	}
	return result
}

// runAutomationTick is the single implementation of the clock used by both
// the operator UI and the detached safeguard. It serializes all scans and
// scheduled insertions, so a returning browser cannot overlap a background
// clock cycle.
func (a *App) runAutomationTick(now time.Time) (automationTickResult, error) {
	a.automationTickMu.Lock()
	defer a.automationTickMu.Unlock()
	var result automationTickResult
	readingsChanged, err := a.store.syncReadings(now, false)
	if err != nil {
		return result, err
	}
	// LAB 2M: do not silently create audio registrations or generated codes
	// just because a file appears in a legacy automatic folder.
	watch, err := a.store.scanTXT(now, false)
	if err != nil {
		return result, err
	}
	if _, err = a.store.alignClockQueueIfIdle(now); err != nil {
		return result, err
	}
	clockBlocks, interrupt, err := a.store.dueAll(now)
	if err != nil {
		return result, err
	}
	continuousBlocks, err := a.store.feedTXT(now)
	if err != nil {
		return result, err
	}
	a.store.planMu.Lock()
	result.TextError = a.store.planStatus.Error
	result.TextFile = a.store.planStatus.File
	result.MapError = a.store.mapStatus.Error
	result.MapFile = a.store.mapStatus.File
	a.store.planMu.Unlock()
	result.Inserted = clockBlocks + continuousBlocks
	result.ClockBlocks = clockBlocks
	result.ContinuousBlocks = continuousBlocks
	result.Interrupt = interrupt
	result.TXTWatch = watch
	result.ReadingsChanged = readingsChanged
	return result, nil
}

// A lease is refreshed every three seconds by an active operator window.
// Wait beyond its twelve-second expiry before the background clock takes
// responsibility, and only while the native broadcast audio still runs.
func shouldRunDetachedClock(lastLease, now time.Time, nativePlaying bool) bool {
	return nativePlaying && !lastLease.IsZero() && now.Sub(lastLease) > 12*time.Second
}

func (a *App) runDetachedAutomationClock(stop <-chan struct{}) {
	clockCtx, cancelClock := context.WithCancel(context.Background())
	defer cancelClock()
	ticker := time.NewTicker(3 * time.Second)
	defer ticker.Stop()
	lastError := ""
	lastWarning := false
	lastWarmEntry := ""
	lastExperimentalEntry := ""
	lastQtWarmEntry := ""
	lastQtQueuedEntry := ""
	var qtSpeechWarm qtSpeechWarmWorker
	for {
		select {
		case <-stop:
			return
		case now := <-ticker.C:
			qtSession := a.qtContinuitySession()
			qtAllowed := qtSession != "" && a.qtContinuityAllows(qtSession)
			if a.experimentalDetachedEnqueue || a.nativeShell {
				if err := a.observeDetachedAudio(); err != nil {
					log.Printf("Auditoria experimental do motor Go: %v", err)
				}
			}
			health := a.automationHealth(now)
			if health.NeedsAttention && !lastWarning {
				log.Printf("Continuidade WASAPI: interface desconectada e proximo audio ainda nao reservado; requer supervisao")
			}
			lastWarning = health.NeedsAttention
			if !officialAudioRunning() {
				if qtSession != "" {
					a.disarmQtContinuity()
				}
				continue
			}
			a.store.mu.Lock()
			lastLease := a.store.leaseAt
			a.store.mu.Unlock()
			if !qtAllowed && !shouldRunDetachedClock(lastLease, now, true) {
				continue
			}
			result, err := a.runAutomationTick(now)
			if err != nil {
				if err.Error() != lastError {
					log.Printf("Relogio independente: %v", err)
					lastError = err.Error()
				}
				continue
			}
			lastError = ""
			if result.Inserted > 0 || result.Interrupt {
				log.Printf("Relogio independente: %d entradas preparadas; bloco prioritario=%t", result.Inserted, result.Interrupt)
			}
			// Decide only AFTER the TXT/MAPA clock has inserted due blocks.
			// This operation decodes PCM, but never consumes/reorders the queue.
			updated := a.automationHealth(time.Now())
			if qtAllowed {
				if updated.NextCandidate.Status == "comando_pausa" &&
					updated.RemainingSec <= 8 && updated.RemainingSec >= 0 {
					if err := a.holdQtGradeAtEnd(updated, qtSession, time.Now()); err != nil {
						log.Printf("PAUSA Qt aguardando condicoes seguras: %v", err)
					} else {
						log.Printf("PAUSA Qt aplicada na grade: proximo PLAY requer retomada do operador")
					}
					continue
				}
				if strings.HasPrefix(updated.NextCandidate.TrackID, readingPrefix) &&
					updated.RemainingSec <= 8 && updated.RemainingSec >= 0 {
					if err := a.holdQtReadingAtEnd(updated, qtSession, time.Now()); err != nil {
						log.Printf("Leitura Qt aguardando condicoes seguras: %v", err)
					} else {
						log.Printf("Leitura Qt retida na grade: locutor deve concluir texto para continuar")
					}
					continue
				}
				qtSpeechWarm.tick(clockCtx, a, updated, qtSession, time.Now())
				if shouldWarmQtNext(updated) && updated.NextCandidate.EntryID != lastQtWarmEntry {
					lastQtWarmEntry = updated.NextCandidate.EntryID
					if err := a.warmQtNext(updated, qtSession); err != nil {
						log.Printf("Pre-carga Qt: %s: %v", lastQtWarmEntry, err)
					}
				}
				if updated.NextCandidate.EntryID != lastQtQueuedEntry && a.canQtEnqueue(updated, qtSession, time.Now()) {
					lastQtQueuedEntry = updated.NextCandidate.EntryID
					if err := a.enqueueQtNext(updated, time.Now()); err != nil {
						log.Printf("Transicao Qt nao executada para %s: %v", lastQtQueuedEntry, err)
					} else {
						log.Printf("Transicao Qt: %s preparada no motor WASAPI", lastQtQueuedEntry)
					}
				}
				continue
			}
			if shouldWarmDetachedNext(updated) && updated.NextCandidate.EntryID != lastWarmEntry {
				lastWarmEntry = updated.NextCandidate.EntryID
				if err := a.warmDetachedNext(updated, time.Now()); err != nil {
					log.Printf("Continuidade WASAPI: nao foi possivel antecipar o audio %s: %v", lastWarmEntry, err)
				} else {
					log.Printf("Continuidade WASAPI: audio %s antecipado na memoria (sem TAKE/PLAY)", lastWarmEntry)
				}
			}
			if a.canExperimentallyEnqueue(updated) && updated.NextCandidate.EntryID != lastExperimentalEntry {
				lastExperimentalEntry = updated.NextCandidate.EntryID
				if err := a.enqueueDetachedNext(updated, time.Now()); err != nil {
					log.Printf("Transicao experimental desativada para a entrada %s: %v", lastExperimentalEntry, err)
				} else {
					log.Printf("Transicao experimental: entrada %s entregue ao WASAPI (modo laboratorio)", lastExperimentalEntry)
				}
			}
		}
	}
}
