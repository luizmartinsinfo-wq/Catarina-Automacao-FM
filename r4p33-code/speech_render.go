package main

import (
	"context"
	"encoding/xml"
	"errors"
	"fmt"
	"html"
	"io"
	"math"
	"net"
	"net/http"
	"net/url"
	"regexp"
	"sort"
	"strconv"
	"strings"
	"time"
	"unicode/utf8"
)

var speechToken = regexp.MustCompile(`\{\{([^{}]+)\}\}`)
var speechTokens = map[string]bool{"hora": true, "data": true, "temperatura": true, "minima": true, "maxima": true, "condicao": true, "noticia": true, "fonte": true, "ultimas_musicas": true, "proxima_musica": true, "artista": true, "musica": true}

// The script receives a spoken Brazilian date, not a numeric 24/10/2026.
// Keeping the prefix ("Neste", "Hoje é") in the user's script avoids an
// unnatural fixed introduction when a program uses the date mid-sentence.
func radioDate(at time.Time) string {
	at = at.In(weatherLocation)
	weekdays := [...]string{"domingo", "segunda-feira", "terça-feira", "quarta-feira", "quinta-feira", "sexta-feira", "sábado"}
	months := [...]string{"janeiro", "fevereiro", "março", "abril", "maio", "junho", "julho", "agosto", "setembro", "outubro", "novembro", "dezembro"}
	return fmt.Sprintf("%s, %d de %s", weekdays[at.Weekday()], at.Day(), months[int(at.Month())-1])
}

func validateSpeechTokens(text string) error {
	for _, m := range speechToken.FindAllStringSubmatch(text, -1) {
		if !speechTokens[m[1]] {
			return fmt.Errorf("campo desconhecido: {{%s}}", m[1])
		}
	}
	clean := speechToken.ReplaceAllString(text, "")
	if strings.Contains(clean, "{{") || strings.Contains(clean, "}}") {
		return errors.New("revise as chaves dos campos automáticos")
	}
	return nil
}
func hasSpeechToken(text, key string) bool { return strings.Contains(text, "{{"+key+"}}") }
func weatherSpokenCondition(code *int) string {
	if code == nil {
		return ""
	}
	switch *code {
	case 0:
		return "céu limpo"
	case 1:
		return "predomínio de sol"
	case 2:
		return "céu parcialmente nublado"
	case 3:
		return "céu nublado"
	case 45, 48:
		return "nevoeiro"
	case 51, 53, 55, 56, 57:
		return "garoa"
	case 61, 63, 65, 66, 67, 80, 81, 82:
		return "chuva"
	case 71, 73, 75, 77, 85, 86:
		return "neve"
	case 95, 96, 99:
		return "trovoadas"
	}
	return ""
}
func spokenTemperature(v *float64) string {
	if v == nil {
		return ""
	}
	// Somente o roteiro TTS recebe temperaturas inteiras; o painel mantém os decimais.
	value := int(math.Round(*v))
	n := strconv.Itoa(value)
	unit := "graus"
	if value == 1 || value == -1 {
		unit = "grau"
	}
	return n + " " + unit
}

func validateFeedURL(raw string) error {
	u, err := url.Parse(raw)
	if err != nil || len(raw) > 2048 || u.Scheme != "https" || u.Hostname() == "" || u.User != nil || u.Fragment != "" || (u.Port() != "" && u.Port() != "443") {
		return errors.New("informe um endereço HTTPS público de um feed RSS ou Atom, sem usuário e senha")
	}
	host := strings.ToLower(u.Hostname())
	if host == "localhost" || strings.HasSuffix(host, ".localhost") || strings.HasSuffix(host, ".local") {
		return errors.New("o feed deve ser de uma fonte pública")
	}
	if ip := net.ParseIP(host); ip != nil && !publicNewsIP(ip) {
		return errors.New("o feed deve ser de uma fonte pública")
	}
	return nil
}
func publicNewsIP(ip net.IP) bool {
	return ip.IsGlobalUnicast() && !ip.IsPrivate() && !ip.IsLoopback() && !ip.IsLinkLocalUnicast() && !ip.IsUnspecified()
}
func newsHTTPClient() *http.Client {
	dialer := &net.Dialer{Timeout: 6 * time.Second}
	transport := &http.Transport{IdleConnTimeout: 90 * time.Second, MaxIdleConns: 8, TLSHandshakeTimeout: 5 * time.Second, ResponseHeaderTimeout: 6 * time.Second, DialContext: func(ctx context.Context, network, address string) (net.Conn, error) {
		host, port, err := net.SplitHostPort(address)
		if err != nil {
			return nil, err
		}
		ips, err := net.DefaultResolver.LookupIPAddr(ctx, host)
		if err != nil || len(ips) == 0 {
			return nil, errors.New("fonte RSS indisponível")
		}
		for _, ip := range ips {
			if !publicNewsIP(ip.IP) {
				return nil, errors.New("a fonte RSS não é pública")
			}
		}
		var last error
		for _, ip := range ips {
			conn, e := dialer.DialContext(ctx, network, net.JoinHostPort(ip.IP.String(), port))
			if e == nil {
				return conn, nil
			}
			last = e
		}
		return nil, last
	}}
	return &http.Client{Timeout: 8 * time.Second, Transport: transport, CheckRedirect: func(req *http.Request, via []*http.Request) error {
		if len(via) >= 3 {
			return errors.New("redirecionamentos demais no feed")
		}
		return validateFeedURL(req.URL.String())
	}}
}

var publicFeedClient = newsHTTPClient()

type NewsHeadline struct {
	Title       string    `json:"title"`
	Source      string    `json:"source"`
	Link        string    `json:"link"`
	PublishedAt time.Time `json:"publishedAt"`
}

var newsHTMLTag = regexp.MustCompile(`(?s)<[^>]*>`)

func plainHeadline(s string) string {
	return strings.Join(strings.Fields(html.UnescapeString(newsHTMLTag.ReplaceAllString(s, " "))), " ")
}
func newsDate(raw string) (time.Time, error) {
	for _, layout := range []string{time.RFC3339Nano, time.RFC1123Z, time.RFC1123, time.RFC822Z, time.RFC822, "Mon, 2 Jan 2006 15:04:05 -0700", "Mon, 2 Jan 2006 15:04:05 MST"} {
		if t, e := time.Parse(layout, strings.TrimSpace(raw)); e == nil {
			return t, nil
		}
	}
	return time.Time{}, errors.New("data da manchete inválida")
}
func parseNewsFeed(data []byte, c SpeechCommand, now time.Time) (NewsHeadline, error) {
	var feed struct {
		XMLName xml.Name
		Channel struct {
			Items []struct {
				Title  string `xml:"title"`
				Link   string `xml:"link"`
				Date   string `xml:"pubDate"`
				DCDate string `xml:"date"`
			} `xml:"item"`
		} `xml:"channel"`
		Entries []struct {
			Title     string `xml:"title"`
			Published string `xml:"published"`
			Updated   string `xml:"updated"`
			Links     []struct {
				Href string `xml:"href,attr"`
				Rel  string `xml:"rel,attr"`
			} `xml:"link"`
		} `xml:"entry"`
	}
	if err := xml.Unmarshal(data, &feed); err != nil {
		return NewsHeadline{}, errors.New("a fonte não retornou um RSS ou Atom válido")
	}
	items := []NewsHeadline{}
	add := func(title, link, date string) {
		t, e := newsDate(date)
		title = plainHeadline(title)
		if e == nil && title != "" && utf8.RuneCountInString(title) <= 600 && t.After(now.Add(-time.Duration(c.MaxAgeHours)*time.Hour)) && !t.After(now.Add(5*time.Minute)) {
			u, e := url.Parse(link)
			if e != nil || u.User != nil || (u.Scheme != "https" && u.Scheme != "http") {
				link = ""
			}
			items = append(items, NewsHeadline{Title: title, Link: link, Source: c.SourceName, PublishedAt: t})
		}
	}
	if feed.XMLName.Local == "rss" {
		for i, item := range feed.Channel.Items {
			if i >= 200 {
				break
			}
			date := item.Date
			if date == "" {
				date = item.DCDate
			}
			add(item.Title, item.Link, date)
		}
	} else if feed.XMLName.Local == "feed" {
		for i, item := range feed.Entries {
			if i >= 200 {
				break
			}
			date := item.Published
			if date == "" {
				date = item.Updated
			}
			link := ""
			for _, l := range item.Links {
				if l.Rel == "" || l.Rel == "alternate" {
					link = l.Href
					break
				}
			}
			add(item.Title, link, date)
		}
	}
	if len(items) == 0 {
		return NewsHeadline{}, errors.New("nenhuma manchete com data válida dentro da validade configurada; confira o feed")
	}
	sort.SliceStable(items, func(i, j int) bool { return items[i].PublishedAt.After(items[j].PublishedAt) })
	return items[0], nil
}
func (a *App) fetchHeadline(ctx context.Context, c SpeechCommand, now time.Time) (NewsHeadline, error) {
	if err := validateFeedURL(c.FeedURL); err != nil {
		return NewsHeadline{}, err
	}
	ctx, cancel := context.WithTimeout(ctx, 8*time.Second)
	defer cancel()
	req, e := http.NewRequestWithContext(ctx, "GET", c.FeedURL, nil)
	if e != nil {
		return NewsHeadline{}, errors.New("endereço RSS inválido")
	}
	req.Header.Set("User-Agent", "CatarinaAutomacao/"+version)
	req.Header.Set("Accept", "application/rss+xml, application/atom+xml, application/xml, text/xml")
	client := a.speech.newsClient
	if client == nil {
		client = publicFeedClient
	}
	resp, e := client.Do(req)
	if e != nil {
		return NewsHeadline{}, errors.New("não foi possível consultar a fonte RSS")
	}
	defer resp.Body.Close()
	if resp.StatusCode != 200 {
		return NewsHeadline{}, fmt.Errorf("a fonte RSS respondeu HTTP %d", resp.StatusCode)
	}
	data, e := io.ReadAll(io.LimitReader(resp.Body, (1<<20)+1))
	if e != nil || len(data) > 1<<20 {
		return NewsHeadline{}, errors.New("feed incompleto ou maior que 1 MB")
	}
	return parseNewsFeed(data, c, now)
}

type SpeechPlan struct {
	Request          SpeechRequest `json:"-"`
	Text             string        `json:"text"`
	Voice            string        `json:"voice"`
	PresetName       string        `json:"presetName"`
	Provider         string        `json:"provider"`
	Source           string        `json:"source"`
	ForTime          time.Time     `json:"forTime"`
	ValidUntil       time.Time     `json:"validUntil"`
	Signature        string        `json:"-"`
	ContextSignature string        `json:"-"`
}

func (a *App) renderSpeechPlan(ctx context.Context, ref string, at, now time.Time, entryIDs ...string) (SpeechPlan, error) {
	a.store.mu.Lock()
	c, p, signature, err := speechSelection(&a.store.state, ref, at)
	a.store.mu.Unlock()
	if err != nil {
		return SpeechPlan{}, err
	}
	values := map[string]string{"hora": clockPhrase(at), "data": radioDate(at), "fonte": c.SourceName}
	contextSignature := ""
	if hasSpeechToken(c.Text, "ultimas_musicas") || hasSpeechToken(c.Text, "proxima_musica") || hasSpeechToken(c.Text, "artista") || hasSpeechToken(c.Text, "musica") {
		entryID := ""
		if len(entryIDs) > 0 {
			entryID = entryIDs[0]
		}
		snapshot := a.smartSnapshot()
		previous, next, signature := smartMusicContext(&snapshot, entryID)
		contextSignature = signature
		artist, title := smartArtistSong(next)
		if (hasSpeechToken(c.Text, "proxima_musica") || hasSpeechToken(c.Text, "artista") || hasSpeechToken(c.Text, "musica")) && next.ID == "" {
			return SpeechPlan{}, errors.New("nenhuma proxima musica identificada antes da PAUSA; revise a grade")
		}
		values["ultimas_musicas"], values["proxima_musica"], values["artista"], values["musica"] = previous, smartName(next), artist, title
	}
	// A time-independent command is a single recording for its queue entry.
	// Never re-synthesize it on every refresh or after an arbitrary two hours;
	// signatures and file existence still invalidate genuinely changed content.
	expires := now.Add(10 * 365 * 24 * time.Hour)
	if hasSpeechToken(c.Text, "hora") {
		expires = at.Truncate(time.Minute).Add(time.Minute)
	}
	for _, token := range []string{"temperatura", "minima", "maxima", "condicao"} {
		if hasSpeechToken(c.Text, token) {
			key, e := a.store.loadCredential("weather")
			if e != nil {
				return SpeechPlan{}, errors.New("confira a chave do tempo em Ajustes")
			}
			report := a.weather.get(ctx, now, key)
			if report.Status != "ok" || report.Date != at.In(weatherLocation).Format("2006-01-02") {
				return SpeechPlan{}, errors.New("tempo sem atualização: locução não gerada; confira a conexão e o painel do tempo")
			}
			values["temperatura"], values["minima"], values["maxima"], values["condicao"] = spokenTemperature(report.Temperature), spokenTemperature(report.Minimum), spokenTemperature(report.Maximum), weatherSpokenCondition(report.Code)
			if now.Add(10 * time.Minute).Before(expires) {
				expires = now.Add(10 * time.Minute)
			}
			break
		}
	}
	source := ""
	if hasSpeechToken(c.Text, "noticia") {
		if c.NewsMode == "rss" {
			news, e := a.fetchHeadline(ctx, c, now)
			if e != nil {
				return SpeechPlan{}, e
			}
			values["noticia"] = news.Title + ". Fonte: " + news.Source + "."
			source = news.Source
			if news.Link != "" {
				source += " · " + news.Link
			}
			limit := news.PublishedAt.Add(time.Duration(c.MaxAgeHours) * time.Hour)
			if limit.Before(expires) {
				expires = limit
			}
			if now.Add(5 * time.Minute).Before(expires) {
				expires = now.Add(5 * time.Minute)
			}
		} else {
			if strings.TrimSpace(c.NewsText) == "" {
				return SpeechPlan{}, errors.New("cadastre o texto da notícia ou escolha uma fonte RSS no comando")
			}
			values["noticia"] = strings.TrimSpace(c.NewsText)
			source = c.SourceName
			if source != "" {
				values["noticia"] += " Fonte: " + source + "."
			}
		}
	}
	var missing string
	text := speechToken.ReplaceAllStringFunc(c.Text, func(token string) string {
		key := strings.TrimSuffix(strings.TrimPrefix(token, "{{"), "}}")
		v := values[key]
		if v == "" {
			missing = key
		}
		return v
	})
	if missing != "" {
		return SpeechPlan{}, fmt.Errorf("dado indisponível: %s; nenhum valor foi inventado", missing)
	}
	if utf8.RuneCountInString(text) > 4000 {
		return SpeechPlan{}, errors.New("a locução pronta ultrapassa 4.000 caracteres; reduza o roteiro")
	}
	title := speechTitle(c.Name+" · "+at.Format("02-01 15:04"), text)
	q := SpeechRequest{Title: title, Text: text, Provider: p.Provider, Voice: p.Voice, Instruction: p.Instruction, Speed: p.Speed, PresetID: p.ID, presetName: p.Name}
	return SpeechPlan{Request: q, Text: text, Voice: p.Voice, Provider: p.Provider, PresetName: p.Name, Source: source, ForTime: at, ValidUntil: expires, Signature: signature, ContextSignature: contextSignature}, nil
}
