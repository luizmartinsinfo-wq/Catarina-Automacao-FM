package main

import (
	"crypto/sha256"
	"encoding/json"
	"strings"
	"time"
)

// Fingerprint the clock inputs. A schedule, campaign, TXT source or override
// changed after the background scan invalidates an experimental queue take.
func schedulerFingerprint(st *State) string {
	payload, _ := json.Marshal(struct {
		GradeEnabled bool
		GradePath    string
		MapEnabled   bool
		MapPath      string
		Schedules    []Schedule
		Campaigns    []CommercialCampaign
		Overrides    map[string]string
		Runs         map[string]bool
	}{st.Settings.TextPlanEnabled, st.Settings.TextPlanPath,
		st.Settings.MapPlanEnabled, st.Settings.MapPlanPath,
		st.Schedules, st.Campaigns, st.PlanOverrides, st.Runs})
	hash := sha256.Sum256(payload)
	return string(hash[:])
}

// Laboratory only. Scheduled items may be queued AFTER their clock time
// and only when the refreshed server forecast shows no intervening slot.
// This never runs outside the explicit experimental startup flag.
func shouldExperimentallyEnqueue(health automationHealthResult, state *State) bool {
	return shouldExperimentallyEnqueueAt(health, state, time.Now())
}

func shouldExperimentallyEnqueueAt(health automationHealthResult, state *State, now time.Time) bool {
	if health.Mode != "sem_proximo_preparado" {
		return false
	}
	return safeAutomaticDirectTransition(health, state, now)
}

// Qt can reserve earlier, including short jingles and already-selected folder
// codes. The detached 1J window stays exactly as conservative as before.
func shouldQtEnqueueAt(health automationHealthResult, state *State, now time.Time) bool {
	if health.Mode != "interface_ativa" && health.Mode != "relogio_independente" &&
		health.Mode != "sem_proximo_preparado" {
		return false
	}
	return safeAutomaticCandidate(health, state, now, 0.75, 45, true)
}

func safeAutomaticDirectTransition(health automationHealthResult, state *State, now time.Time) bool {
	return safeAutomaticCandidate(health, state, now, 10, 30, false)
}

func safeAutomaticCandidate(health automationHealthResult, state *State, now time.Time,
	minRemaining, maxRemaining float64, allowSelectedFolder bool) bool {
	if len(state.Queue) == 0 {
		return false
	}
	head := state.Queue[0]
	eligible := health.NextCandidate.Status == "arquivo_direto"
	if allowSelectedFolder && health.NextCandidate.Status == "requer_resolucao_do_motor" &&
		strings.HasPrefix(head.TrackID, folderPrefix) && head.SelectedTrackID != "" {
		eligible = true
	}
	if allowSelectedFolder && health.NextCandidate.Status == "requer_resolucao_do_motor" &&
		(strings.HasPrefix(head.TrackID, speechPrefix) || strings.HasPrefix(head.TrackID, smartPrefix)) && head.Speech != nil {
		eligible = true
	}
	if allowSelectedFolder && health.NextCandidate.Status == "requer_resolucao_do_motor" &&
		head.TrackID == "@HC" && head.SelectedTrackID == "" {
		eligible = true
	}
	if !health.AudioPlaying || health.AudioPaused || health.Looping ||
		health.PreparedEntry != "" || health.CurrentEntry == "" ||
		!eligible ||
		health.NextCandidate.EntryID == "" ||
		health.RemainingSec < minRemaining || health.RemainingSec > maxRemaining ||
		state.PauseHold || health.UpcomingClock != nil ||
		health.schedulerFingerprint != schedulerFingerprint(state) ||
		head.ID != health.NextCandidate.EntryID {
		return false
	}
	if head.BlockID != "" && state.PlanOverrides[head.BlockID] != "" {
		return false
	}
	if head.ScheduledAt != "" {
		at, err := time.Parse(time.RFC3339, head.ScheduledAt)
		if err != nil || at.After(now) {
			return false
		}
		if head.BlockKind != "commercial" {
			for _, other := range state.Queue[1:] {
				if other.ScheduledAt == head.ScheduledAt && other.BlockKind == "commercial" {
					return false // MAPA may not be passed by music at the same minute.
				}
			}
		}
	}
	return true
}

func (a *App) canExperimentallyEnqueue(health automationHealthResult) bool {
	if !a.experimentalDetachedEnqueue {
		return false
	}
	a.store.mu.Lock()
	defer a.store.mu.Unlock()
	return shouldExperimentallyEnqueue(health, &a.store.state)
}
