package main

import (
	"context"
	"encoding/json"
	"errors"
	"io"
	"math"
	"net/http"
	"net/url"
	"sync"
	"time"
	_ "time/tzdata" // Windows does not necessarily have an IANA timezone database.
)

const weatherTimezone = "America/Sao_Paulo"

var weatherLocation = func() *time.Location {
	l, err := time.LoadLocation(weatherTimezone)
	if err != nil {
		panic(err)
	}
	return l
}()

type WeatherReport struct {
	City        string   `json:"city"`
	Temperature *float64 `json:"temperature"`
	Minimum     *float64 `json:"minimum"`
	Maximum     *float64 `json:"maximum"`
	Code        *int     `json:"code"`
	IsDay       bool     `json:"isDay"`
	ObservedAt  string   `json:"observedAt"`
	UpdatedAt   string   `json:"updatedAt"`
	Date        string   `json:"date"`
	Status      string   `json:"status"`
	Note        string   `json:"note"`
	Source      string   `json:"source"`
}

type weatherPayload struct {
	Latitude     float64 `json:"latitude"`
	Longitude    float64 `json:"longitude"`
	Timezone     string  `json:"timezone"`
	CurrentUnits struct {
		Temperature string `json:"temperature_2m"`
	} `json:"current_units"`
	Current struct {
		Time        string   `json:"time"`
		Temperature *float64 `json:"temperature_2m"`
		Code        *int     `json:"weather_code"`
		IsDay       *int     `json:"is_day"`
	} `json:"current"`
	DailyUnits struct {
		Minimum string `json:"temperature_2m_min"`
		Maximum string `json:"temperature_2m_max"`
	} `json:"daily_units"`
	Daily struct {
		Time    []string   `json:"time"`
		Minimum []*float64 `json:"temperature_2m_min"`
		Maximum []*float64 `json:"temperature_2m_max"`
	} `json:"daily"`
}

// This cache has its own mutex. No playout, store or scheduling lock is held
// during a weather request. The upstream is queried at most once per 10 minutes;
// failures retry after a minute. A canceled request cannot stall audio routes.
type WeatherService struct {
	mu        sync.Mutex
	client    *http.Client
	publicURL string // Tests can use a local upstream, never a user-supplied URL.
	paidURL   string
	key       string
	payload   *weatherPayload
	fetched   time.Time
	retryAt   time.Time
	failed    bool
}

func weatherBase(now time.Time) WeatherReport {
	return WeatherReport{City: "São João do Sul · SC", Source: "Open-Meteo", Date: now.In(weatherLocation).Format("2006-01-02"), Status: "unavailable", Note: "Tempo indisponível · verifique a internet"}
}

func weatherTemperature(v *float64) bool {
	return v != nil && !math.IsNaN(*v) && !math.IsInf(*v, 0) && *v >= -90 && *v <= 65
}

func weatherObserved(p *weatherPayload) (time.Time, error) {
	return time.ParseInLocation("2006-01-02T15:04", p.Current.Time, weatherLocation)
}

func (s *WeatherService) get(ctx context.Context, now time.Time, key string) WeatherReport {
	s.mu.Lock()
	defer s.mu.Unlock()
	if key != s.key {
		s.key, s.payload, s.retryAt, s.failed = key, nil, time.Time{}, false
	}
	if !now.Before(s.retryAt) {
		p, err := s.fetch(ctx, now, key)
		if err != nil {
			s.failed = true
			s.retryAt = now.Add(time.Minute)
		} else {
			s.payload, s.fetched, s.failed = p, now, false
			s.retryAt = now.Add(10 * time.Minute)
		}
	}
	r := weatherBase(now)
	if s.payload == nil {
		return r
	}
	observed, err := weatherObserved(s.payload)
	if err != nil || now.Sub(observed) > 2*time.Hour || observed.After(now.Add(30*time.Minute)) || now.Sub(s.fetched) > 2*time.Hour {
		return r
	}
	p := s.payload
	r.Temperature, r.Code, r.IsDay = p.Current.Temperature, p.Current.Code, p.Current.IsDay != nil && *p.Current.IsDay == 1
	r.ObservedAt, r.UpdatedAt = observed.Format(time.RFC3339), s.fetched.Format(time.RFC3339)
	r.Status, r.Note = "ok", ""
	if s.failed || now.Sub(observed) > 45*time.Minute {
		r.Status, r.Note = "stale", "Sem atualização · última consulta disponível"
	}
	// The two forecast dates allow crossing midnight while honoring the cache.
	// Never show yesterday's extremes under today's date or replace null by 0.
	for i, date := range p.Daily.Time {
		if date == r.Date && i < len(p.Daily.Minimum) && i < len(p.Daily.Maximum) && p.DailyUnits.Minimum == "°C" && p.DailyUnits.Maximum == "°C" {
			low, high := p.Daily.Minimum[i], p.Daily.Maximum[i]
			if weatherTemperature(low) && weatherTemperature(high) && *low <= *high {
				r.Minimum, r.Maximum = low, high
			}
			break
		}
	}
	return r
}

func (s *WeatherService) fetch(ctx context.Context, now time.Time, key string) (*weatherPayload, error) {
	endpoint := s.publicURL
	if endpoint == "" {
		endpoint = "https://api.open-meteo.com/v1/forecast"
	}
	if key != "" {
		endpoint = s.paidURL
		if endpoint == "" {
			endpoint = "https://customer-api.open-meteo.com/v1/forecast"
		}
	}
	u, err := url.Parse(endpoint)
	if err != nil {
		return nil, errors.New("endereço do tempo indisponível")
	}
	q := u.Query()
	q.Set("latitude", "-29.2233")
	q.Set("longitude", "-49.8100")
	q.Set("current", "temperature_2m,weather_code,is_day")
	q.Set("daily", "temperature_2m_min,temperature_2m_max")
	q.Set("temperature_unit", "celsius")
	q.Set("timezone", weatherTimezone)
	q.Set("forecast_days", "2")
	if key != "" {
		q.Set("apikey", key)
	}
	u.RawQuery = q.Encode()
	ctx, cancel := context.WithTimeout(ctx, 8*time.Second)
	defer cancel()
	req, err := http.NewRequestWithContext(ctx, http.MethodGet, u.String(), nil)
	if err != nil {
		return nil, errors.New("consulta do tempo indisponível")
	}
	req.Header.Set("User-Agent", "CatarinaAutomacao/"+version)
	client := s.client
	if client == nil {
		client = &http.Client{Timeout: 8 * time.Second}
	}
	resp, err := client.Do(req)
	if err != nil {
		return nil, errors.New("sem conexão com o serviço de tempo")
	}
	defer resp.Body.Close()
	if resp.StatusCode != http.StatusOK {
		return nil, errors.New("serviço de tempo indisponível")
	}
	var p weatherPayload
	if err = json.NewDecoder(io.LimitReader(resp.Body, 256<<10)).Decode(&p); err != nil {
		return nil, errors.New("resposta do tempo inválida")
	}
	observed, err := weatherObserved(&p)
	if err != nil || p.Timezone != weatherTimezone || math.Abs(p.Latitude+29.2233) > .3 || math.Abs(p.Longitude+49.8100) > .3 || p.CurrentUnits.Temperature != "°C" || !weatherTemperature(p.Current.Temperature) || observed.After(now.Add(30*time.Minute)) || now.Sub(observed) > 2*time.Hour {
		return nil, errors.New("dados do tempo ausentes ou antigos")
	}
	return &p, nil
}

func (a *App) weatherInfo(w http.ResponseWriter, r *http.Request) {
	now := time.Now()
	key, err := a.store.loadCredential("weather")
	if err != nil {
		result := weatherBase(now)
		result.Note = "Verifique a chave do tempo em Ajustes"
		send(w, result)
		return
	}
	send(w, a.weather.get(r.Context(), now, key))
}
