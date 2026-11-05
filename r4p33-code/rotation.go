package main

import (
	"crypto/rand"
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"regexp"
	"strconv"
	"strings"
	"time"
)

type AutoRotation struct {
	NextKind   string   `json:"nextKind"`
	MusicUsed  []string `json:"musicUsed"`
	JingleUsed []string `json:"jingleUsed"`
	LastMusic  string   `json:"lastMusic"`
	LastJingle string   `json:"lastJingle"`
}

var codePattern = regexp.MustCompile(`^[A-Z0-9][A-Z0-9_.-]{0,31}$`)
var commercialFilePattern = regexp.MustCompile(`(?i)^C[0-9]{3}(?:[^0-9]|$)`)
var formerCommercialAutoCode = regexp.MustCompile(`^C[0-9]{4}$`)

// C000–C999: the first four characters of the commercial's filename are its
// code. A fifth consecutive digit is rejected to prevent truncation errors.
func commercialFilenameCode(path string) string {
	name := strings.TrimSuffix(filepath.Base(path), filepath.Ext(path))
	if commercialFilePattern.MatchString(name) {
		return strings.ToUpper(name[:4])
	}
	return ""
}

// Migrate machine-generated C0001 style numbers without breaking older TXT
// MAPA references: retain their previous value as a read-only legacy alias.
func prepareCommercialCodes(st *State) bool {
	occupied := map[string]bool{}
	for _, g := range st.CommercialGroups {
		occupied[normalizedCode(g.Code)] = true
	}
	for _, c := range st.SpeechCommands {
		occupied[c.Code] = true
	}
	for _, c := range st.SmartScripts {
		occupied[c.Code] = true
	}
	for _, p := range st.AudioFolders {
		occupied[p.Code] = true
	}
	for _, r := range st.Readings {
		occupied[r.Code] = true
	}
	for _, t := range st.Tracks {
		if t.Kind != "commercial" || (t.Code != "" && !formerCommercialAutoCode.MatchString(normalizedCode(t.Code)) && commercialFilenameCode(t.Path) == "") {
			occupied[normalizedCode(t.Code)] = true
		}
	}
	changed := false
	for i := range st.Tracks {
		t := &st.Tracks[i]
		if t.Kind != "commercial" {
			continue
		}
		code := commercialFilenameCode(t.Path)
		previous := normalizedCode(t.Code)
		if code == "" && previous != "" && !formerCommercialAutoCode.MatchString(previous) {
			// Respect historic, intentionally assigned codes without a filename prefix.
			continue
		}
		if code != "" && occupied[code] {
			code = ""
		}
		if code != "" {
			occupied[code] = true
		}
		if code != previous {
			if previous != "" && t.LegacyCode == "" {
				t.LegacyCode = previous
			}
			t.Code = code
			changed = true
		}
	}
	return changed
}

func normalizedCode(s string) string { return strings.ToUpper(strings.TrimSpace(s)) }

func rememberExistingCodeSerial(st *State) bool {
	prefixes := []string{"M", "V", "L", "N", "T", "A", "P", "Q", "S", "R"}
	changed := false
	remember := func(code string) {
		code = normalizedCode(code)
		for _, prefix := range prefixes {
			if !strings.HasPrefix(code, prefix) {
				continue
			}
			serial := strings.TrimPrefix(code, prefix)
			if len(serial) < 4 || len(serial) > 15 {
				continue
			}
			number, err := strconv.Atoi(serial)
			if err != nil || number < 1 {
				continue
			}
			if number > st.AudioCodeSerial[prefix] {
				if st.AudioCodeSerial == nil {
					st.AudioCodeSerial = map[string]int{}
				}
				st.AudioCodeSerial[prefix] = number
				changed = true
			}
		}
	}
	for _, t := range st.Tracks {
		remember(t.Code)
	}
	for _, folder := range st.AudioFolders {
		remember(folder.Code)
	}
	for _, command := range st.SpeechCommands {
		remember(command.Code)
	}
	for _, script := range st.SmartScripts {
		remember(script.Code)
	}
	for _, reading := range st.Readings {
		remember(reading.Code)
	}
	return changed
}

// Allocate a never-recycled code under Store.update's lock. This namespace is
// shared by audios, folder selectors, TTS commands, prompts and live readings.
func nextAvailableCode(st *State, prefix string) string {
	if st.AudioCodeSerial == nil {
		st.AudioCodeSerial = map[string]int{}
	}
	used := map[string]bool{}
	for _, g := range st.CommercialGroups {
		used[normalizedCode(g.Code)] = true
	}
	for _, t := range st.Tracks {
		used[normalizedCode(t.Code)] = true
	}
	for _, folder := range st.AudioFolders {
		used[normalizedCode(folder.Code)] = true
	}
	for _, command := range st.SpeechCommands {
		used[normalizedCode(command.Code)] = true
	}
	for _, script := range st.SmartScripts {
		used[normalizedCode(script.Code)] = true
	}
	for _, reading := range st.Readings {
		used[normalizedCode(reading.Code)] = true
	}
	for code := range used {
		if strings.HasPrefix(code, prefix) {
			if number, err := strconv.Atoi(strings.TrimPrefix(code, prefix)); err == nil && number > st.AudioCodeSerial[prefix] {
				st.AudioCodeSerial[prefix] = number
			}
		}
	}
	for {
		st.AudioCodeSerial[prefix]++
		code := fmt.Sprintf("%s%04d", prefix, st.AudioCodeSerial[prefix])
		if !used[code] && !reservedCode(code) {
			return code
		}
	}
}
func isCommand(id string) bool {
	return strings.HasPrefix(id, speechPrefix) || strings.HasPrefix(id, smartPrefix) || strings.HasPrefix(id, folderPrefix) || id == "@PAUSA" || id == "@HC" || id == "@MUSICA" || id == "@VINHETA" || id == "@REFRAO"
}
func reservedCode(code string) bool {
	return code == "PAUSA" || code == "HC" || code == "MUSICA" || code == "VINHETA" || code == "REFRAO"
}
func virtualTrack(id string) Track {
	switch id {
	case "@PAUSA":
		return Track{ID: id, Code: "PAUSA", Title: "PAUSA — aguardar PLAY", Kind: "pause"}
	case "@HC":
		return Track{ID: id, Code: "HC", Title: "Hora certa automática", Kind: "voice", Artist: "Relógio do computador"}
	case "@MUSICA":
		return Track{ID: id, Code: "MUSICA", Title: "Música automática", Kind: "music"}
	case "@VINHETA":
		return Track{ID: id, Code: "VINHETA", Title: "Vinheta automática", Kind: "jingle"}
	case "@REFRAO":
		return Track{ID: id, Code: "REFRAO", Title: "Refrão da próxima música", Kind: "jingle"}
	}
	return Track{}
}
func ensureTrackCodes(st *State) (bool, error) {
	// Commercials remain the exception: C000–C999 comes from the filename;
	// all other audio files get a persistent, individually editable code.
	commercialChanged := prepareCommercialCodes(st)
	serialChanged := rememberExistingCodeSerial(st)
	used := map[string]bool{}
	commandIDs := map[string]bool{}
	for _, c := range st.SpeechCommands {
		if c.ID == "" || commandIDs[c.ID] || !codePattern.MatchString(c.Code) || c.Code != normalizedCode(c.Code) || reservedCode(c.Code) || used[c.Code] {
			return false, fmt.Errorf("código de comando TTS duplicado ou inválido: %s", c.Code)
		}
		commandIDs[c.ID] = true
		used[c.Code] = true
	}
	for _, script := range st.SmartScripts {
		if script.Code == "" {
			continue
		} // Existing installations receive codes during migration.
		if !codePattern.MatchString(script.Code) || script.Code != normalizedCode(script.Code) || reservedCode(script.Code) || used[script.Code] {
			return false, fmt.Errorf("código de drop inteligente duplicado ou inválido: %s", script.Code)
		}
		used[script.Code] = true
	}
	changed := commercialChanged || serialChanged
	poolIDs := map[string]bool{}
	for i, p := range st.AudioFolders {
		c := p.Code
		if c == "" {
			c = nextAvailableCode(st, "P")
			st.AudioFolders[i].Code = c
			changed = true
		}
		if p.ID == "" || poolIDs[p.ID] || !filepath.IsAbs(p.Path) || !validKind(p.Kind) || c != normalizedCode(c) || (c != "" && (!codePattern.MatchString(c) || reservedCode(c) || used[c])) {
			return false, fmt.Errorf("código de pasta duplicado, reservado ou inválido: %s", c)
		}
		if c != "" {
			used[c] = true
		}
		poolIDs[p.ID] = true
	}
	max := map[string]int{}
	for prefix, number := range st.AudioCodeSerial {
		max[prefix] = number
	}
	for i := range st.Tracks {
		t := &st.Tracks[i]
		if t.Code == "" {
			continue
		}
		c := normalizedCode(t.Code)
		if !codePattern.MatchString(c) || reservedCode(c) || used[c] {
			return false, fmt.Errorf("código duplicado, reservado ou inválido: %s", c)
		}
		used[c] = true
		if c != t.Code {
			t.Code = c
			changed = true
		}
		if len(c) > 1 {
			if n, e := strconv.Atoi(c[1:]); e == nil && n > max[c[:1]] {
				max[c[:1]] = n
			}
		}
	}
	for _, reading := range st.Readings {
		if reading.Code == "" || used[reading.Code] || reservedCode(reading.Code) || !codePattern.MatchString(reading.Code) {
			return false, fmt.Errorf("código de leitura TXT duplicado ou inválido: %s", reading.Code)
		}
		used[reading.Code] = true
	}
	prefixes := map[string]string{"music": "M", "jingle": "V", "voice": "L", "news": "N", "bed": "T"}
	for i := range st.Tracks {
		t := &st.Tracks[i]
		if t.Code != "" {
			continue
		}
		if t.Kind == "commercial" {
			// No C000–C999 prefix = no automatic code for a new commercial.
			continue
		}
		prefix := prefixes[t.Kind]
		if prefix == "" {
			prefix = "A"
		}
		for {
			max[prefix]++
			c := fmt.Sprintf("%s%04d", prefix, max[prefix])
			if !used[c] {
				t.Code = c
				used[c] = true
				if st.AudioCodeSerial == nil {
					st.AudioCodeSerial = map[string]int{}
				}
				st.AudioCodeSerial[prefix] = max[prefix]
				changed = true
				break
			}
		}
	}
	return changed, nil
}
func rememberSelection(st *State, t Track) {
	var list *[]string
	if t.Kind == "music" {
		list = &st.Auto.MusicUsed
		st.Auto.LastMusic = t.ID
		st.Auto.NextKind = "jingle"
	} else if t.Kind == "jingle" {
		list = &st.Auto.JingleUsed
		st.Auto.LastJingle = t.ID
		st.Auto.NextKind = "music"
	} else {
		return
	}
	for _, id := range *list {
		if id == t.ID {
			return
		}
	}
	*list = append(*list, t.ID)
}
func (s *Store) selectAutomatic(st *State, kind string, now time.Time) (Track, error) {
	return s.selectAutomaticFiltered(st, kind, now, nil)
}

func (s *Store) selectAutomaticFiltered(st *State, kind string, now time.Time, eligibleFile func(Track) bool) (Track, error) {
	if kind != "music" && kind != "jingle" {
		return Track{}, errors.New("seleção automática aceita somente músicas e vinhetas; comerciais usam blocos por horário")
	}
	pool := []Track{}
	for _, t := range st.Tracks {
		if t.Kind != kind || (eligibleFile != nil && !eligibleFile(t)) {
			continue
		}
		if f, e := os.Stat(t.Path); e == nil && f.Mode().IsRegular() {
			pool = append(pool, t)
		}
	}
	if len(pool) == 0 {
		return Track{}, fmt.Errorf("cadastre arquivos de %s para a seleção automática", map[string]string{"music": "música", "jingle": "vinheta"}[kind])
	}
	list := st.Auto.MusicUsed
	last := st.Auto.LastMusic
	if kind == "jingle" {
		list = st.Auto.JingleUsed
		last = st.Auto.LastJingle
	}
	used := map[string]bool{}
	for _, id := range list {
		used[id] = true
	}
	exhausted := true
	for _, t := range pool {
		if !used[t.ID] {
			exhausted = false
			break
		}
	}
	if exhausted {
		used = map[string]bool{}
		if kind == "music" {
			st.Auto.MusicUsed = nil
		} else {
			st.Auto.JingleUsed = nil
		}
	}
	window := time.Duration(st.Settings.RepeatMinutes) * time.Minute
	artists := map[string]bool{}
	if kind == "music" && window > 0 {
		for _, t := range st.Tracks {
			if t.Kind == "music" && t.Artist != "" && now.Sub(s.recent[t.ID]) < window {
				artists[strings.ToLower(t.Artist)] = true
			}
		}
	}
	eligible := []Track{}
	for _, t := range pool {
		if used[t.ID] {
			continue
		}
		if exhausted && len(pool) > 1 && t.ID == last {
			continue
		}
		if kind == "music" && window > 0 && (now.Sub(s.recent[t.ID]) < window || artists[strings.ToLower(t.Artist)]) {
			continue
		}
		eligible = append(eligible, t)
	}
	if len(eligible) == 0 {
		return Track{}, errors.New("nenhum áudio elegível sem repetição: confira o acervo e o intervalo de música/artista")
	}
	b := make([]byte, 4)
	_, _ = rand.Read(b)
	n := uint32(b[0])<<24 | uint32(b[1])<<16 | uint32(b[2])<<8 | uint32(b[3])
	t := eligible[n%uint32(len(eligible))]
	rememberSelection(st, t)
	return t, nil
}
func (s *Store) resolveEntry(st *State, id string, onlyMusic bool) (Track, error) {
	if strings.HasPrefix(id, commercialGroupPrefix) {
		return unpreparedQueueAudio(id), nil
	}
	if strings.HasPrefix(id, readingPrefix) {
		if onlyMusic {
			return Track{}, errors.New("leitura ao vivo aguarda o final da música")
		}
		return s.loadReading(st, readingCode(id))
	}
	if isTXTPlaceholder(id) {
		if onlyMusic {
			return Track{}, errors.New("item TXT pendente aguarda a próxima troca de áudio")
		}
		return placeholderTrack(id), nil
	}
	if strings.HasPrefix(id, speechPrefix) || strings.HasPrefix(id, smartPrefix) {
		return Track{}, errors.New("prepare a locução TTS antes de executar")
	}
	if strings.HasPrefix(id, folderPrefix) {
		return s.selectFolder(st, id, onlyMusic, time.Now())
	}
	if isCommand(id) {
		if id == "@REFRAO" {
			t, err := s.nextChorusMusic(st)
			if err != nil {
				return Track{}, err
			}
			length := st.Settings.ChorusSeconds
			if length <= 0 {
				length = 20
			}
			start := (t.Duration - length) * .55
			if t.Chorus != nil {
				start = t.Chorus.Start
				length = t.Chorus.Length
			}
			if start < 0 {
				start = 0
			}
			// A saved cue belongs to the real audio file. The catalog's
			// duration may be stale (notably VBR MP3), so let the player
			// verify/adjust it against loadedmetadata instead of rejecting
			// an otherwise valid saved chorus before playback.
			if t.Chorus == nil && t.Duration > 0 && start+length > t.Duration {
				length = t.Duration - start
			}
			if length < 3 {
				return Track{}, errors.New("REFRAO: música seguinte curta demais para um refrão")
			}
			gain := 1.0
			if t.Edit != nil {
				gain = t.Edit.Gain
			}
			fadeIn, fadeOut := .12, .6
			t.Edit = &AudioEdit{Gain: gain, In: start, Out: start + length, FadeIn: &fadeIn, FadeOut: &fadeOut}
			t.Title = "REFRÃO · " + t.Title
			t.Kind = "jingle"
			t.IsChorus = true
			// A short teaser must not trigger the full song's attached stamp.
			t.Stamp = nil
			return t, nil
		}
		if id == "@PAUSA" {
			if onlyMusic {
				return Track{}, errors.New("a PAUSA aguarda o fim do áudio atual")
			}
			return virtualTrack(id), nil
		}
		if id == "@HC" {
			if onlyMusic {
				return Track{}, errors.New("a hora certa aguarda o fim da música")
			}
			return virtualTrack(id), nil
		}
		kind := "music"
		if id == "@VINHETA" {
			kind = "jingle"
		}
		if onlyMusic && kind != "music" {
			return Track{}, errors.New("a vinheta aguarda o fim da música")
		}
		return s.selectAutomatic(st, kind, time.Now())
	}
	t, ok := s.trackLocked(id)
	if !ok {
		return Track{}, errors.New("áudio ausente na biblioteca")
	}
	if onlyMusic && t.Kind != "music" {
		return Track{}, errors.New("o próximo áudio aguarda o término da música")
	}
	rememberSelection(st, t)
	return t, nil
}

// Locate and bind the upcoming song once, including GRADE/MAPA placeholders
// and music folders. Skip intervening jingles/voice clips, but never cross a
// PAUSA: it is a deliberate on-air boundary. The bound song stays the same
// for both its teaser and full playback.
func (s *Store) nextChorusMusic(st *State) (Track, error) {
	if len(st.Queue) < 2 || st.Queue[0].TrackID != "@REFRAO" {
		return Track{}, errors.New("REFRAO: coloque uma música depois do comando na grade")
	}
	var next *Entry
	for i := 1; i < len(st.Queue) && i <= 25; i++ {
		item := &st.Queue[i]
		if item.TrackID == "@PAUSA" || strings.HasPrefix(item.TrackID, readingPrefix) || item.TrackID == "@REFRAO" {
			break
		}
		if item.TrackID == "@MUSICA" {
			next = item
			break
		}
		if strings.HasPrefix(item.TrackID, folderPrefix) {
			if idx := folderIndex(st, item.TrackID); idx >= 0 && st.AudioFolders[idx].Kind == "music" {
				next = item
				break
			}
			continue
		}
		if item.SelectedTrackID != "" {
			if t, ok := s.trackLocked(item.SelectedTrackID); ok && t.Kind == "music" {
				next = item
				break
			}
		}
		if t, ok := s.trackLocked(item.TrackID); ok && t.Kind == "music" {
			next = item
			break
		}
	}
	if next == nil {
		return Track{}, errors.New("REFRAO: não foi encontrada uma próxima música antes da PAUSA; verifique a grade")
	}
	if next.SelectedTrackID != "" {
		if selected, ok := s.trackLocked(next.SelectedTrackID); ok && selected.Kind == "music" {
			if info, e := os.Stat(selected.Path); e == nil && info.Mode().IsRegular() {
				return selected, nil
			}
		}
		next.SelectedTrackID = ""
	}
	var t Track
	var err error
	switch {
	case next.TrackID == "@MUSICA":
		t, err = s.selectAutomatic(st, "music", time.Now())
	case strings.HasPrefix(next.TrackID, folderPrefix):
		t, err = s.selectFolder(st, next.TrackID, true, time.Now())
	default:
		var ok bool
		t, ok = s.trackLocked(next.TrackID)
		if !ok || t.Kind != "music" {
			return Track{}, errors.New("REFRAO: o item seguinte precisa ser uma música, @MUSICA ou pasta musical")
		}
	}
	if err != nil {
		return Track{}, fmt.Errorf("REFRAO: seleção antecipada da música falhou: %w", err)
	}
	if t.Kind != "music" {
		return Track{}, errors.New("REFRAO: a pasta seguinte não está cadastrada como música")
	}
	if info, e := os.Stat(t.Path); e != nil || !info.Mode().IsRegular() {
		return Track{}, errors.New("REFRAO: arquivo da música seguinte indisponível no computador")
	}
	if next.TrackID == "@MUSICA" || strings.HasPrefix(next.TrackID, folderPrefix) {
		next.SelectedTrackID = t.ID
	}
	return t, nil
}
