package main

import (
	"errors"
	"fmt"
	"net/http"
	"sort"
	"strings"
	"time"
)

type CommercialCampaign struct {
	ID        string   `json:"id"`
	Name      string   `json:"name"`
	TrackID   string   `json:"trackId"`
	Times     []string `json:"times"`
	Days      []int    `json:"days"`
	From      string   `json:"from"`
	Until     string   `json:"until"`
	Enabled   bool     `json:"enabled"`
	HardStart bool     `json:"hardStart"`
}

func campaignSchedules(st *State) []Schedule {
	// Once the external Catarina MAPA feed is enabled, old distributed
	// campaigns remain saved but must never create duplicate ad slots.
	if st.Settings.MapPlanEnabled {
		return nil
	}
	out := []Schedule{}
	for _, c := range st.Campaigns {
		for _, at := range c.Times {
			out = append(out, Schedule{ID: "ad-" + c.ID + "-" + strings.ReplaceAll(at, ":", ""), Name: "Comercial · " + c.Name, At: at, Days: c.Days, From: c.From, Until: c.Until, TrackIDs: []string{c.TrackID}, Enabled: c.Enabled, HardStart: c.HardStart})
		}
	}
	return out
}
func commercialCampaignTarget(st *State, id string) bool {
	if commercialGroupIndex(st, id) >= 0 {
		return true
	}
	for _, t := range st.Tracks {
		if t.ID == id && t.Kind == "commercial" {
			return true
		}
	}
	return false
}
func distributedTimes(count int, from, until string) ([]string, error) {
	parse := func(at string) (int, error) {
		if len(at) != 5 || at[2] != ':' {
			return 0, errors.New("informe horários HH:MM")
		}
		var h, m int
		if _, e := fmt.Sscanf(at, "%d:%d", &h, &m); e != nil || h < 0 || h > 23 || m < 0 || m > 59 {
			return 0, errors.New("horário inválido")
		}
		if fmt.Sprintf("%02d:%02d", h, m) != at {
			return 0, errors.New("use HH:MM")
		}
		return h*60 + m, nil
	}
	first, e := parse(from)
	if e != nil {
		return nil, e
	}
	last, e := parse(until)
	if e != nil {
		return nil, e
	}
	if count < 1 || count > 48 || last < first || (count > 1 && last-first < count-1) {
		return nil, errors.New("escolha de 1 a 48 inserções e um intervalo com minutos suficientes, no mesmo dia")
	}
	times := []string{}
	for i := 0; i < count; i++ {
		n := first
		if count > 1 {
			n += ((last-first)*i + (count-1)/2) / (count - 1)
		}
		times = append(times, fmt.Sprintf("%02d:%02d", n/60, n%60))
	}
	return times, nil
}
func validateCampaign(c CommercialCampaign) error {
	if c.Name == "" || len(c.Name) > 150 || len(c.Times) < 1 || len(c.Times) > 48 {
		return errors.New("informe um nome e de 1 a 48 horários por dia")
	}
	seen := map[string]bool{}
	for _, at := range c.Times {
		if seen[at] {
			return errors.New("um horário aparece mais de uma vez")
		}
		seen[at] = true
		if e := validateSchedule(Schedule{Name: c.Name, At: at, Days: c.Days, From: c.From, Until: c.Until, TrackIDs: []string{c.TrackID}}); e != nil {
			return e
		}
	}
	return nil
}
func (a *App) campaign(w http.ResponseWriter, r *http.Request) {
	var q struct {
		Campaign CommercialCampaign `json:"campaign"`
		Remove   bool               `json:"remove"`
		Mode     string             `json:"mode"`
		Count    int                `json:"count"`
		Start    string             `json:"start"`
		End      string             `json:"end"`
		Preview  bool               `json:"preview"`
	}
	if !decode(w, r, &q) {
		return
	}
	c := q.Campaign
	c.Name = strings.TrimSpace(c.Name)
	if !q.Remove {
		if q.Mode == "automatic" {
			times, e := distributedTimes(q.Count, q.Start, q.End)
			if e != nil {
				fail(w, e, 400)
				return
			}
			c.Times = times
		} else if q.Mode != "manual" && q.Mode != "" {
			fail(w, errors.New("modo de distribuição inválido"), 400)
			return
		}
		for i, at := range c.Times {
			v, e := time.Parse("15:04", strings.TrimSpace(at))
			if e != nil {
				fail(w, errors.New("horário inválido: use HH:MM"), 400)
				return
			}
			c.Times[i] = v.Format("15:04")
		}
		sort.Strings(c.Times)
		if e := validateCampaign(c); e != nil {
			fail(w, e, 400)
			return
		}
	}
	if q.Preview {
		a.store.mu.Lock()
		found := commercialCampaignTarget(&a.store.state, c.TrackID)
		a.store.mu.Unlock()
		if !found {
			fail(w, errors.New("escolha um áudio cadastrado como Comercial"), 400)
			return
		}
		send(w, c)
		return
	}
	e := a.store.update(func(st *State) error {
		index := -1
		for i, old := range st.Campaigns {
			if old.ID == c.ID {
				index = i
				break
			}
		}
		if c.ID != "" && index < 0 {
			return errors.New("programação comercial não encontrada")
		}
		if q.Remove {
			if index < 0 {
				return errors.New("selecione a programação comercial")
			}
			st.Campaigns = append(st.Campaigns[:index], st.Campaigns[index+1:]...)
			return nil
		}
		found := commercialCampaignTarget(st, c.TrackID)
		if !found {
			return errors.New("escolha um áudio cadastrado como Comercial")
		}
		if index >= 0 {
			st.Campaigns[index] = c
		} else {
			if len(st.Campaigns) >= 2000 {
				return errors.New("limite de 2.000 programações comerciais")
			}
			c.ID = uid()
			st.Campaigns = append(st.Campaigns, c)
		}
		return nil
	})
	if e != nil {
		fail(w, e, 400)
		return
	}
	send(w, c)
}
