package main

import (
	"context"
	"crypto/sha256"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"os"
	"strings"
	"time"
)

const smartPrefix = "@SMART:"

func smartCommandTrack(s SmartScript) Track {
	label := "gera novo áudio a cada entrada"
	if s.Policy == "reuse" {
		label = "reutiliza a última gravação"
	}
	kind := "voice"
	if speechDeliveryMode(s.DeliveryMode) == "text" {
		kind = "reading"
	}
	return Track{ID: smartPrefix + s.ID, Code: s.Code, Title: s.Name, Kind: kind, Artist: "Drop inteligente · " + label, BedID: s.BedID}
}

func suggestedSmartCode(name string) string {
	normalized := plainDay(name)
	var b strings.Builder
	for _, r := range normalized {
		if r >= 'A' && r <= 'Z' || r >= '0' && r <= '9' {
			b.WriteRune(r)
		} else if b.Len() > 0 && !strings.HasSuffix(b.String(), "_") {
			b.WriteByte('_')
		}
		if b.Len() >= 27 {
			break
		}
	}
	base := strings.Trim(b.String(), "_")
	if base == "" {
		base = "ROTEIRO"
	}
	return "DROP_" + base
}

// Migrate older saved prompts into addressable grade commands without changing IDs.
func ensureSmartScriptCodes(st *State) bool {
	used := map[string]bool{}
	for _, t := range st.Tracks {
		used[t.Code] = true
	}
	for _, p := range st.AudioFolders {
		used[p.Code] = true
	}
	for _, c := range st.SpeechCommands {
		used[c.Code] = true
	}
	for _, r := range st.Readings {
		used[r.Code] = true
	}
	for _, s := range st.SmartScripts {
		if s.Code != "" {
			used[s.Code] = true
		}
	}
	changed := false
	for i := range st.SmartScripts {
		s := &st.SmartScripts[i]
		if s.Policy == "" {
			s.Policy = "fresh"
			changed = true
		}
		if s.Code != "" {
			continue
		}
		base := suggestedSmartCode(s.Name)
		code := base
		for n := 2; used[code]; n++ {
			suffix := fmt.Sprintf("_%d", n)
			limit := 32 - len(suffix)
			if len(base) > limit {
				code = base[:limit] + suffix
			} else {
				code = base + suffix
			}
		}
		s.Code = code
		used[code] = true
		changed = true
	}
	return changed
}

func smartCommandSignature(script SmartScript, p TTSPreset) string {
	b, _ := json.Marshal(struct {
		Code, Name, Mode, DeliveryMode, Policy, Text, PresetID, Program, BedID, TextProvider string
		Position, ProfileVersion                                                             int
		SearchWeb                                                                            bool
		Voice                                                                                TTSPreset
	}{script.Code, script.Name, script.Mode, speechDeliveryMode(script.DeliveryMode), script.Policy, script.Text, script.PresetID, script.Program, script.BedID, script.TextProvider, script.Position, script.ProfileVersion, script.SearchWeb, p})
	sum := sha256.Sum256(b)
	return hex.EncodeToString(sum[:])
}

func smartNeedsClockMinute(script SmartScript) bool {
	if strings.Contains(script.Text, "{{hora}}") {
		return true
	}
	if script.Mode != "prompt" {
		return false
	}
	lower := strings.ToLower(script.Text)
	return strings.Contains(lower, "horário") || strings.Contains(lower, "horario") || strings.Contains(lower, "hora atual") || strings.Contains(lower, "horas são") || strings.Contains(lower, "diga a hora")
}

// A cached, reusable MP3 is safe only for a script that never changes with the
// grade, live news, date, music, or weather. Context-based announcements must
// be freshly prepared even when their saved policy is "reuse".
func smartNeedsLiveContext(script SmartScript) bool {
	if script.SearchWeb || smartNeedsClockMinute(script) {
		return true
	}
	lower := strings.ToLower(script.Text)
	for _, phrase := range []string{"próxima música", "proxima musica", "refrão", "refrao"} {
		if strings.Contains(lower, phrase) {
			return true
		}
	}
	for _, token := range []string{"data", "ultimas_musicas", "proxima_musica", "artista", "musica", "ano_lancamento", "curiosidade_musical", "informacoes_confirmadas", "temperatura", "minima", "maxima", "condicao"} {
		if hasSpeechToken(script.Text, token) {
			return true
		}
	}
	return false
}

func smartPreparedTrack(st *State, en Entry, at time.Time) (Track, bool) {
	if en.Speech == nil {
		return Track{}, false
	}
	script, ok := findSmartScript(st, strings.TrimPrefix(en.TrackID, smartPrefix))
	if !ok {
		return Track{}, false
	}
	var p TTSPreset
	if speechDeliveryMode(script.DeliveryMode) != "text" {
		var e error
		p, e = smartProgramPreset(st, script, at)
		if e != nil {
			return Track{}, false
		}
	}
	if en.Speech.Signature != smartCommandSignature(script, p) {
		return Track{}, false
	}
	until, e := time.Parse(time.RFC3339Nano, en.Speech.ValidUntil)
	if e != nil || !time.Now().Before(until) {
		return Track{}, false
	}
	if speechDeliveryMode(script.DeliveryMode) == "text" || smartNeedsLiveContext(script) {
		_, _, contextSignature := smartMusicContext(st, en.ID)
		if en.Speech.ContextSignature != contextSignature {
			return Track{}, false
		}
		forTime, e := time.Parse(time.RFC3339Nano, en.Speech.ForTime)
		if e != nil {
			return Track{}, false
		}
		if smartNeedsClockMinute(script) && forTime.Unix()/60 != at.Unix()/60 {
			return Track{}, false
		}
		if strings.Contains(script.Text, "{{data}}") && forTime.Format("2006-01-02") != at.Format("2006-01-02") {
			return Track{}, false
		}
	}
	if speechDeliveryMode(script.DeliveryMode) == "text" && strings.TrimSpace(en.Speech.Text) != "" {
		return Track{ID: en.TrackID, Code: script.Code, Title: "LEITURA AO VIVO · " + script.Name, Kind: "reading", ReadingText: en.Speech.Text, BedID: script.BedID}, true
	}
	for _, t := range st.Tracks {
		if t.ID == en.Speech.TrackID {
			if f, e := os.Stat(t.Path); e == nil && f.Mode().IsRegular() {
				return t, true
			}
		}
	}
	return Track{}, false
}

// Prompt generation and TTS happen behind the existing speech gate. A failed
// request never consumes its queue entry; concurrent reorder/removal is checked
// again when the recording is committed.
func (a *App) prepareSmartEntry(ctx context.Context, entryID string, at time.Time) (Track, *PreparedSpeech, error) {
	if e := a.speech.acquire(ctx); e != nil {
		return Track{}, nil, e
	}
	defer a.speech.release()
	// Quando o roteiro anuncia a proxima musica, escolha o MP3 antes do TTS.
	a.store.mu.Lock()
	var announcesMusic bool
	for _, en := range a.store.state.Queue {
		if en.ID != entryID {
			continue
		}
		if script, ok := findSmartScript(&a.store.state, strings.TrimPrefix(en.TrackID, smartPrefix)); ok {
			lower := strings.ToLower(script.Text)
			announcesMusic = strings.Contains(lower, "{{proxima_musica}}") || strings.Contains(lower, "próxima música") || strings.Contains(lower, "proxima musica") || strings.Contains(lower, "refrão") || strings.Contains(lower, "refrao")
		}
		break
	}
	a.store.mu.Unlock()
	if announcesMusic {
		if err := a.bindNextMusicForAnnouncement(entryID); err != nil {
			return Track{}, nil, err
		}
	}
	snapshot := a.smartSnapshot()
	var en Entry
	found := false
	for _, q := range snapshot.Queue {
		if q.ID == entryID {
			en = q
			found = true
			break
		}
	}
	if !found || !strings.HasPrefix(en.TrackID, smartPrefix) {
		return Track{}, nil, errors.New("drop inteligente saiu da fila")
	}
	script, ok := findSmartScript(&snapshot, strings.TrimPrefix(en.TrackID, smartPrefix))
	if !ok {
		return Track{}, nil, errors.New("prompt do comando não encontrado")
	}
	var preset TTSPreset
	var e error
	if speechDeliveryMode(script.DeliveryMode) != "text" {
		preset, e = smartProgramPreset(&snapshot, script, at)
		if e != nil {
			return Track{}, nil, e
		}
	}
	signature := smartCommandSignature(script, preset)
	_, _, contextSignature := smartMusicContext(&snapshot, entryID)
	if t, ready := smartPreparedTrack(&snapshot, en, at); ready {
		return t, en.Speech, nil
	}
	if speechDeliveryMode(script.DeliveryMode) == "text" {
		draft, err := a.smartDraftForEntry(ctx, snapshot, script, at, entryID)
		if err != nil {
			return Track{}, nil, err
		}
		prepared := &PreparedSpeech{ForTime: at.Format(time.RFC3339Nano), ValidUntil: at.Add(10 * time.Minute).Format(time.RFC3339Nano), Signature: signature, ContextSignature: contextSignature, Text: draft.Text, Source: draft.Source}
		if err := a.store.update(func(st *State) error {
			current, ok := findSmartScript(st, script.ID)
			if !ok || speechDeliveryMode(current.DeliveryMode) != "text" || smartCommandSignature(current, TTSPreset{}) != signature {
				return errors.New("o texto do drop mudou; prepare novamente")
			}
			_, _, latestContext := smartMusicContext(st, entryID)
			if latestContext != contextSignature {
				return errors.New("a próxima música mudou; prepare novamente")
			}
			for j := range st.Queue {
				if st.Queue[j].ID == entryID && st.Queue[j].TrackID == en.TrackID {
					st.Queue[j].Speech = prepared
					return nil
				}
			}
			return errors.New("o drop saiu da fila")
		}); err != nil {
			return Track{}, nil, err
		}
		return Track{ID: en.TrackID, Code: script.Code, Title: "LEITURA AO VIVO · " + script.Name, Kind: "reading", ReadingText: draft.Text, BedID: script.BedID}, prepared, nil
	}
	var t Track
	reuse := false
	if script.Policy == "reuse" && !smartNeedsLiveContext(script) && script.CachedSignature == signature {
		for _, recording := range snapshot.Tracks {
			if recording.ID == script.CachedTrackID && recording.Speech != nil {
				if info, err := os.Stat(recording.Path); err == nil && info.Mode().IsRegular() {
					t = recording
					reuse = true
				}
				break
			}
		}
	}
	if !reuse {
		draft, err := a.smartDraftForEntry(ctx, snapshot, script, at, entryID)
		if err != nil {
			return Track{}, nil, err
		}
		q := SpeechRequest{Provider: preset.Provider, Voice: preset.Voice, Instruction: preset.Instruction, Speed: preset.Speed, Text: draft.Text, Title: "Drop · " + script.Name + " · " + time.Now().Format("15h04"), PresetID: preset.ID, presetName: preset.Name}
		path := speechPath(a.store.dir, q, time.Now())
		if err := a.generateSpeech(ctx, q, path); err != nil {
			os.Remove(path)
			return Track{}, nil, err
		}
		t = trackFromPath(path, "voice")
		t.Title = q.Title
		t.Artist = "Voz sintética · " + q.Provider + " · " + q.Voice
		t.BedID = script.BedID
		t.Speech = &SpeechMetadata{Provider: q.Provider, Voice: q.Voice, PresetID: q.PresetID, PresetName: q.presetName, Text: q.Text, CommandID: script.ID, CommandCode: script.Code, Source: draft.Source}
	}
	until := at.Add(10 * time.Minute)
	if !smartNeedsLiveContext(script) {
		// 'fresh' means each NEW queue entry is a new recording, not that
		// the same prepared entry is generated repeatedly while it waits.
		until = time.Now().Add(10 * 365 * 24 * time.Hour)
	}
	prepared := &PreparedSpeech{TrackID: t.ID, ForTime: at.Format(time.RFC3339Nano), ValidUntil: until.Format(time.RFC3339Nano), Signature: signature, ContextSignature: contextSignature, Text: t.Speech.Text, Source: t.Speech.Source}
	if err := ctx.Err(); err != nil {
		if !reuse {
			os.Remove(t.Path)
		}
		return Track{}, nil, err
	}
	err := a.store.update(func(st *State) error {
		current, ok := findSmartScript(st, script.ID)
		if !ok {
			return errors.New("prompt excluído durante a preparação")
		}
		voice, e := smartProgramPreset(st, current, at)
		if e != nil || smartCommandSignature(current, voice) != signature {
			return errors.New("prompt ou voz alterados; prepare o comando novamente")
		}
		if smartNeedsLiveContext(current) {
			_, _, latestContext := smartMusicContext(st, entryID)
			if latestContext != contextSignature {
				return errors.New("a sequência musical mudou durante a geração; prepare novamente")
			}
		}
		for j := range st.Queue {
			if st.Queue[j].ID != entryID || st.Queue[j].TrackID != en.TrackID {
				continue
			}
			if !reuse {
				st.Tracks = append(st.Tracks, t)
			}
			st.Queue[j].Speech = prepared
			if current.Policy == "reuse" && !smartNeedsLiveContext(current) && !reuse {
				for k := range st.SmartScripts {
					if st.SmartScripts[k].ID == script.ID {
						st.SmartScripts[k].CachedTrackID = t.ID
						st.SmartScripts[k].CachedSignature = signature
						break
					}
				}
			}
			return nil
		}
		return errors.New("o drop saiu da fila durante a geração; nenhum áudio foi inserido")
	})
	if err != nil {
		if !reuse {
			os.Remove(t.Path)
		}
		return Track{}, nil, err
	}
	if !reuse {
		a.store.mu.Lock()
		t, _ = a.store.trackLocked(t.ID)
		a.store.mu.Unlock()
	}
	return t, prepared, nil
}
