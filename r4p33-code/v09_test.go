package main

import (
	"context"
	"encoding/json"
	"fmt"
	"io"
	"net/http"
	"net/http/httptest"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

type weatherTransport func(*http.Request) (*http.Response, error)

func (fn weatherTransport) RoundTrip(r *http.Request) (*http.Response, error) { return fn(r) }

func weatherFixture(now time.Time) string {
	return fmt.Sprintf(`{"latitude":-29.22,"longitude":-49.81,"timezone":"America/Sao_Paulo","current_units":{"temperature_2m":"°C"},"current":{"time":%q,"temperature_2m":22.4,"weather_code":3,"is_day":1},"daily_units":{"temperature_2m_min":"°C","temperature_2m_max":"°C"},"daily":{"time":[%q,%q],"temperature_2m_min":[16.2,17.3],"temperature_2m_max":[25.8,28.6]}}`, now.In(weatherLocation).Format("2006-01-02T15:04"), now.In(weatherLocation).Format("2006-01-02"), now.In(weatherLocation).AddDate(0, 0, 1).Format("2006-01-02"))
}

func weatherResponse(status int, body string) *http.Response {
	return &http.Response{StatusCode: status, Body: io.NopCloser(strings.NewReader(body)), Header: make(http.Header)}
}

func TestWeatherContractCityTimezoneAndCustomerKey(t *testing.T) {
	now := time.Date(2026, 10, 24, 15, 0, 0, 0, time.UTC)
	calls := 0
	s := WeatherService{client: &http.Client{Transport: weatherTransport(func(r *http.Request) (*http.Response, error) {
		calls++
		q := r.URL.Query()
		if q.Get("latitude") != "-29.2233" || q.Get("longitude") != "-49.8100" || q.Get("timezone") != weatherTimezone || q.Get("temperature_unit") != "celsius" || q.Get("forecast_days") != "2" || q.Get("current") != "temperature_2m,weather_code,is_day" || q.Get("daily") != "temperature_2m_min,temperature_2m_max" {
			t.Error("wrong city, fields or local forecast day")
		}
		if calls == 1 && (r.URL.Host != "api.open-meteo.com" || q.Has("apikey")) {
			t.Error("public endpoint")
		}
		if calls == 2 && (r.URL.Host != "customer-api.open-meteo.com" || q.Get("apikey") != "FAKE_WEATHER_KEY_FOR_TESTS") {
			t.Error("customer endpoint not selected")
		}
		if r.Header.Get("User-Agent") == "" {
			t.Error("missing app identification")
		}
		return weatherResponse(200, weatherFixture(now)), nil
	})}}
	for _, key := range []string{"", "FAKE_WEATHER_KEY_FOR_TESTS"} {
		r := s.get(context.Background(), now, key)
		if r.Status != "ok" || r.Temperature == nil || *r.Temperature != 22.4 || r.Minimum == nil || *r.Minimum != 16.2 || r.Maximum == nil || *r.Maximum != 25.8 || r.Code == nil || *r.Code != 3 || r.Date != "2026-10-24" || r.City != "São João do Sul · SC" || r.Source != "Open-Meteo" {
			t.Fatalf("missing forecast: %+v", r)
		}
	}
	if calls != 2 {
		t.Fatal("credential change did not invalidate old request cache")
	}
}

func TestWeatherCacheOutageExpiryAndRecovery(t *testing.T) {
	now := time.Date(2026, 10, 24, 15, 0, 0, 0, time.UTC)
	calls, status, observed := 0, 200, now
	s := WeatherService{client: &http.Client{Transport: weatherTransport(func(r *http.Request) (*http.Response, error) {
		calls++
		return weatherResponse(status, weatherFixture(observed)), nil
	})}}
	s.get(context.Background(), now, "")
	s.get(context.Background(), now.Add(9*time.Minute), "")
	if calls != 1 {
		t.Fatal("unnecessary upstream calls")
	}
	status = 503
	r := s.get(context.Background(), now.Add(11*time.Minute), "")
	if calls != 2 || r.Status != "stale" || r.Temperature == nil || r.Minimum == nil {
		t.Fatal("outage lost bounded cached data or was presented as current")
	}
	s.get(context.Background(), now.Add(11*time.Minute+30*time.Second), "")
	if calls != 2 {
		t.Fatal("failure backoff ignored")
	}
	r = s.get(context.Background(), now.Add(121*time.Minute), "")
	if r.Status != "unavailable" || r.Temperature != nil || r.Minimum != nil || r.Maximum != nil {
		t.Fatal("old values still displayed as weather")
	}
	observed, status = now.Add(123*time.Minute), 200
	r = s.get(context.Background(), observed, "")
	if r.Status != "ok" || r.Temperature == nil || r.UpdatedAt != observed.Format(time.RFC3339) {
		t.Fatal("automatic recovery failed")
	}
}

func TestWeatherMidnightUsesCityDateAndNoYesterdayExtremes(t *testing.T) {
	// This is already Oct 25 in UTC but still Oct 24 in São João do Sul.
	now := time.Date(2026, 10, 25, 2, 58, 0, 0, time.UTC)
	s := WeatherService{client: &http.Client{Transport: weatherTransport(func(r *http.Request) (*http.Response, error) {
		return weatherResponse(200, weatherFixture(now)), nil
	})}}
	r := s.get(context.Background(), now, "")
	if r.Date != "2026-10-24" || *r.Minimum != 16.2 {
		t.Fatal("host date used for daily forecast")
	}
	r = s.get(context.Background(), now.Add(5*time.Minute), "")
	if r.Date != "2026-10-25" || r.Minimum == nil || *r.Minimum != 17.3 || *r.Maximum != 28.6 {
		t.Fatal("midnight did not select the new forecast date")
	}
	s.payload.Daily.Time = s.payload.Daily.Time[:1]
	r = s.get(context.Background(), now.Add(6*time.Minute), "")
	if r.Minimum != nil || r.Maximum != nil || r.Temperature == nil {
		t.Fatal("missing new-day extremes were replaced by yesterday's")
	}
}

func TestWeatherMissingInvalidAndZeroValues(t *testing.T) {
	now := time.Date(2026, 10, 24, 15, 0, 0, 0, time.UTC)
	valid := weatherFixture(now)
	for _, body := range []string{
		`{"error":true,"reason":"test error"}`,
		strings.Replace(valid, `"temperature_2m":22.4`, `"temperature_2m":null`, 1),
		strings.ReplaceAll(valid, "°C", "°F"),
		strings.Replace(valid, "-29.22", "-15.00", 1),
		strings.ReplaceAll(valid, weatherTimezone, "UTC"),
		weatherFixture(now.Add(-3 * time.Hour)),
		weatherFixture(now.Add(2 * time.Hour)),
	} {
		s := WeatherService{client: &http.Client{Transport: weatherTransport(func(r *http.Request) (*http.Response, error) {
			return weatherResponse(200, body), nil
		})}}
		if r := s.get(context.Background(), now, ""); r.Status != "unavailable" || r.Temperature != nil {
			t.Fatal("missing or invalid input displayed as real values")
		}
	}
	for _, limits := range []string{`[null,null]`, `[]`, `[40,40]`} {
		body := strings.Replace(valid, `"temperature_2m_min":[16.2,17.3]`, `"temperature_2m_min":`+limits, 1)
		body = strings.Replace(body, `"temperature_2m":22.4`, `"temperature_2m":0`, 1)
		s := WeatherService{client: &http.Client{Transport: weatherTransport(func(r *http.Request) (*http.Response, error) {
			return weatherResponse(200, body), nil
		})}}
		r := s.get(context.Background(), now, "")
		if r.Status != "ok" || r.Temperature == nil || *r.Temperature != 0 || r.Minimum != nil || r.Maximum != nil {
			t.Fatal("zero temperature mistaken for missing; invalid extremes accepted")
		}
	}
}

func TestWeatherKeyPersistsPrivatelyAndTTSStaysIndependent(t *testing.T) {
	a, _ := testApp(t)
	key := "FAKE_WEATHER_SECRET_FOR_UNIT_TESTS_123"
	for provider, value := range map[string]string{"weather": key, "google": fakeGoogleCredential} {
		if r := request(t, a, "POST", "/api/credentials", map[string]string{"provider": provider, "key": value}, "", "", true); r.Code != 200 {
			t.Fatal(r.Body.String())
		}
	}
	again, err := openStore(a.store.dir)
	if err != nil {
		t.Fatal(err)
	}
	if got, err := again.loadCredential("weather"); err != nil || got != key {
		t.Fatal("saved weather key was lost after restart")
	}
	for _, file := range []string{"chaves-api.json", "cadastro.json"} {
		b, _ := os.ReadFile(filepath.Join(a.store.dir, file))
		if strings.Contains(string(b), key) {
			t.Fatal("plaintext key persisted")
		}
	}
	a.weather.client = &http.Client{Transport: weatherTransport(func(r *http.Request) (*http.Response, error) {
		return weatherResponse(403, "secret="+key), nil
	})}
	if r := request(t, a, "GET", "/api/weather", nil, "", "", false); r.Code != 401 {
		t.Fatal("unauthenticated weather access")
	}
	for _, path := range []string{"/api/credentials", "/api/state", "/api/backup", "/api/weather"} {
		r := request(t, a, "GET", path, nil, "", "", true)
		if r.Code != 200 || strings.Contains(r.Body.String(), key) || strings.Contains(r.Body.String(), "apikey=") {
			t.Fatal("key exposed by status, weather error or backup")
		}
	}
	if err := a.store.saveCredential("weather", "", true); err != nil {
		t.Fatal(err)
	}
	if got, _ := a.store.loadCredential("google"); got != fakeGoogleCredential {
		t.Fatal("removing weather key changed the TTS key")
	}
}

func TestWeatherSlowRequestDoesNotHoldPlayoutOrStore(t *testing.T) {
	a, tracks := testApp(t)
	started, finished := make(chan struct{}), make(chan struct{})
	a.weather.client = &http.Client{Transport: weatherTransport(func(r *http.Request) (*http.Response, error) {
		close(started)
		<-r.Context().Done()
		return nil, r.Context().Err()
	})}
	ctx, cancel := context.WithCancel(context.Background())
	defer cancel()
	go func() {
		defer close(finished)
		r := httptest.NewRequest("GET", "http://"+a.host+"/api/weather", nil).WithContext(ctx)
		r.AddCookie(&http.Cookie{Name: "catarina_session", Value: a.token})
		a.handler().ServeHTTP(httptest.NewRecorder(), r)
	}()
	select {
	case <-started:
	case <-time.After(time.Second):
		t.Fatal("weather request not started")
	}
	owner := "weather-playout-test-owner"
	request(t, a, "POST", "/api/lease", map[string]string{"owner": owner}, "", "", true)
	done := make(chan *httptest.ResponseRecorder, 1)
	go func() {
		request(t, a, "POST", "/api/queue", map[string]any{"action": "add", "trackIds": []string{tracks[0].ID}}, "", owner, true)
		done <- request(t, a, "POST", "/api/take", map[string]bool{}, "", owner, true)
	}()
	select {
	case r := <-done:
		if r.Code != 200 {
			t.Fatal(r.Body.String())
		}
		var result map[string]any
		if json.Unmarshal(r.Body.Bytes(), &result) != nil || result["track"] == nil {
			t.Fatal("playout did not obtain its next track")
		}
	case <-time.After(2 * time.Second):
		t.Fatal("weather network request blocked programming")
	}
	cancel()
	select {
	case <-finished:
	case <-time.After(time.Second):
		t.Fatal("weather cancellation not honored")
	}
}
