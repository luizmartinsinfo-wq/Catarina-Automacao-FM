package main

import (
	"crypto/sha256"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"net/http"
	"strings"
	"time"
	"unicode/utf8"
)

const speechPrefix = "@TTS:"

type SpeechCommand struct {
	ID           string `json:"id"`
	Code         string `json:"code"`
	Name         string `json:"name"`
	Type         string `json:"type"`
	DeliveryMode string `json:"deliveryMode,omitempty"` // auto | manual | text
	Text         string `json:"text"`
	PresetID     string `json:"presetId"` // Empty follows the voice timetable.
	BedID        string `json:"bedId"`
	NewsMode     string `json:"newsMode"`
	NewsText     string `json:"newsText"`
	FeedURL      string `json:"feedUrl"`
	SourceName   string `json:"sourceName"`
	MaxAgeHours  int    `json:"maxAgeHours"`
}

func speechDeliveryMode(value string) string {
	if value == "manual" || value == "text" {
		return value
	}
	return "auto"
}

func speechModeForState(st *State, ref string) string {
	if strings.HasPrefix(ref, speechPrefix) {
		if i := speechIndex(st, ref); i >= 0 {
			return speechDeliveryMode(st.SpeechCommands[i].DeliveryMode)
		}
	}
	if strings.HasPrefix(ref, smartPrefix) {
		if s, ok := findSmartScript(st, strings.TrimPrefix(ref, smartPrefix)); ok {
			return speechDeliveryMode(s.DeliveryMode)
		}
	}
	return "auto"
}

type SpeechVoiceRule struct {
	ID       string `json:"id"`
	Name     string `json:"name"`
	From     string `json:"from"`
	Until    string `json:"until"`
	Days     []int  `json:"days"` // Day on which the window STARTS, including overnight windows.
	PresetID string `json:"presetId"`
}
type SpeechAutomation struct {
	DefaultPresetID string            `json:"defaultPresetId"`
	Rules           []SpeechVoiceRule `json:"rules"`
}
type PreparedSpeech struct {
	TrackID          string `json:"trackId"`
	ForTime          string `json:"forTime"`
	ValidUntil       string `json:"validUntil"`
	Signature        string `json:"signature"`
	ContextSignature string `json:"contextSignature,omitempty"`
	Text             string `json:"text"`
	Source           string `json:"source"`
}

func defaultSpeechCommands() []SpeechCommand {
	return []SpeechCommand{
		{ID: "hora", Code: "TTS_HORA", Name: "Hora certa · voz IA", Type: "hora", Text: "{{hora}}", MaxAgeHours: 24},
		{ID: "tempo", Code: "TTS_TEMPO", Name: "Tempo em São João do Sul", Type: "tempo", Text: "Em São João do Sul, {{temperatura}}, com {{condicao}}. A mínima prevista para hoje é {{minima}}, e a máxima é {{maxima}}.", MaxAgeHours: 24},
		{ID: "noticia", Code: "TTS_NOTICIA", Name: "Notícia · voz IA", Type: "noticia", Text: "{{noticia}}", NewsMode: "manual", MaxAgeHours: 24},
	}
}
func speechIndex(st *State, ref string) int {
	for i, c := range st.SpeechCommands {
		if speechPrefix+c.ID == ref {
			return i
		}
	}
	return -1
}
func speechTrack(c SpeechCommand) Track {
	kind := "voice"
	if c.Type == "noticia" {
		kind = "news"
	}
	if speechDeliveryMode(c.DeliveryMode) == "text" {
		kind = "reading"
	}
	return Track{ID: speechPrefix + c.ID, Code: c.Code, Title: c.Name, Kind: kind, Artist: "Comando · " + speechDeliveryMode(c.DeliveryMode), BedID: c.BedID}
}
func presetIn(st *State, id string) (TTSPreset, bool) {
	for _, p := range st.TTSPresets {
		if p.ID == id {
			return p, true
		}
	}
	return TTSPreset{}, false
}
func validateSpeechCommand(st *State, c SpeechCommand) error {
	if c.ID == "" || strings.ContainsAny(c.ID, "/:\\ \r\n") || len(c.ID) > 80 || strings.TrimSpace(c.Name) == "" || utf8.RuneCountInString(c.Name) > 120 || strings.ContainsAny(c.Name, "\r\n") {
		return errors.New("informe um nome de até 120 caracteres para o comando")
	}
	if !codePattern.MatchString(c.Code) || normalizedCode(c.Code) != c.Code || reservedCode(c.Code) {
		return errors.New("código do comando inválido; use até 32 letras, números, ponto, hífen ou sublinhado")
	}
	if c.Type != "hora" && c.Type != "tempo" && c.Type != "noticia" && c.Type != "texto" {
		return errors.New("tipo de comando TTS inválido")
	}
	if c.DeliveryMode != "" && c.DeliveryMode != "auto" && c.DeliveryMode != "manual" && c.DeliveryMode != "text" {
		return errors.New("escolha TTS automático, TTS manual ou somente texto")
	}
	if strings.TrimSpace(c.Text) == "" || utf8.RuneCountInString(c.Text) > 3500 || utf8.RuneCountInString(c.NewsText) > 3500 || len(c.SourceName) > 120 || strings.ContainsAny(c.SourceName, "\r\n") || c.MaxAgeHours < 1 || c.MaxAgeHours > 168 {
		return errors.New("preencha o roteiro com até 3.500 caracteres e validade da notícia de 1 a 168 horas")
	}
	if err := validateSpeechTokens(c.Text); err != nil {
		return err
	}
	if c.PresetID != "" {
		if _, ok := presetIn(st, c.PresetID); !ok {
			return errors.New("instrução e voz fixa não encontradas")
		}
	}
	if c.BedID != "" && c.BedID != "none" {
		found := false
		for _, t := range st.Tracks {
			if t.ID == c.BedID && t.Kind == "bed" {
				found = true
			}
		}
		for _, f := range st.AudioFolders {
			if c.BedID == folderPrefix+f.ID && f.Kind == "bed" { found = true; break }
		}
		if !found {
			return errors.New("trilha do comando não encontrada")
		}
	}
	if c.NewsMode != "" && c.NewsMode != "manual" && c.NewsMode != "rss" {
		return errors.New("origem da notícia inválida")
	}
	if c.NewsMode == "rss" {
		if err := validateFeedURL(c.FeedURL); err != nil {
			return err
		}
		if strings.TrimSpace(c.SourceName) == "" {
			return errors.New("informe o nome da fonte RSS para o crédito da manchete")
		}
	}
	return nil
}
func voiceRuleApplies(r SpeechVoiceRule, at time.Time) bool {
	minute := at.Format("15:04")
	day := int(at.Weekday())
	active := false
	if r.From < r.Until {
		active = minute >= r.From && minute < r.Until
	} else {
		active = minute >= r.From || minute < r.Until
		if minute < r.Until {
			day = (day + 6) % 7
		}
	}
	if active {
		for _, d := range r.Days {
			if d == day {
				return true
			}
		}
	}
	return false
}
func validateSpeechAutomation(st *State, cfg SpeechAutomation) error {
	if cfg.DefaultPresetID != "" {
		if _, ok := presetIn(st, cfg.DefaultPresetID); !ok {
			return errors.New("voz padrão não encontrada")
		}
	}
	if len(cfg.Rules) > 100 {
		return errors.New("limite de 100 faixas de locutores")
	}
	ids := map[string]bool{}
	occupied := map[int]bool{}
	for _, r := range cfg.Rules {
		if r.ID == "" || ids[r.ID] || strings.TrimSpace(r.Name) == "" || len(r.Name) > 120 || len(r.Days) == 0 || r.From == r.Until {
			return errors.New("preencha nome, dias e horários diferentes para cada faixa de locutor")
		}
		ids[r.ID] = true
		for _, s := range []string{r.From, r.Until} {
			t, e := time.Parse("15:04", s)
			if e != nil || t.Format("15:04") != s {
				return errors.New("use HH:MM nas faixas de locutor")
			}
		}
		if _, ok := presetIn(st, r.PresetID); !ok {
			return errors.New("selecione uma instrução salva para cada faixa de locutor")
		}
		a, _ := time.Parse("15:04", r.From)
		b, _ := time.Parse("15:04", r.Until)
		first, last := a.Hour()*60+a.Minute(), b.Hour()*60+b.Minute()
		length := (last - first + 1440) % 1440
		seen := map[int]bool{}
		for _, d := range r.Days {
			if d < 0 || d > 6 || seen[d] {
				return errors.New("dias inválidos ou repetidos na faixa de locutor")
			}
			seen[d] = true
			for m := 0; m < length; m++ {
				key := (d*1440 + first + m) % (7 * 1440)
				if occupied[key] {
					return errors.New("duas faixas de locutores se sobrepõem; ajuste os horários ou dias")
				}
				occupied[key] = true
			}
		}
	}
	return nil
}
func speechSelection(st *State, ref string, at time.Time) (SpeechCommand, TTSPreset, string, error) {
	i := speechIndex(st, ref)
	if i < 0 {
		return SpeechCommand{}, TTSPreset{}, "", errors.New("comando de locução não encontrado")
	}
	c := st.SpeechCommands[i]
	var p TTSPreset
	if speechDeliveryMode(c.DeliveryMode) != "text" {
		var e error
		p, e = scheduledSpeechPreset(st, c.PresetID, at)
		if e != nil {
			return c, p, "", e
		}
	}
	b, _ := json.Marshal(struct {
		Command SpeechCommand
		Preset  TTSPreset
	}{c, p})
	sum := sha256.Sum256(b)
	return c, p, hex.EncodeToString(sum[:]), nil
}
func speechPresetReference(st *State, id string) string {
	if st.Settings.ClockPresetID == id {
		return "hora certa HC"
	}
	if st.SpeechAutomation.DefaultPresetID == id {
		return "voz padrão dos comandos"
	}
	for _, r := range st.SpeechAutomation.Rules {
		if r.PresetID == id {
			return "faixa de locutor " + r.Name
		}
	}
	for _, c := range st.SpeechCommands {
		if c.PresetID == id {
			return "comando " + c.Name
		}
	}
	for _, script := range st.SmartScripts {
		if script.PresetID == id {
			return "drop inteligente " + script.Name
		}
	}
	return ""
}
func speechReference(st *State, ref string) string {
	for _, q := range st.Queue {
		if q.TrackID == ref {
			return "programação atual"
		}
	}
	for _, s := range st.Schedules {
		for _, id := range s.TrackIDs {
			if id == ref {
				return "bloco " + s.Name
			}
		}
	}
	if name := templateReference(st, ref); name != "" {
		return "roteiro " + name
	}
	return ""
}
func (a *App) speechCommand(w http.ResponseWriter, r *http.Request) {
	var q struct {
		Command SpeechCommand `json:"command"`
		Remove  bool          `json:"remove"`
	}
	if !decode(w, r, &q) {
		return
	}
	c := q.Command
	c.Name = strings.TrimSpace(c.Name)
	c.Code = normalizedCode(c.Code)
	c.Text = strings.TrimSpace(c.Text)
	c.SourceName = strings.TrimSpace(c.SourceName)
	c.FeedURL = strings.TrimSpace(c.FeedURL)
	c.DeliveryMode = speechDeliveryMode(c.DeliveryMode)
	if c.MaxAgeHours == 0 {
		c.MaxAgeHours = 24
	}
	err := a.store.update(func(st *State) error {
		i := speechIndex(st, speechPrefix+c.ID)
		if c.ID != "" && i < 0 {
			return errors.New("comando não encontrado")
		}
		if q.Remove {
			if i < 0 {
				return errors.New("selecione o comando")
			}
			if where := speechReference(st, speechPrefix+c.ID); where != "" {
				return fmt.Errorf("comando em uso na %s; retire a referência antes de excluir", where)
			}
			st.SpeechCommands = append(st.SpeechCommands[:i], st.SpeechCommands[i+1:]...)
			return nil
		}
		if c.ID == "" {
			c.ID = uid()
		}
		if c.Code == "" {
			if i >= 0 { // Editing without changing the code must keep its identity.
				c.Code = st.SpeechCommands[i].Code
			} else {
				c.Code = nextAvailableCode(st, "Q")
			}
		}
		if err := validateSpeechCommand(st, c); err != nil {
			return err
		}
		if i < 0 {
			if len(st.SpeechCommands) >= 200 {
				return errors.New("limite de 200 comandos TTS")
			}
			st.SpeechCommands = append(st.SpeechCommands, c)
		} else {
			st.SpeechCommands[i] = c
		}
		for j := range st.Queue {
			if st.Queue[j].TrackID == speechPrefix+c.ID {
				st.Queue[j].Speech = nil
			}
		}
		return nil
	})
	if err != nil {
		fail(w, err, 400)
		return
	}
	send(w, c)
}
func (a *App) speechAutomation(w http.ResponseWriter, r *http.Request) {
	var cfg SpeechAutomation
	if !decode(w, r, &cfg) {
		return
	}
	if cfg.Rules == nil {
		cfg.Rules = []SpeechVoiceRule{}
	}
	for i := range cfg.Rules {
		if cfg.Rules[i].ID == "" {
			cfg.Rules[i].ID = uid()
		}
		cfg.Rules[i].Name = strings.TrimSpace(cfg.Rules[i].Name)
	}
	done(w, a.store.update(func(st *State) error {
		if err := validateSpeechAutomation(st, cfg); err != nil {
			return err
		}
		st.SpeechAutomation = cfg
		for i := range st.Queue {
			st.Queue[i].Speech = nil
		}
		return nil
	}))
}
