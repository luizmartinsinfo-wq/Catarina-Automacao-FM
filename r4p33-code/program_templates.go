package main

import (
	"errors"
	"fmt"
	"mime"
	"net/http"
	"strings"
	"time"
)

type ProgramTemplate struct {
	ID        string   `json:"id"`
	Name      string   `json:"name"`
	Notes     string   `json:"notes"`
	TrackIDs  []string `json:"trackIds"`
	UpdatedAt string   `json:"updatedAt"`
}

func templateIndex(st *State, id string) int {
	for i, p := range st.ProgramTemplates {
		if p.ID == id {
			return i
		}
	}
	return -1
}

func validateProgramTemplate(st *State, p ProgramTemplate) error {
	if strings.TrimSpace(p.Name) == "" || len(p.Name) > 140 || strings.ContainsAny(p.Name, "\r\n") || len(p.Notes) > 2000 || len(p.TrackIDs) < 1 || len(p.TrackIDs) > 2000 {
		return errors.New("informe nome de até 140 caracteres e de 1 a 2.000 itens no roteiro")
	}
	for _, id := range p.TrackIDs {
		if !entryExists(st, id) {
			return errors.New("o roteiro contém áudio, comando ou pasta ausente")
		}
	}
	return nil
}

func templateReference(st *State, id string) string {
	for _, p := range st.ProgramTemplates {
		for _, ref := range p.TrackIDs {
			if ref == id {
				return p.Name
			}
		}
	}
	return ""
}

func (a *App) programTemplate(w http.ResponseWriter, r *http.Request) {
	var q struct {
		QueueInsertion
		Action    string          `json:"action"`
		Template  ProgramTemplate `json:"template"`
		ID        string          `json:"id"`
		Replace   bool            `json:"replace"`
		Date      string          `json:"date"`
		At        string          `json:"at"`
		HardStart bool            `json:"hardStart"`
	}
	if !decode(w, r, &q) {
		return
	}
	var result ProgramTemplate
	var scheduleID string
	var inserted []Entry
	err := a.store.update(func(st *State) error {
		if q.Action == "save" {
			p := q.Template
			p.Name, p.Notes = strings.TrimSpace(p.Name), strings.TrimSpace(p.Notes)
			if err := validateProgramTemplate(st, p); err != nil {
				return err
			}
			for _, other := range st.ProgramTemplates {
				if other.ID != p.ID && strings.EqualFold(other.Name, p.Name) {
					return errors.New("já existe um roteiro com esse nome; altere o nome ou edite o existente")
				}
			}
			p.TrackIDs = append([]string{}, p.TrackIDs...)
			p.UpdatedAt = time.Now().Format(time.RFC3339)
			if p.ID == "" {
				if len(st.ProgramTemplates) >= 200 {
					return errors.New("limite de 200 roteiros salvos")
				}
				p.ID = uid()
				st.ProgramTemplates = append(st.ProgramTemplates, p)
			} else {
				i := templateIndex(st, p.ID)
				if i < 0 {
					return errors.New("roteiro não encontrado")
				}
				st.ProgramTemplates[i] = p
			}
			result = p
			return nil
		}
		i := templateIndex(st, q.ID)
		if i < 0 {
			return errors.New("roteiro não encontrado")
		}
		p := st.ProgramTemplates[i]
		result = p
		switch q.Action {
		case "delete":
			st.ProgramTemplates = append(st.ProgramTemplates[:i], st.ProgramTemplates[i+1:]...)
		case "load":
			if err := validateProgramTemplate(st, p); err != nil {
				return err
			}
			entries := make([]Entry, 0, len(p.TrackIDs))
			block := "roteiro-" + uid()
			for _, id := range p.TrackIDs {
				entries = append(entries, Entry{ID: uid(), TrackID: id, Source: "Roteiro · " + p.Name, BlockID: block, BlockName: p.Name, BlockKind: referenceBlockKind(st, p.TrackIDs)})
			}
			if q.Replace {
				st.Queue = entries
			} else {
				position, e := insertionPosition(st, q.QueueInsertion)
				if e != nil {
					return e
				}
				insertWithBlockContext(st, position, entries, q.QueueInsertion)
			}
			inserted = entries
		case "schedule":
			if err := validateProgramTemplate(st, p); err != nil {
				return err
			}
			date, err := time.ParseInLocation("2006-01-02", q.Date, time.Local)
			if err != nil || date.Format("2006-01-02") != q.Date || q.Date < time.Now().Format("2006-01-02") {
				return errors.New("escolha uma data de hoje em diante")
			}
			if q.Date == time.Now().Format("2006-01-02") && q.At <= time.Now().Format("15:04") {
				return errors.New("escolha um horário futuro; para agora, use Adicionar à fila")
			}
			sc := Schedule{ID: "roteiro-" + uid(), Name: p.Name, At: q.At, Days: []int{int(date.Weekday())}, From: q.Date, Until: q.Date, Enabled: true, HardStart: q.HardStart, TrackIDs: append([]string{}, p.TrackIDs...)}
			if err := validateSchedule(sc); err != nil {
				return err
			}
			st.Schedules = append(st.Schedules, sc)
			scheduleID = sc.ID
		default:
			return errors.New("ação de roteiro inválida")
		}
		return nil
	})
	if err != nil {
		fail(w, err, 400)
		return
	}
	send(w, map[string]any{"template": result, "scheduleId": scheduleID, "entries": inserted})
}

func (a *App) exportProgramTemplate(w http.ResponseWriter, r *http.Request) {
	a.store.mu.Lock()
	defer a.store.mu.Unlock()
	st := &a.store.state
	i := templateIndex(st, r.PathValue("id"))
	if i < 0 {
		fail(w, errors.New("roteiro não encontrado"), 404)
		return
	}
	p := st.ProgramTemplates[i]
	at := r.URL.Query().Get("at")
	if at == "" {
		at = "08:00"
	}
	sample := Schedule{Name: p.Name, At: at, Days: []int{0}, TrackIDs: p.TrackIDs}
	if err := validateSchedule(sample); err != nil {
		fail(w, err, 400)
		return
	}
	codes := make([]string, 0, len(p.TrackIDs))
	for _, id := range p.TrackIDs {
		code := ""
		if index := folderIndex(st, id); strings.HasPrefix(id, folderPrefix) && index >= 0 {
			code = st.AudioFolders[index].Code
		} else if index := speechIndex(st, id); strings.HasPrefix(id, speechPrefix) && index >= 0 {
			code = st.SpeechCommands[index].Code
		} else if strings.HasPrefix(id, smartPrefix) {
			if script, ok := findSmartScript(st, strings.TrimPrefix(id, smartPrefix)); ok {
				code = script.Code
			}
		} else if isCommand(id) {
			code = virtualTrack(id).Code
		} else if t, ok := a.store.trackLocked(id); ok {
			code = t.Code
		}
		if code == "" {
			fail(w, errors.New("item do roteiro ausente; revise antes de exportar"), 400)
			return
		}
		codes = append(codes, code)
	}
	w.Header().Set("Content-Type", "text/plain; charset=utf-8")
	w.Header().Set("Content-Disposition", mime.FormatMediaType("attachment", map[string]string{"filename": "Roteiro-" + speechFileLabel(p.Name, 90) + ".txt"}))
	fmt.Fprintf(w, "# Roteiro: %s\r\n# Horário editável para a GRADE ou MAPA TXT.\r\n%s %s\r\n", p.Name, at, strings.Join(codes, ", "))
}
