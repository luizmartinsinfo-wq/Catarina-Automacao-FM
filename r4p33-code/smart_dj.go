package main

import (
	"context"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net/http"
	"net/url"
	"os"
	"regexp"
	"strconv"
	"strings"
	"sync"
	"time"
	"unicode/utf8"
)

// Scripts are reusable content; a preset selects the existing scheduled TTS voice.
// A prompt requests fresh text from OpenAI or Google. TTS remains an independently
// selected voice provider (usually Google AI Studio); templates stay offline.
type SmartScript struct {
	ID              string `json:"id"`
	Code            string `json:"code"`
	Name            string `json:"name"`
	Program         string `json:"program,omitempty"`
	Position        int    `json:"position,omitempty"`
	ProfileVersion  int    `json:"profileVersion,omitempty"`
	Mode            string `json:"mode"`                   // template | prompt
	DeliveryMode    string `json:"deliveryMode,omitempty"` // auto | manual | text
	TextProvider    string `json:"textProvider,omitempty"` // openai (default) | google
	Policy          string `json:"policy"`                 // fresh | reuse
	Text            string `json:"text"`
	PresetID        string `json:"presetId"`
	BedID           string `json:"bedId,omitempty"`
	SearchWeb       bool   `json:"searchWeb,omitempty"`
	CachedTrackID   string `json:"cachedTrackId,omitempty"`
	CachedSignature string `json:"cachedSignature,omitempty"`
}

type SmartAuto struct {
	Enabled     bool   `json:"enabled"`
	ScriptID    string `json:"scriptId"`
	Interval    int    `json:"interval"`
	SinceLast   int    `json:"sinceLast"`
	Pending     bool   `json:"pending"`
	LastEntryID string `json:"lastEntryId"`
}

func defaultSmartScripts() []SmartScript {
	return []SmartScript{{ID: "musical", Code: "DROP_MUSICAL", Name: "Desanúncio e próxima música", Mode: "template", Policy: "fresh", Text: "Você ouviu {{ultimas_musicas}}. E a sequência musical continua com {{proxima_musica}}, aqui na Catarina FM, 87,9! {{curiosidade_musical}}"}}
}

func findSmartScript(st *State, id string) (SmartScript, bool) {
	for _, s := range st.SmartScripts {
		if s.ID == id {
			return s, true
		}
	}
	return SmartScript{}, false
}

func (a *App) smartSnapshot() State {
	a.store.mu.Lock()
	b, _ := json.Marshal(a.store.state)
	a.store.mu.Unlock()
	var snapshot State
	_ = json.Unmarshal(b, &snapshot)
	return snapshot
}

var smartField = regexp.MustCompile(`\{\{([^{}]+)\}\}`)
var smartFields = map[string]bool{"ultimas_musicas": true, "proxima_musica": true, "artista": true, "musica": true, "ano_lancamento": true, "curiosidade_musical": true, "hora": true, "data": true, "informacoes_confirmadas": true, "programa": true, "temperatura": true, "minima": true, "maxima": true, "condicao": true}

func validateSmartScript(st *State, s SmartScript) error {
	if s.ID == "" || len(s.ID) > 80 || strings.ContainsAny(s.ID, " \\/:\r\n") || len(st.SmartScripts) > 100 {
		return errors.New("identificador inválido ou limite de roteiros atingido")
	}
	if strings.TrimSpace(s.Name) == "" || utf8.RuneCountInString(s.Name) > 120 || strings.ContainsAny(s.Name, "\r\n") || utf8.RuneCountInString(s.Text) > 3500 || strings.TrimSpace(s.Text) == "" {
		return errors.New("informe nome e roteiro de até 3.500 caracteres")
	}
	if utf8.RuneCountInString(s.Program) > 100 || strings.ContainsAny(s.Program, "\r\n") || s.Position < 0 || s.Position > 100 {
		return errors.New("nome do programa ou número da entrada inválido")
	}
	if s.Mode != "template" && s.Mode != "prompt" {
		return errors.New("escolha texto com campos ou prompt IA")
	}
	if s.DeliveryMode != "" && s.DeliveryMode != "auto" && s.DeliveryMode != "manual" && s.DeliveryMode != "text" {
		return errors.New("escolha TTS automático, TTS manual ou somente texto")
	}
	if s.TextProvider != "" && s.TextProvider != "openai" && s.TextProvider != "google" {
		return errors.New("escolha OpenAI ou Google para gerar o texto")
	}
	if s.SearchWeb && s.Mode != "prompt" {
		return errors.New("busca de fontes só funciona com prompt IA")
	}
	if !codePattern.MatchString(s.Code) || reservedCode(s.Code) || normalizedCode(s.Code) != s.Code {
		return errors.New("informe um código como DROP_PET (até 32 letras ou números)")
	}
	if s.Policy != "fresh" && s.Policy != "reuse" {
		return errors.New("escolha gerar novo áudio ou reutilizar o anterior")
	}
	for _, m := range smartField.FindAllStringSubmatch(s.Text, -1) {
		if !smartFields[m[1]] {
			return fmt.Errorf("campo desconhecido: {{%s}}", m[1])
		}
	}
	if strings.Contains(smartField.ReplaceAllString(s.Text, ""), "{{") {
		return errors.New("campo automático incompleto")
	}
	if s.PresetID != "" {
		if _, ok := presetIn(st, s.PresetID); !ok {
			return errors.New("voz TTS salva não encontrada")
		}
	}
	if s.BedID != "" && s.BedID != "none" {
		found := false
		for _, t := range st.Tracks {
			if t.ID == s.BedID && t.Kind == "bed" {
				found = true
				break
			}
		}
		if !found && strings.HasPrefix(s.BedID, folderPrefix) {
			for _, folder := range st.AudioFolders {
				if folder.ID == strings.TrimPrefix(s.BedID, folderPrefix) && folder.Kind == "bed" {
					found = true
					break
				}
			}
		}
		if !found {
			return errors.New("trilha ou pasta de fundo não encontrada no acervo; cadastre-a como Trilha")
		}
	}
	return nil
}

func (a *App) smartScriptHandler(w http.ResponseWriter, r *http.Request) {
	var q struct {
		Script SmartScript `json:"script"`
		Remove bool        `json:"remove"`
	}
	if !decode(w, r, &q) {
		return
	}
	if !a.requireLease(w, r) {
		return
	}
	q.Script.Code = normalizedCode(q.Script.Code)
	q.Script.Program = strings.TrimSpace(q.Script.Program)
	q.Script.DeliveryMode = speechDeliveryMode(q.Script.DeliveryMode)
	if q.Script.Policy == "" {
		q.Script.Policy = "fresh"
	}
	err := a.store.update(func(st *State) error {
		index := -1
		for i, s := range st.SmartScripts {
			if s.ID == q.Script.ID {
				index = i
				break
			}
		}
		if q.Remove {
			if index < 0 || st.SmartAuto.ScriptID == q.Script.ID && st.SmartAuto.Enabled {
				return errors.New("desative o modo automático antes de excluir este roteiro")
			}
			if where := speechReference(st, smartPrefix+q.Script.ID); where != "" {
				return fmt.Errorf("comando em uso na %s; remova-o da programação antes de excluir", where)
			}
			st.SmartScripts = append(st.SmartScripts[:index], st.SmartScripts[index+1:]...)
			return nil
		}
		if q.Script.Code == "" {
			if index >= 0 {
				q.Script.Code = st.SmartScripts[index].Code
			} else {
				q.Script.Code = nextAvailableCode(st, "S")
			}
		}
		if e := validateSmartScript(st, q.Script); e != nil {
			return e
		}
		if index >= 0 {
			old := st.SmartScripts[index]
			q.Script.ProfileVersion = old.ProfileVersion
			// Only the server owns the reusable recording; an edit invalidates it.
			if old.Code == q.Script.Code && old.Text == q.Script.Text && old.Mode == q.Script.Mode && old.DeliveryMode == q.Script.DeliveryMode && old.TextProvider == q.Script.TextProvider && old.Policy == q.Script.Policy && old.PresetID == q.Script.PresetID && old.Program == q.Script.Program && old.Position == q.Script.Position && old.BedID == q.Script.BedID && old.SearchWeb == q.Script.SearchWeb {
				q.Script.CachedTrackID = old.CachedTrackID
				q.Script.CachedSignature = old.CachedSignature
			} else {
				q.Script.CachedTrackID = ""
				q.Script.CachedSignature = ""
			}
			st.SmartScripts[index] = q.Script
		} else {
			q.Script.CachedTrackID = ""
			q.Script.CachedSignature = ""
			if len(st.SmartScripts) >= 100 {
				return errors.New("limite de 100 roteiros")
			}
			st.SmartScripts = append(st.SmartScripts, q.Script)
		}
		return nil
	})
	if err != nil {
		fail(w, err, 400)
		return
	}
	send(w, map[string]bool{"saved": true})
}

func (a *App) smartAutoHandler(w http.ResponseWriter, r *http.Request) {
	if !a.requireLease(w, r) {
		return
	}
	var q SmartAuto
	if !decode(w, r, &q) {
		return
	}
	err := a.store.update(func(st *State) error {
		if q.Interval < 1 || q.Interval > 20 {
			return errors.New("escolha um intervalo de 1 a 20 músicas")
		}
		if _, ok := findSmartScript(st, q.ScriptID); !ok {
			return errors.New("roteiro automático não encontrado")
		}
		if st.SmartAuto.Enabled != q.Enabled || st.SmartAuto.ScriptID != q.ScriptID || st.SmartAuto.Interval != q.Interval {
			st.SmartAuto = SmartAuto{Enabled: q.Enabled, ScriptID: q.ScriptID, Interval: q.Interval}
		}
		return nil
	})
	if err != nil {
		fail(w, err, 400)
		return
	}
	send(w, map[string]bool{"saved": true})
}

func smartArtistSong(t Track) (string, string) {
	title := strings.TrimSpace(t.Title)
	artist := strings.TrimSpace(t.Artist)
	for _, sep := range []string{" - ", " – ", " — "} {
		if pos := strings.Index(title, sep); pos > 0 {
			artist = title[:pos]
			title = title[pos+len(sep):]
			break
		}
	}
	if artist == "" || artist == "19" {
		artist = ""
	}
	return artist, title
}

func smartName(t Track) string {
	a, s := smartArtistSong(t)
	if a != "" {
		return a + ", com " + s
	}
	return s
}

type SmartDraft struct {
	Text     string `json:"text"`
	Source   string `json:"source"`
	PresetID string `json:"presetId"`
	Voice    string `json:"voice"`
}

func cleanRadioText(text string) string {
	text = strings.TrimSpace(text)
	text = strings.TrimPrefix(text, "```text")
	text = strings.TrimPrefix(text, "```")
	text = strings.TrimSuffix(text, "```")
	return strings.TrimSpace(text)
}

var musicLookup = struct {
	sync.Mutex
	Last  time.Time
	Cache map[string]string
}{Cache: map[string]string{}}

// MusicBrainz supplies a cautious, attributed *earliest recorded release* year.
// If the response is ambiguous, the year is omitted rather than invented.
func releaseYear(ctx context.Context, artist, song string) (string, string) {
	if artist == "" || song == "" {
		return "", ""
	}
	key := strings.ToLower(artist + "|" + song)
	musicLookup.Lock()
	defer musicLookup.Unlock()
	if cached, ok := musicLookup.Cache[key]; ok {
		if cached != "" {
			return cached, "MusicBrainz"
		}
		return "", ""
	}
	if wait := time.Until(musicLookup.Last.Add(1100 * time.Millisecond)); wait > 0 {
		select {
		case <-time.After(wait):
		case <-ctx.Done():
			return "", ""
		}
	}
	musicLookup.Last = time.Now()
	query := url.Values{"query": {fmt.Sprintf("recording:\"%s\" AND artist:\"%s\"", strings.ReplaceAll(song, "\"", ""), strings.ReplaceAll(artist, "\"", ""))}, "fmt": {"json"}, "limit": {"5"}}
	req, e := http.NewRequestWithContext(ctx, "GET", "https://musicbrainz.org/ws/2/recording/?"+query.Encode(), nil)
	if e != nil {
		return "", ""
	}
	req.Header.Set("User-Agent", "CatarinaAutomacaoFM/0.16 (https://catarinafm.com.br)")
	client := &http.Client{Timeout: 7 * time.Second}
	resp, e := client.Do(req)
	if e != nil {
		return "", ""
	}
	defer resp.Body.Close()
	if resp.StatusCode != 200 {
		return "", ""
	}
	var data struct {
		Recordings []struct {
			Title        string `json:"title"`
			Score        int    `json:"score"`
			First        string `json:"first-release-date"`
			ArtistCredit []struct {
				Name string `json:"name"`
			} `json:"artist-credit"`
		} `json:"recordings"`
	}
	if json.NewDecoder(io.LimitReader(resp.Body, 1<<20)).Decode(&data) != nil {
		return "", ""
	}
	for _, rec := range data.Recordings {
		if rec.Score < 95 || !strings.EqualFold(strings.TrimSpace(rec.Title), strings.TrimSpace(song)) || len(rec.ArtistCredit) == 0 || !strings.EqualFold(strings.TrimSpace(rec.ArtistCredit[0].Name), strings.TrimSpace(artist)) || len(rec.First) < 4 {
			continue
		}
		if year, e := strconv.Atoi(rec.First[:4]); e == nil && year >= 1900 && year <= time.Now().Year() {
			musicLookup.Cache[key] = rec.First[:4]
			return rec.First[:4], "MusicBrainz"
		}
	}
	musicLookup.Cache[key] = ""
	return "", ""
}

func (a *App) smartDraft(ctx context.Context, st State, s SmartScript) (SmartDraft, error) {
	return a.smartDraftAt(ctx, st, s, time.Now())
}
func (a *App) smartDraftAt(ctx context.Context, st State, s SmartScript, at time.Time) (SmartDraft, error) {
	return a.smartDraftForEntry(ctx, st, s, at, "")
}

// Find the next music after the specific prompt, even when the grade contains
// other songs or commands before this future entry.
func (a *App) smartDraftForEntry(ctx context.Context, st State, s SmartScript, at time.Time, entryID string) (SmartDraft, error) {
	var result SmartDraft
	var p TTSPreset
	var e error
	if speechDeliveryMode(s.DeliveryMode) != "text" {
		p, e = smartProgramPreset(&st, s, at)
		if e != nil {
			return result, e
		}
	}
	if s.Mode == "prompt" && speechDeliveryMode(s.DeliveryMode) != "text" && p.Provider != "google" {
		return result, errors.New("para este roteiro IA, selecione uma voz/instrução Google AI Studio no campo Locutor TTS")
	}
	result.PresetID = p.ID
	result.Voice = p.Voice
	if speechDeliveryMode(s.DeliveryMode) == "text" {
		result.Voice = "Leitura ao vivo"
	}
	previous, next, _ := smartMusicContext(&st, entryID)
	artist, title := smartArtistSong(next)
	lowerInstruction := strings.ToLower(s.Text)
	announcesNext := strings.Contains(lowerInstruction, "{{proxima_musica}}") || strings.Contains(lowerInstruction, "{{artista}}") || strings.Contains(lowerInstruction, "{{musica}}") || strings.Contains(lowerInstruction, "próxima música") || strings.Contains(lowerInstruction, "proxima musica") || strings.Contains(lowerInstruction, "refrão") || strings.Contains(lowerInstruction, "refrao")
	if entryID != "" && announcesNext && next.ID == "" {
		return result, errors.New("nenhuma proxima musica foi identificada antes da PAUSA; revise a grade")
	}
	upcoming := "mais música boa"
	if next.ID != "" {
		upcoming = smartName(next)
	}
	year, source := "", ""
	if strings.Contains(s.Text, "{{ano_lancamento}}") || strings.Contains(s.Text, "{{curiosidade_musical}}") || strings.Contains(s.Text, "{{informacoes_confirmadas}}") {
		year, source = releaseYear(ctx, artist, title)
	}
	curiosity := ""
	if year != "" {
		curiosity = "O primeiro lançamento registrado dessa gravação no MusicBrainz é de " + year + "."
	}
	now := at
	values := map[string]string{"ultimas_musicas": previous, "proxima_musica": upcoming, "artista": artist, "musica": title, "ano_lancamento": year, "curiosidade_musical": curiosity, "informacoes_confirmadas": curiosity, "hora": clockPhrase(now), "data": radioDate(now), "programa": strings.TrimSpace(s.Program)}
	// The script explicitly asks for verified weather using field tokens. Do not
	// ask generative text to invent a condition or a temperature.
	weatherRequested := false
	for _, token := range []string{"temperatura", "minima", "maxima", "condicao"} {
		if hasSpeechToken(s.Text, token) {
			weatherRequested = true
			break
		}
	}
	if s.Mode == "prompt" {
		if !s.SearchWeb {
			lower := strings.ToLower(s.Text)
			for _, term := range []string{"notícia", "noticia", "manchete", "trânsito", "transito", "eleições", "eleicoes", "policial", "últimas informações", "ultimas informacoes"} {
				if strings.Contains(lower, term) {
					return result, errors.New("este roteiro pede notícias ou informações atuais: ative 'Pesquisar na web com a IA escolhida' antes de gerar")
				}
			}
		}
		lower := strings.ToLower(s.Text)
		for _, word := range []string{"previsão", "previsao", "temperatura", "clima", "tempo", "garoa", "chuva"} {
			if strings.Contains(lower, word) {
				weatherRequested = true
				break
			}
		}
	}
	if weatherRequested {
		key, err := a.store.loadCredential("weather")
		if err != nil {
			return result, errors.New("não foi possível consultar a previsão do tempo")
		}
		report := a.weather.get(ctx, time.Now(), key)
		if report.Status != "ok" || report.Date != now.In(weatherLocation).Format("2006-01-02") {
			return result, errors.New("previsão do tempo não está atualizada; o prompt não será inventado")
		}
		values["temperatura"] = spokenTemperature(report.Temperature)
		values["minima"] = spokenTemperature(report.Minimum)
		values["maxima"] = spokenTemperature(report.Maximum)
		values["condicao"] = weatherSpokenCondition(report.Code)
		if source != "" {
			source += " · "
		}
		source += "Open-Meteo"
	}
	for _, field := range smartField.FindAllStringSubmatch(s.Text, -1) {
		if strings.TrimSpace(values[field[1]]) == "" && (field[1] == "temperatura" || field[1] == "minima" || field[1] == "maxima" || field[1] == "condicao") {
			return result, fmt.Errorf("dado da previsão indisponível: %s", field[1])
		}
	}
	input := smartField.ReplaceAllStringFunc(s.Text, func(token string) string { return values[strings.TrimSuffix(strings.TrimPrefix(token, "{{"), "}}")] })
	if s.Mode == "prompt" {
		// The user can save natural-language prompts without memorizing tokens.
		// Provide the actual playout context, including an independently checked
		// weather report when asked, instead of leaving the model to guess.
		contextFacts := "\n\nDADOS CONFIRMADOS DISPONÍVEIS NA EXECUÇÃO (use apenas se pertinentes ao roteiro):" +
			"\nPrograma: " + s.Program + "\nData: " + radioDate(now) + "\nHora: " + clockPhrase(now) +
			"\nÚltimas músicas executadas: " + previous + "\nPróxima música programada: " + upcoming
		if year != "" {
			contextFacts += "\nAno documentado da próxima gravação: " + year + " (MusicBrainz)"
		}
		if weatherRequested {
			contextFacts += "\nTempo em São João do Sul (Open-Meteo): " + values["temperatura"] + ", " + values["condicao"] + "; mínima " + values["minima"] + ", máxima " + values["maxima"] + "."
		}
		input = smartProgramDirection(&st, s) + input + contextFacts
		var webSources string
		if s.TextProvider == "google" {
			input, webSources, e = a.smartGooglePrompt(ctx, input, s.SearchWeb)
		} else {
			input, webSources, e = a.smartPromptModel(ctx, input, s.SearchWeb, smartProgramTextModel(&st, s))
		}
		if e != nil {
			return result, e
		}
		if webSources != "" {
			if source != "" {
				source += " · "
			}
			source += webSources
		}
	}
	input = cleanRadioText(input)
	if input == "" || utf8.RuneCountInString(input) > 4000 {
		return result, errors.New("roteiro vazio ou maior que 4.000 caracteres")
	}
	result.Text = input
	result.Source = source
	return result, nil
}

// Implemented in smart_openai.go. Keep the provider split explicit: OpenAI
// writes the words; the saved TTS preset determines the spoken voice.

func (a *App) smartPreview(w http.ResponseWriter, r *http.Request) {
	var q struct {
		ID string `json:"id"`
	}
	if !decode(w, r, &q) {
		return
	}
	snapshot := a.smartSnapshot()
	s, ok := findSmartScript(&snapshot, q.ID)
	if !ok {
		fail(w, errors.New("roteiro não encontrado"), 404)
		return
	}
	ctx, cancel := context.WithTimeout(r.Context(), 90*time.Second)
	defer cancel()
	draft, e := a.smartDraft(ctx, snapshot, s)
	if e != nil {
		fail(w, e, 400)
		return
	}
	send(w, draft)
}

func (a *App) smartGenerate(ctx context.Context, text string, presetID string) (Track, error) {
	var t Track
	snapshot := a.smartSnapshot()
	p, e := scheduledSpeechPreset(&snapshot, presetID, time.Now())
	if e != nil {
		return t, e
	}
	text = cleanRadioText(text)
	if strings.TrimSpace(text) == "" || utf8.RuneCountInString(text) > 4000 {
		return t, errors.New("revise o texto com até 4.000 caracteres")
	}
	q := SpeechRequest{Provider: p.Provider, Voice: p.Voice, Instruction: p.Instruction, Speed: p.Speed, Text: text, Title: "Locutor Inteligente · " + time.Now().Format("15h04"), PresetID: p.ID, presetName: p.Name}
	path := speechPath(a.store.dir, q, time.Now())
	if e = a.generateSpeech(ctx, q, path); e != nil {
		os.Remove(path)
		return t, e
	}
	t, e = a.store.saveSpeech(q, path)
	if e != nil {
		os.Remove(path)
	}
	return t, e
}

func (a *App) smartGenerateHandler(w http.ResponseWriter, r *http.Request) {
	if !a.requireLease(w, r) {
		return
	}
	var q struct {
		Text     string `json:"text"`
		PresetID string `json:"presetId"`
		ScriptID string `json:"scriptId"`
	}
	if !decode(w, r, &q) {
		return
	}
	ctx, cancel := context.WithTimeout(r.Context(), 125*time.Second)
	defer cancel()
	t, e := a.smartGenerate(ctx, q.Text, q.PresetID)
	if e != nil {
		fail(w, e, 400)
		return
	}
	if q.ScriptID != "" {
		e = a.store.update(func(st *State) error {
			script, ok := findSmartScript(st, q.ScriptID)
			if !ok {
				return errors.New("prompt removido; áudio fixo mantido sem trilha")
			}
			for i := range st.Tracks {
				if st.Tracks[i].ID == t.ID {
					st.Tracks[i].BedID = script.BedID
					t.BedID = script.BedID
					return nil
				}
			}
			return errors.New("áudio TTS não encontrado no acervo")
		})
		if e != nil {
			fail(w, e, 409)
			return
		}
	}
	send(w, map[string]any{"track": t})
}

func smartAutoReady(st *State) bool {
	if !st.SmartAuto.Enabled || !st.SmartAuto.Pending || st.PauseHold {
		return false
	}
	if len(st.Queue) == 0 {
		return false // Without a programmed music entry, no autonomous draw.
	}
	if st.Queue[0].TrackID == "@MUSICA" {
		return true
	}
	if strings.HasPrefix(st.Queue[0].TrackID, folderPrefix) {
		for _, folder := range st.AudioFolders {
			if folderPrefix+folder.ID == st.Queue[0].TrackID {
				return folder.Kind == "music"
			}
		}
	}
	for _, t := range st.Tracks {
		if st.Queue[0].TrackID == t.ID {
			return t.Kind == "music"
		}
	}
	return false
}

func (a *App) smartAutoGenerate(w http.ResponseWriter, r *http.Request) {
	if !a.requireLease(w, r) {
		return
	}
	// Enqueue a reusable command reference, not a pre-generated fixed file.
	// The speech preparer applies this command's own fresh/reuse policy.
	inserted := false
	e := a.store.update(func(st *State) error {
		if !smartAutoReady(st) {
			return nil
		}
		if _, ok := findSmartScript(st, st.SmartAuto.ScriptID); !ok {
			return errors.New("roteiro automático não encontrado")
		}
		st.Queue = append([]Entry{{ID: uid(), TrackID: smartPrefix + st.SmartAuto.ScriptID, Source: "Locutor Inteligente", BlockKind: "speech"}}, st.Queue...)
		st.SmartAuto.Pending = false
		st.SmartAuto.SinceLast = 0
		inserted = true
		return nil
	})
	if e != nil {
		fail(w, e, 500)
		return
	}
	send(w, map[string]bool{"inserted": inserted})
}
