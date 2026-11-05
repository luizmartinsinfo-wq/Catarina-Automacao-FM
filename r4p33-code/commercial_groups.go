package main

import (
	"errors"
	"fmt"
	"net/http"
	"os"
	"regexp"
	"strings"
	"time"
)

const commercialGroupPrefix = "@COMGRUPO:"

var commercialGroupCodePattern = regexp.MustCompile(`^C[0-9]{3}$`)

// A commercial MAPA code identifies a campaign's rotation, not an individual MP3.
// Existing independent Cxxx files continue working until a group is registered.
type CommercialGroup struct {
	ID      string                `json:"id"`
	Code    string                `json:"code"`
	Name    string                `json:"name"`
	From    string                `json:"from,omitempty"`
	Until   string                `json:"until,omitempty"`
	Enabled bool                  `json:"enabled"`
	Items   []CommercialGroupItem `json:"items"`
}

type CommercialGroupItem struct {
	ID          string `json:"id"`
	TrackID     string `json:"trackId,omitempty"`
	ReadingCode string `json:"readingCode,omitempty"`
	From        string `json:"from,omitempty"`
	Until       string `json:"until,omitempty"`
	Enabled     bool   `json:"enabled"`
}

func commercialGroupTrack(group CommercialGroup) Track {
	return Track{ID: commercialGroupPrefix + group.ID, Code: group.Code, Title: "COMERCIAL · " + group.Name, Kind: "commercial"}
}

func commercialGroupIndex(st *State, ref string) int {
	for i, g := range st.CommercialGroups {
		if commercialGroupPrefix+g.ID == ref {
			return i
		}
	}
	return -1
}

func groupDateValid(from, until string) error {
	for _, v := range []string{from, until} {
		if v == "" {
			continue
		}
		if date, err := time.Parse("2006-01-02", v); err != nil || date.Format("2006-01-02") != v {
			return errors.New("validade: use data no formato AAAA-MM-DD")
		}
	}
	if from != "" && until != "" && from > until {
		return errors.New("a validade final não pode anteceder a inicial")
	}
	return nil
}

func groupActive(enabled bool, from, until, day string) bool {
	return enabled && (from == "" || day >= from) && (until == "" || day <= until)
}

func validCommercialGroups(st *State) error {
	ids, codes := map[string]bool{}, map[string]bool{}
	for _, group := range st.CommercialGroups {
		if group.ID == "" || ids[group.ID] || !commercialGroupCodePattern.MatchString(group.Code) || codes[group.Code] || strings.TrimSpace(group.Name) == "" || len(group.Name) > 150 || len(group.Items) > 500 {
			return fmt.Errorf("grupo comercial inválido ou repetido: %s", group.Code)
		}
		if err := groupDateValid(group.From, group.Until); err != nil {
			return err
		}
		ids[group.ID], codes[group.Code] = true, true
		for _, reading := range st.Readings {
			if reading.Code == group.Code {
				return fmt.Errorf("código %s já usado por leitura TXT", group.Code)
			}
		}
		for _, folder := range st.AudioFolders {
			if folder.Code == group.Code {
				return fmt.Errorf("código %s já usado por pasta", group.Code)
			}
		}
		for _, cmd := range st.SpeechCommands {
			if cmd.Code == group.Code {
				return fmt.Errorf("código %s já usado por comando", group.Code)
			}
		}
		items := map[string]bool{}
		for _, item := range group.Items {
			if item.ID == "" || items[item.ID] || (item.TrackID == "") == (item.ReadingCode == "") {
				return fmt.Errorf("item comercial inválido no grupo %s", group.Code)
			}
			items[item.ID] = true
			if err := groupDateValid(item.From, item.Until); err != nil {
				return err
			}
			if item.TrackID != "" {
				found := false
				for _, t := range st.Tracks {
					if t.ID == item.TrackID && t.Kind == "commercial" {
						found = true
					}
				}
				if !found {
					return fmt.Errorf("áudio comercial não encontrado no grupo %s", group.Code)
				}
			} else {
				found := false
				for _, reading := range st.Readings {
					if reading.Code == item.ReadingCode {
						found = true
					}
				}
				if !found {
					return fmt.Errorf("leitura TXT não cadastrada: %s", item.ReadingCode)
				}
			}
		}
	}
	return nil
}

func commercialGroupChoices(st *State, ref, day string) []string {
	i := commercialGroupIndex(st, ref)
	if i < 0 {
		return nil
	}
	g := st.CommercialGroups[i]
	if !groupActive(g.Enabled, g.From, g.Until, day) {
		return nil
	}
	choices := []string{}
	for _, item := range g.Items {
		if !groupActive(item.Enabled, item.From, item.Until, day) {
			continue
		}
		if item.ReadingCode != "" {
			choices = append(choices, readingPrefix+item.ReadingCode)
			continue
		}
		for _, t := range st.Tracks {
			if t.ID == item.TrackID {
				if info, err := os.Stat(t.Path); err == nil && info.Mode().IsRegular() {
					choices = append(choices, t.ID)
				}
				break
			}
		}
	}
	return choices
}

func commercialGroupItemActive(st *State, groupRef, selected, day string) bool {
	for _, choice := range commercialGroupChoices(st, groupRef, day) {
		if choice == selected {
			return true
		}
	}
	return false
}

func (a *App) commercialGroup(w http.ResponseWriter, r *http.Request) {
	var q struct {
		Group  CommercialGroup `json:"group"`
		Remove bool            `json:"remove"`
	}
	if !decode(w, r, &q) {
		return
	}
	g := q.Group
	g.Code = normalizedCode(g.Code)
	g.Name = strings.TrimSpace(g.Name)
	for i := range g.Items {
		g.Items[i].ReadingCode = normalizedCode(g.Items[i].ReadingCode)
		if g.Items[i].ID == "" {
			g.Items[i].ID = uid()
		}
	}
	err := a.store.update(func(st *State) error {
		index := -1
		for i, previous := range st.CommercialGroups {
			if previous.ID == g.ID {
				index = i
				break
			}
		}
		if g.ID != "" && index < 0 {
			return errors.New("grupo comercial não encontrado")
		}
		if q.Remove {
			if index < 0 {
				return errors.New("selecione o grupo comercial")
			}
			for _, campaign := range st.Campaigns {
				if campaign.TrackID == commercialGroupPrefix+g.ID {
					return errors.New("grupo usado nas inserções; retire primeiro os horários cadastrados")
				}
			}
			for _, schedule := range st.Schedules {
				for _, ref := range schedule.TrackIDs {
					if ref == commercialGroupPrefix+g.ID {
						return errors.New("grupo usado em bloco agendado; retire primeiro essa referência")
					}
				}
			}
			for _, entry := range st.Queue {
				if entry.TrackID == commercialGroupPrefix+g.ID {
					return errors.New("grupo presente na fila; retire as entradas antes de excluir")
				}
			}
			st.CommercialGroups = append(st.CommercialGroups[:index], st.CommercialGroups[index+1:]...)
			return nil
		}
		if index >= 0 {
			st.CommercialGroups[index] = g
		} else {
			if len(st.CommercialGroups) >= 1000 {
				return errors.New("limite de 1.000 grupos comerciais")
			}
			g.ID = uid()
			st.CommercialGroups = append(st.CommercialGroups, g)
		}
		return validCommercialGroups(st)
	})
	if err != nil {
		fail(w, err, 400)
		return
	}
	send(w, g)
}
