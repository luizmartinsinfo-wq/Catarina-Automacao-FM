package main

import (
	"context"
	"errors"
	"fmt"
	"net/http"
	"os"
	"strings"
	"sync"
	"time"
)

// All network and synthesis work happens outside the cadastro/playout mutex.
// Concurrent warmup, manual preparation and take requests share one gate and
// recheck the durable entry cache after acquiring it.
type SpeechService struct {
	once       sync.Once
	gate       chan struct{}
	newsClient *http.Client
}

func (s *SpeechService) acquire(ctx context.Context) error {
	s.once.Do(func() { s.gate = make(chan struct{}, 1) })
	select {
	case s.gate <- struct{}{}:
		return nil
	case <-ctx.Done():
		return ctx.Err()
	}
}
func (s *SpeechService) release() { <-s.gate }
func preparedSpeechTrack(st *State, en Entry, at, now time.Time) (Track, bool) {
	p := en.Speech
	if p == nil {
		return Track{}, false
	}
	c, _, signature, e := speechSelection(st, en.TrackID, at)
	if e != nil || signature != p.Signature {
		return Track{}, false
	}
	until, e := time.Parse(time.RFC3339Nano, p.ValidUntil)
	if e != nil || !now.Before(until) || !at.Before(until) {
		return Track{}, false
	}
	forTime, e := time.Parse(time.RFC3339Nano, p.ForTime)
	if e != nil {
		return Track{}, false
	}
	if hasSpeechToken(c.Text, "hora") && forTime.Unix()/60 != at.Unix()/60 {
		return Track{}, false
	}
	if hasSpeechToken(c.Text, "data") && forTime.Format("2006-01-02") != at.Format("2006-01-02") {
		return Track{}, false
	}
	if p.ContextSignature != "" {
		_, _, current := smartMusicContext(st, en.ID)
		if current != p.ContextSignature {
			return Track{}, false
		}
	}
	if speechDeliveryMode(c.DeliveryMode) == "text" && strings.TrimSpace(p.Text) != "" {
		return Track{ID: en.TrackID, Code: c.Code, Title: "LEITURA AO VIVO · " + c.Name, Kind: "reading", ReadingText: p.Text, BedID: c.BedID}, true
	}
	for _, t := range st.Tracks {
		if t.ID == p.TrackID {
			if f, e := os.Stat(t.Path); e == nil && f.Mode().IsRegular() {
				return t, true
			}
		}
	}
	return Track{}, false
}
func (a *App) commandEntry(id string) (Entry, bool) {
	a.store.mu.Lock()
	defer a.store.mu.Unlock()
	for _, en := range a.store.state.Queue {
		if en.ID == id {
			return en, true
		}
	}
	return Entry{}, false
}
func (a *App) prepareSpeechEntry(ctx context.Context, entryID string, at time.Time) (Track, *PreparedSpeech, error) {
	if err := a.speech.acquire(ctx); err != nil {
		return Track{}, nil, err
	}
	defer a.speech.release()
	// Dynamic music must be resolved before writing the TTS words so that the
	// announced title is the same recording used by @REFRAO and by playout.
	a.store.mu.Lock()
	initial, found := Entry{}, false
	for _, candidate := range a.store.state.Queue {
		if candidate.ID == entryID {
			initial, found = candidate, true
			break
		}
	}
	needsMusicBinding := false
	if found {
		if i := speechIndex(&a.store.state, initial.TrackID); i >= 0 {
			words := a.store.state.SpeechCommands[i].Text
			needsMusicBinding = hasSpeechToken(words, "proxima_musica") || hasSpeechToken(words, "artista") || hasSpeechToken(words, "musica")
		}
	}
	a.store.mu.Unlock()
	if needsMusicBinding {
		if err := a.bindNextMusicForAnnouncement(entryID); err != nil {
			return Track{}, nil, err
		}
	}
	// A retry across a minute boundary must render fresh words, never replay an
	// already expired announcement. A caller warming a future minute keeps it.
	for attempt := 0; attempt < 2; attempt++ {
		now := time.Now()
		if at.Before(now) {
			at = now
		}
		en, ok := a.commandEntry(entryID)
		if !ok {
			return Track{}, nil, errors.New("o comando saiu da fila durante a preparação")
		}
		a.store.mu.Lock()
		cached, ready := preparedSpeechTrack(&a.store.state, en, at, now)
		a.store.mu.Unlock()
		if ready {
			return cached, en.Speech, nil
		}
		plan, err := a.renderSpeechPlan(ctx, en.TrackID, at, now, entryID)
		if err != nil {
			return Track{}, nil, err
		}
		if speechDeliveryMode(a.speechCommandMode(en.TrackID)) == "text" {
			prepared := &PreparedSpeech{ForTime: at.Format(time.RFC3339Nano), ValidUntil: plan.ValidUntil.Format(time.RFC3339Nano), Signature: plan.Signature, ContextSignature: plan.ContextSignature, Text: plan.Text, Source: plan.Source}
			if e := a.store.update(func(st *State) error {
				c, _, signature, e := speechSelection(st, en.TrackID, at)
				if e != nil || speechDeliveryMode(c.DeliveryMode) != "text" || signature != plan.Signature {
					return errors.New("o comando foi alterado; prepare novamente")
				}
				if plan.ContextSignature != "" {
					_, _, current := smartMusicContext(st, entryID)
					if current != plan.ContextSignature {
						return errors.New("a proxima musica mudou; prepare novamente")
					}
				}
				for j := range st.Queue {
					if st.Queue[j].ID == entryID && st.Queue[j].TrackID == en.TrackID {
						st.Queue[j].Speech = prepared
						return nil
					}
				}
				return errors.New("o texto saiu da fila")
			}); e != nil {
				return Track{}, nil, e
			}
			return Track{ID: en.TrackID, Title: "LEITURA AO VIVO", Kind: "reading", ReadingText: plan.Text}, prepared, nil
		}
		path := speechPath(a.store.dir, plan.Request, now)
		if err = a.generateSpeech(ctx, plan.Request, path); err != nil {
			os.Remove(path)
			return Track{}, nil, err
		}
		if !time.Now().Before(plan.ValidUntil) {
			os.Remove(path)
			if attempt == 0 && at.Sub(now) < time.Second {
				at = time.Now()
				continue
			}
			return Track{}, nil, errors.New("os dados mudaram durante a geração; prepare novamente")
		}
		t := trackFromPath(path, "voice")
		a.store.mu.Lock()
		i := speechIndex(&a.store.state, en.TrackID)
		var c SpeechCommand
		if i >= 0 {
			c = a.store.state.SpeechCommands[i]
		}
		a.store.mu.Unlock()
		if c.Type == "noticia" {
			t.Kind = "news"
		}
		t.Title = plan.Request.Title
		t.Artist = "Voz sintética · " + plan.Provider + " · " + plan.Voice
		t.BedID = c.BedID
		t.Speech = &SpeechMetadata{Provider: plan.Provider, Voice: plan.Voice, PresetID: plan.Request.PresetID, PresetName: plan.PresetName, Text: plan.Text, CommandID: c.ID, CommandCode: c.Code, Source: plan.Source}
		prepared := &PreparedSpeech{TrackID: t.ID, ForTime: at.Format(time.RFC3339Nano), ValidUntil: plan.ValidUntil.Format(time.RFC3339Nano), Signature: plan.Signature, ContextSignature: plan.ContextSignature, Text: plan.Text, Source: plan.Source}
		if e := ctx.Err(); e != nil {
			os.Remove(path)
			return Track{}, nil, e
		}
		err = a.store.update(func(st *State) error {
			_, _, signature, e := speechSelection(st, en.TrackID, at)
			if e != nil || signature != plan.Signature {
				return errors.New("o comando ou locutor mudou durante a geração; prepare novamente")
			}
			if plan.ContextSignature != "" {
				_, _, current := smartMusicContext(st, entryID)
				if current != plan.ContextSignature {
					return errors.New("a proxima musica mudou durante a geracao; prepare novamente")
				}
			}
			for j := range st.Queue {
				if st.Queue[j].ID == entryID && st.Queue[j].TrackID == en.TrackID {
					st.Tracks = append(st.Tracks, t)
					st.Queue[j].Speech = prepared
					return nil
				}
			}
			return errors.New("o comando saiu da fila; a programação foi preservada")
		})
		if err != nil {
			os.Remove(path)
			return Track{}, nil, err
		}
		a.store.mu.Lock()
		t, _ = a.store.trackLocked(t.ID)
		a.store.mu.Unlock()
		return t, prepared, nil
	}
	return Track{}, nil, errors.New("não foi possível preparar a locução")
}
func (a *App) speechCommandMode(ref string) string {
	a.store.mu.Lock()
	defer a.store.mu.Unlock()
	i := speechIndex(&a.store.state, ref)
	if i < 0 {
		return "auto"
	}
	return speechDeliveryMode(a.store.state.SpeechCommands[i].DeliveryMode)
}
func (a *App) prepareSpeechCommand(w http.ResponseWriter, r *http.Request) {
	if !a.requireLease(w, r) {
		return
	}
	var q struct {
		EntryID string `json:"entryId"`
		At      string `json:"at"`
	}
	if !decode(w, r, &q) {
		return
	}
	at := time.Now()
	if q.At != "" {
		parsed, e := time.Parse(time.RFC3339Nano, q.At)
		if e != nil || parsed.Before(at.Add(-time.Minute)) || parsed.After(at.Add(15*time.Minute)) {
			fail(w, errors.New("prepare para agora ou para os próximos 15 minutos"), 400)
			return
		}
		at = parsed.In(time.Local)
	}
	entry, found := a.commandEntry(q.EntryID)
	if !found {
		fail(w, errors.New("comando não encontrado na fila"), 404)
		return
	}
	// Smart drops run two sequential provider operations: drafting the words
	// and synthesizing their audio. Their combined deadline must cover both.
	limit := 125 * time.Second
	if strings.HasPrefix(entry.TrackID, smartPrefix) {
		limit = 250 * time.Second
	}
	ctx, cancel := context.WithTimeout(r.Context(), limit)
	defer cancel()
	var t Track
	var p *PreparedSpeech
	var e error
	if strings.HasPrefix(entry.TrackID, smartPrefix) {
		t, p, e = a.prepareSmartEntry(ctx, q.EntryID, at)
	} else {
		t, p, e = a.prepareSpeechEntry(ctx, q.EntryID, at)
	}
	if e != nil {
		fail(w, e, 409)
		return
	}
	send(w, map[string]any{"track": t, "prepared": p})
}
func (a *App) previewSpeechCommand(w http.ResponseWriter, r *http.Request) {
	var q struct {
		ID string `json:"id"`
	}
	if !decode(w, r, &q) {
		return
	}
	now := time.Now()
	plan, e := a.renderSpeechPlan(r.Context(), speechPrefix+q.ID, now, now)
	if e != nil {
		fail(w, e, 400)
		return
	}
	send(w, plan)
}
func (a *App) generateSpeechCommand(w http.ResponseWriter, r *http.Request) {
	var q struct {
		ID string `json:"id"`
	}
	if !decode(w, r, &q) {
		return
	}
	if a.speechCommandMode(speechPrefix+q.ID) == "text" {
		fail(w, errors.New("este comando foi configurado somente para texto; altere o modo para gerar voz"), 409)
		return
	}
	ctx, cancel := context.WithTimeout(r.Context(), 125*time.Second)
	defer cancel()
	if e := a.speech.acquire(ctx); e != nil {
		fail(w, e, 409)
		return
	}
	defer a.speech.release()
	now := time.Now()
	plan, e := a.renderSpeechPlan(ctx, speechPrefix+q.ID, now, now)
	if e != nil {
		fail(w, e, 400)
		return
	}
	path := speechPath(a.store.dir, plan.Request, now)
	if e = a.generateSpeech(ctx, plan.Request, path); e != nil {
		os.Remove(path)
		fail(w, e, 400)
		return
	}
	// Manual generation creates a regular recording. It is intentionally fixed;
	// reusable @TTS commands always prepare their own time-sensitive execution.
	a.store.mu.Lock()
	ci := speechIndex(&a.store.state, speechPrefix+q.ID)
	var command SpeechCommand
	if ci >= 0 {
		command = a.store.state.SpeechCommands[ci]
	}
	a.store.mu.Unlock()
	t := trackFromPath(path, "voice")
	if command.Type == "noticia" {
		t.Kind = "news"
	}
	t.Title = plan.Request.Title
	t.Artist = "Voz sintética · " + plan.Provider + " · " + plan.Voice
	t.BedID = command.BedID
	t.Speech = &SpeechMetadata{Provider: plan.Provider, Voice: plan.Voice, PresetID: plan.Request.PresetID, PresetName: plan.PresetName, Text: plan.Text, CommandID: command.ID, CommandCode: command.Code, Source: plan.Source}
	e = a.store.update(func(st *State) error {
		_, _, signature, err := speechSelection(st, speechPrefix+q.ID, now)
		if err != nil || signature != plan.Signature {
			return errors.New("o comando mudou durante a geração; tente novamente")
		}
		st.Tracks = append(st.Tracks, t)
		return nil
	})
	if e != nil {
		os.Remove(path)
		fail(w, e, 500)
		return
	}
	a.store.mu.Lock()
	t, _ = a.store.trackLocked(t.ID)
	a.store.mu.Unlock()
	send(w, map[string]any{"track": t, "text": plan.Text, "source": plan.Source, "note": fmt.Sprintf("Áudio fixo gerado às %s; use o comando TTS para atualizar os dados ao executar.", now.Format("15:04"))})
}
