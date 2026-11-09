package main

import (
	"context"
	"crypto/subtle"
	"embed"
	"encoding/json"
	"errors"
	"flag"
	"fmt"
	"io"
	"io/fs"
	"log"
	"mime"
	"net"
	"net/http"
	"os"
	"path/filepath"
	"runtime"
	"strings"
	"sync"
	"time"
)

//go:embed web/*
var assets embed.FS

type App struct {
	remoteMu         sync.Mutex
	remoteListener   net.Listener
	remoteServer     *http.Server
	remoteToken      string
	remoteFrame      []byte
	remoteFrameTime  time.Time
	store            *Store
	token            string
	host             string
	shutdown         chan struct{}
	automationTickMu sync.Mutex
	// Native Qt continuity is a separate LAB-only state, never enabled for
	// the existing browser startup mode.
	nativeShell bool
	qtMu        sync.Mutex
	qtAuto      qtContinuityState
	// Laboratory-only feature, disabled unless explicitly requested at launch.
	experimentalDetachedEnqueue bool
	weather                     WeatherService
	speech                      SpeechService
	synthesize                  func(context.Context, SpeechRequest, string) error
}

func main() {
	dirFlag := flag.String("data", "", "Pasta de cadastros e locuções")
	noBrowser := flag.Bool("no-browser", false, "Não abrir a interface")
	nativeShell := flag.Bool("native-shell", false, "LABORATORIO 2I: iniciar o motor para a janela Qt, sem navegador")
	detachedEnqueue := flag.Bool("experimental-detached-enqueue", false, "LABORATORIO: permitir transicao limitada sem janela; nao usar no ar")
	port := flag.Int("port", 18831, "Porta local (laboratório 1J)")
	flag.Parse()
	uiMode := chooseUIStartupMode(*nativeShell, *noBrowser)
	dir := *dirFlag
	if dir == "" {
		base, e := os.UserConfigDir()
		if e != nil {
			fatal(e)
			return
		}
		// The first native integration must NEVER silently reuse the live
		// broadcast database; require explicit -data for a custom location.
		dir = filepath.Join(base, defaultLabDataFolder(uiMode))
	}
	if uiMode == startupQt {
		release, lockErr := acquireNativeDataLock(dir)
		if lockErr != nil {
			fatal(lockErr)
			return
		}
		defer release()
	}
	s, e := openStore(dir)
	if e != nil {
		fatal(e)
		return
	}
	startupNow := time.Now()
	startupAnchor := s.startupClockAnchor(startupNow)
	if _, e = s.alignStartupQueueAt(startupNow, startupAnchor); e != nil {
		fatal(fmt.Errorf("não foi possível alinhar a grade ao horário atual: %w", e))
		return
	}
	// Fill the next TXT clock slots before opening the studio window. A
	// stopped session at 15:55 should show 16:00 immediately, not 15:00.
	if _, e = s.feedTXTOnStartup(startupNow, startupAnchor); e != nil {
		fatal(fmt.Errorf("não foi possível preparar os próximos horários: %w", e))
		return
	}
	logFile, e := os.OpenFile(filepath.Join(dir, "aplicativo.log"), os.O_CREATE|os.O_APPEND|os.O_WRONLY, 0600)
	if e != nil {
		fatal(e)
		return
	}
	defer logFile.Close()
	log.SetOutput(io.MultiWriter(logFile, os.Stderr))
	listener, e := net.Listen("tcp4", fmt.Sprintf("127.0.0.1:%d", *port))
	if e != nil {
		if uiMode == startupBrowser && reopenExisting(dir, fmt.Sprintf("127.0.0.1:%d", *port)) {
			return
		}
		fatal(errors.New("não foi possível iniciar: o programa pode já estar aberto ou a porta está ocupada. Feche a instância anterior e tente novamente"))
		return
	}
	app := &App{store: s, token: uid() + uid(), host: listener.Addr().String(), shutdown: make(chan struct{}, 1)}
	defer app.stopRemoteAccess()
	app.nativeShell = uiMode == startupQt
	app.experimentalDetachedEnqueue = *detachedEnqueue
	defer listener.Close()
	catalogStop := make(chan struct{})
	defer close(catalogStop)
	go s.maintainAudioFolderCatalog(catalogStop)
	go app.runDetachedAutomationClock(catalogStop)
	sessionPath := filepath.Join(dir, "sessao-local.json")
	sessionBytes, _ := json.Marshal(map[string]string{"host": app.host, "token": app.token})
	if e = os.WriteFile(sessionPath, sessionBytes, 0600); e != nil {
		fatal(e)
		return
	}
	defer os.Remove(sessionPath)
	srv := &http.Server{Handler: app.handler(), ReadHeaderTimeout: 5 * time.Second, IdleTimeout: 90 * time.Second, MaxHeaderBytes: 16384}
	address := "http://" + app.host + "/?token=" + app.token
	log.Printf("Catarina Automação %s iniciada em %s; dados em %s", version, app.host, dir)
	// The session URL is written only in explicit developer/no-browser mode.
	if uiMode == startupQt {
		// Qt discovers the loopback session from sessao-local.json. Never
		// print the authentication token in a native GUI launch.
	} else if uiMode == startupDeveloper {
		fmt.Println(address)
	} else if e = openWindow(address, dir); e != nil {
		fatal(fmt.Errorf("abra o programa novamente com Microsoft Edge ou Google Chrome instalado: %w", e))
		return
	}
	go func() { <-app.shutdown; time.Sleep(250 * time.Millisecond); _ = srv.Close() }()
	if uiMode == startupBrowser {
		go func() {
			started := time.Now()
			ticker := time.NewTicker(5 * time.Second)
			defer ticker.Stop()
			for range ticker.C {
				s.mu.Lock()
				last := s.leaseAt
				s.mu.Unlock()
				if last.IsZero() {
					last = started
				}
				grace := 45 * time.Second
				if last == started {
					grace = 90 * time.Second
				}
				if time.Since(last) > grace {
					// A closed/unresponsive Chromium window must never kill an
					// active official WASAPI render stream. The operator may
					// reopen the interface while the Go process keeps playing.
					if officialAudioRunning() {
						continue
					}
					_ = srv.Close()
					return
				}
			}
		}()
	}
	if e = srv.Serve(listener); e != nil && !errors.Is(e, http.ErrServerClosed) {
		log.Println(e)
	}
}

func reopenExisting(dir, host string) bool {
	b, e := os.ReadFile(filepath.Join(dir, "sessao-local.json"))
	if e != nil || len(b) > 2048 {
		return false
	}
	var session map[string]string
	if json.Unmarshal(b, &session) != nil || session["host"] != host || len(session["token"]) != 64 {
		return false
	}
	req, _ := http.NewRequest(http.MethodGet, "http://"+host+"/api/state", nil)
	req.AddCookie(&http.Cookie{Name: "catarina_session", Value: session["token"]})
	client := &http.Client{Timeout: 2 * time.Second}
	resp, e := client.Do(req)
	if e != nil {
		return false
	}
	defer resp.Body.Close()
	if resp.StatusCode != 200 {
		return false
	}
	var result struct {
		DataDir string `json:"dataDir"`
	}
	if json.NewDecoder(io.LimitReader(resp.Body, 32<<20)).Decode(&result) != nil || result.DataDir != dir {
		return false
	}
	return openWindow("http://"+host+"/?token="+session["token"], dir) == nil
}
func (a *App) restartApplication(w http.ResponseWriter, r *http.Request) {
	if !a.requireLease(w, r) {
		return
	}
	if err := scheduleSelfRestart(); err != nil {
		fail(w, err, http.StatusInternalServerError)
		return
	}
	send(w, map[string]bool{"ok": true})
	// Give the HTTP response time to reach the UI, then let the normal server
	// shutdown release the port and every process-owned audio device.
	go func() {
		time.Sleep(180 * time.Millisecond)
		select {
		case a.shutdown <- struct{}{}:
		default:
		}
	}()
}

func (a *App) handler() http.Handler {
	mux := http.NewServeMux()
	mux.HandleFunc("GET /api/remote-access", a.remoteAccessInfo)
	mux.HandleFunc("POST /api/remote-access", a.remoteAccessManage)
	mux.HandleFunc("POST /api/remote-frame", a.remoteFrameUpload)
	mux.HandleFunc("POST /api/restart", a.restartApplication)
	mux.HandleFunc("GET /api/state", func(w http.ResponseWriter, r *http.Request) {
		s := a.store
		s.mu.Lock()
		defer s.mu.Unlock()
		send(w, map[string]any{"state": s.state, "version": version, "platform": runtime.GOOS, "dataDir": s.dir, "readingFolder": readingDir(s), "rdsFolder": s.rdsRoot, "serverTime": time.Now().Format(time.RFC3339)})
	})
	mux.HandleFunc("GET /api/native-audio", a.nativeAudioHandler)
	mux.HandleFunc("POST /api/native-audio", a.nativeAudioHandler)
	mux.HandleFunc("GET /api/native-cart", a.nativeAudioHandler)
	mux.HandleFunc("POST /api/native-cart", a.nativeAudioHandler)
	mux.HandleFunc("GET /api/native-aux", a.nativeAudioHandler)
	mux.HandleFunc("POST /api/native-aux", a.nativeAudioHandler)
	mux.HandleFunc("GET /api/native-grade-test", a.nativeAudioHandler)
	mux.HandleFunc("POST /api/native-grade-test", a.nativeAudioHandler)
	mux.HandleFunc("GET /api/native-program", a.nativeProgramHandler)
	mux.HandleFunc("POST /api/native-program", a.nativeProgramHandler)
	mux.HandleFunc("GET /api/native-folders", a.nativeFolderHandler)
	mux.HandleFunc("GET /api/native-legacy-grade", a.nativeLegacyGradeHandler)
	mux.HandleFunc("GET /api/readings", a.readingsInfo)
	mux.HandleFunc("GET /api/reading/{code}", a.readingInfo)
	mux.HandleFunc("POST /api/reading", a.saveReading)
	mux.HandleFunc("POST /api/lease", a.lease)
	mux.HandleFunc("POST /api/lease/release", a.releaseLease)
	mux.HandleFunc("GET /api/native-qt/continuity", a.qtContinuityHandler)
	mux.HandleFunc("POST /api/native-qt/continuity", a.qtContinuityHandler)
	mux.HandleFunc("POST /api/native-qt/grade-pause", a.qtGradePauseHandler)
	mux.HandleFunc("POST /api/native-qt/grade-reading", a.qtGradeReadingHandler)
	mux.HandleFunc("GET /api/native-qt/held-reading", a.qtHeldReadingHandler)
	mux.HandleFunc("POST /api/native-qt/finish-reading", a.qtFinishReadingHandler)
	mux.HandleFunc("POST /api/import/folder", a.importFolder)
	mux.HandleFunc("POST /api/import/m3u", a.importM3U)
	mux.HandleFunc("POST /api/pick-folder", func(w http.ResponseWriter, r *http.Request) {
		p, e := chooseFolder(r.Context())
		if e != nil {
			fail(w, e, 400)
			return
		}
		send(w, map[string]string{"path": p})
	})
	mux.HandleFunc("POST /api/files/browse", a.browseFiles)
	mux.HandleFunc("POST /api/files/search", a.searchExplorerFiles)
	mux.HandleFunc("GET /api/files/audio-preview", a.previewExplorerAudio)
	mux.HandleFunc("POST /api/files/add", a.addExplorerFiles)
	mux.HandleFunc("POST /api/files/random", a.randomFolderFile)
	mux.HandleFunc("POST /api/speech-command", a.speechCommand)
	mux.HandleFunc("POST /api/speech-automation", a.speechAutomation)
	mux.HandleFunc("POST /api/speech-command/preview", a.previewSpeechCommand)
	mux.HandleFunc("POST /api/speech-command/prepare", a.prepareSpeechCommand)
	mux.HandleFunc("POST /api/speech-command/generate", a.generateSpeechCommand)
	mux.HandleFunc("POST /api/smart-script", a.smartScriptHandler)
	mux.HandleFunc("POST /api/smart-program/starter", a.smartProgramStarter)
	mux.HandleFunc("POST /api/smart-auto", a.smartAutoHandler)
	mux.HandleFunc("POST /api/smart/preview", a.smartPreview)
	mux.HandleFunc("POST /api/smart/generate", a.smartGenerateHandler)
	mux.HandleFunc("POST /api/smart/auto", a.smartAutoGenerate)
	mux.HandleFunc("POST /api/program-template", a.programTemplate)
	mux.HandleFunc("GET /api/program-template/{id}/export.txt", a.exportProgramTemplate)
	mux.HandleFunc("POST /api/files/root", a.folderRoot)
	mux.HandleFunc("POST /api/media-root", a.manualMediaRoot)
	mux.HandleFunc("POST /api/files/icon", a.folderIcon)
	mux.HandleFunc("POST /api/audio-folder", a.audioFolder)
	mux.HandleFunc("POST /api/campaign", a.campaign)
	mux.HandleFunc("POST /api/commercial-group", a.commercialGroup)
	mux.HandleFunc("POST /api/upload", a.upload)
	mux.HandleFunc("POST /api/demo", a.demo)
	mux.HandleFunc("POST /api/queue", a.queue)
	mux.HandleFunc("POST /api/take", a.take)
	mux.HandleFunc("POST /api/resume", a.resumeProgramming)
	mux.HandleFunc("POST /api/resume-cart", a.resumeFromCart)
	mux.HandleFunc("POST /api/durations", a.durations)
	mux.HandleFunc("GET /api/upcoming", a.upcoming)
	mux.HandleFunc("GET /api/weather", a.weatherInfo)
	mux.HandleFunc("POST /api/track", a.editTrack)
	mux.HandleFunc("POST /api/transition-batch", a.transitionBatch)
	mux.HandleFunc("POST /api/carts", a.carts)
	mux.HandleFunc("POST /api/settings", a.settings)
	mux.HandleFunc("GET /api/studio-logo", a.studioLogo)
	mux.HandleFunc("POST /api/studio-logo", a.studioLogo)
	mux.HandleFunc("DELETE /api/studio-logo", a.studioLogo)
	mux.HandleFunc("POST /api/studio-layout", a.studioLayout)
	mux.HandleFunc("POST /api/schedule", a.schedule)
	mux.HandleFunc("POST /api/clock", a.prepareClock)
	mux.HandleFunc("POST /api/clock-settings", a.clockSettings)
	mux.HandleFunc("POST /api/clock-bank/check", a.checkClockBank)
	mux.HandleFunc("GET /api/codes.txt", a.exportCodes)
	mux.HandleFunc("GET /api/text-plan", a.textPlanInfo)
	mux.HandleFunc("GET /api/plan-window", a.planWindowInfo)
	mux.HandleFunc("GET /api/plan-day", a.planDayHistory)
	mux.HandleFunc("POST /api/plan-block/edit", a.editTXTPlanBlock)
	mux.HandleFunc("POST /api/plan-block/live-edit", a.editLivePlanBlock)
	mux.HandleFunc("POST /api/plan-block/operate", a.operateTXTPlanBlock)
	mux.HandleFunc("GET /api/plan-folders", a.planFoldersInfo)
	mux.HandleFunc("POST /api/text-plan/check", a.checkTextPlan)
	mux.HandleFunc("GET /api/map-plan", a.mapPlanInfo)
	mux.HandleFunc("POST /api/map-plan/check", a.checkMapPlan)
	mux.HandleFunc("POST /api/pick-txt", a.pickTXT)
	mux.HandleFunc("POST /api/tick", func(w http.ResponseWriter, r *http.Request) {
		if !a.requireLease(w, r) {
			return
		}
		result, err := a.runAutomationTick(time.Now())
		if err != nil {
			fail(w, err, 500)
			return
		}
		send(w, result)
	})
	mux.HandleFunc("GET /api/automation-health", func(w http.ResponseWriter, r *http.Request) {
		send(w, a.automationHealth(time.Now()))
	})
	mux.HandleFunc("POST /api/txt-scan", func(w http.ResponseWriter, r *http.Request) {
		if !a.requireLease(w, r) {
			return
		}
		now := time.Now()
		watch, e := a.store.scanTXT(now, true)
		if e != nil {
			fail(w, e, 500)
			return
		}
		_, e = a.store.feedTXT(now)
		if e != nil {
			fail(w, e, 500)
			return
		}
		send(w, watch)
	})
	mux.HandleFunc("POST /api/event", a.event)
	mux.HandleFunc("POST /api/played/clear", a.clearPlayed)
	mux.HandleFunc("GET /api/history", a.history)
	mux.HandleFunc("GET /api/backup", a.backup)
	mux.HandleFunc("GET /api/export.m3u8", a.exportM3U)
	mux.HandleFunc("GET /api/media/{id}", a.media)
	mux.HandleFunc("POST /api/chorus/prepare", a.prepareChorus)
	mux.HandleFunc("GET /api/voices", a.voices)
	mux.HandleFunc("GET /api/credentials", a.credentials)
	mux.HandleFunc("POST /api/credentials", a.credentials)
	mux.HandleFunc("POST /api/tts", a.tts)
	mux.HandleFunc("POST /api/tts-preset", a.ttsPreset)
	mux.HandleFunc("POST /api/shutdown", func(w http.ResponseWriter, r *http.Request) {
		if a.nativeShell && officialAudioRunning() {
			fail(w, errors.New("motor Qt nao pode encerrar enquanto o WASAPI OFICIAL toca"), http.StatusConflict)
			return
		}
		send(w, map[string]bool{"ok": true})
		select {
		case a.shutdown <- struct{}{}:
		default:
		}
	})
	sub, _ := fs.Sub(assets, "web")
	static := http.FileServer(http.FS(sub))
	mux.Handle("/", static)
	return http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		w.Header().Set("X-Content-Type-Options", "nosniff")
		w.Header().Set("X-Frame-Options", "DENY")
		w.Header().Set("Referrer-Policy", "no-referrer")
		w.Header().Set("Content-Security-Policy", "default-src 'self'; script-src 'self'; style-src 'self' 'unsafe-inline'; media-src 'self' blob:; img-src 'self' data:; connect-src 'self'; frame-ancestors 'none'; base-uri 'none'; form-action 'self'")
		if r.Host != a.host {
			fail(w, errors.New("host inválido"), 403)
			return
		}
		if origin := r.Header.Get("Origin"); origin != "" && origin != "http://"+a.host {
			fail(w, errors.New("origem não autorizada"), 403)
			return
		}
		if r.URL.Path == "/" && r.URL.Query().Has("token") {
			if !equal(r.URL.Query().Get("token"), a.token) {
				fail(w, errors.New("sessão inválida"), 401)
				return
			}
			http.SetCookie(w, &http.Cookie{Name: "catarina_session", Value: a.token, Path: "/", HttpOnly: true, SameSite: http.SameSiteStrictMode})
			http.Redirect(w, r, "/", http.StatusSeeOther)
			return
		}
		c, e := r.Cookie("catarina_session")
		if e != nil || !equal(c.Value, a.token) {
			fail(w, errors.New("abra a interface pelo executável Catarina-Automacao"), 401)
			return
		}
		w.Header().Set("Cache-Control", "no-store")
		mux.ServeHTTP(w, r)
	})
}
func equal(a, b string) bool { return subtle.ConstantTimeCompare([]byte(a), []byte(b)) == 1 }
func send(w http.ResponseWriter, v any) {
	w.Header().Set("Content-Type", "application/json; charset=utf-8")
	_ = json.NewEncoder(w).Encode(v)
}
func fail(w http.ResponseWriter, e error, status int) {
	w.Header().Set("Content-Type", "application/json; charset=utf-8")
	w.WriteHeader(status)
	_ = json.NewEncoder(w).Encode(map[string]string{"error": e.Error()})
}
func decode(w http.ResponseWriter, r *http.Request, v any) bool {
	d := json.NewDecoder(http.MaxBytesReader(w, r.Body, 1<<20))
	d.DisallowUnknownFields()
	if e := d.Decode(v); e != nil {
		fail(w, errors.New("pedido inválido: "+e.Error()), 400)
		return false
	}
	var extra any
	if d.Decode(&extra) != io.EOF {
		fail(w, errors.New("conteúdo extra no pedido"), 400)
		return false
	}
	return true
}
func done(w http.ResponseWriter, e error) {
	if e != nil {
		fail(w, e, 400)
		return
	}
	send(w, map[string]bool{"ok": true})
}
func (a *App) lease(w http.ResponseWriter, r *http.Request) {
	var q struct {
		Owner string `json:"owner"`
	}
	if !decode(w, r, &q) {
		return
	}
	if len(q.Owner) < 16 || len(q.Owner) > 100 {
		fail(w, errors.New("identificação inválida"), 400)
		return
	}
	s := a.store
	s.mu.Lock()
	defer s.mu.Unlock()
	if s.lease != "" && s.lease != q.Owner && time.Since(s.leaseAt) < 12*time.Second {
		fail(w, errors.New("outra janela está controlando o áudio; feche-a e aguarde 12 segundos"), 409)
		return
	}
	s.lease = q.Owner
	s.leaseAt = time.Now()
	a.disarmQtIfOwnerChanged(q.Owner)
	send(w, map[string]bool{"ok": true})
}

// A native Qt window can hand control to the existing browser UI without
// leaving a 12-second lock. Keep leaseAt so a disconnected audio transport
// still becomes eligible for detached safeguarding after that interval.
func (a *App) releaseLease(w http.ResponseWriter, r *http.Request) {
	s := a.store
	s.mu.Lock()
	defer s.mu.Unlock()
	if s.lease == "" || r.Header.Get("X-Playout-Owner") != s.lease {
		fail(w, errors.New("esta janela nao possui o controle do audio"), http.StatusConflict)
		return
	}
	s.lease = ""
	a.disarmQtIfOwnerChanged("")
	send(w, map[string]bool{"ok": true})
}
func (a *App) requireLease(w http.ResponseWriter, r *http.Request) bool {
	s := a.store
	s.mu.Lock()
	defer s.mu.Unlock()
	if s.lease == "" || r.Header.Get("X-Playout-Owner") != s.lease || time.Since(s.leaseAt) > 12*time.Second {
		fail(w, errors.New("controle de áudio expirado"), 409)
		return false
	}
	return true
}
func (a *App) importFolder(w http.ResponseWriter, r *http.Request) {
	var q struct {
		Path string `json:"path"`
		Kind string `json:"kind"`
	}
	if !decode(w, r, &q) {
		return
	}
	if strings.TrimSpace(q.Path) == "" {
		fail(w, errors.New("informe uma pasta"), 400)
		return
	}
	paths, e := collectAudio(q.Path)
	if e != nil {
		fail(w, e, 400)
		return
	}
	n, e := a.store.addFiles(paths, q.Kind, false)
	if e != nil {
		fail(w, e, 400)
		return
	}
	send(w, map[string]int{"added": n, "found": len(paths)})
}
func (a *App) importM3U(w http.ResponseWriter, r *http.Request) {
	var q struct {
		Path string `json:"path"`
	}
	if !decode(w, r, &q) {
		return
	}
	paths, missing, e := readM3U(q.Path)
	if e != nil {
		fail(w, e, 400)
		return
	}
	n, e := a.store.addFiles(paths, "music", true)
	if e != nil {
		fail(w, e, 400)
		return
	}
	send(w, map[string]int{"added": n, "queued": len(paths), "missing": missing})
}
func (a *App) upload(w http.ResponseWriter, r *http.Request) {
	r.Body = http.MaxBytesReader(w, r.Body, 512<<20)
	if e := r.ParseMultipartForm(8 << 20); e != nil {
		fail(w, errors.New("envio inválido ou maior que 512 MB; use a importação de pasta para arquivos maiores"), 400)
		return
	}
	defer r.MultipartForm.RemoveAll()
	kind := r.FormValue("kind")
	if !validKind(kind) {
		fail(w, errors.New("categoria inválida"), 400)
		return
	}
	paths := []string{}
	names := map[string]string{}
	for _, fh := range r.MultipartForm.File["files"] {
		if !supported(fh.Filename) {
			continue
		}
		in, e := fh.Open()
		if e != nil {
			fail(w, e, 400)
			return
		}
		path := filepath.Join(a.store.dir, "media", uid()+strings.ToLower(filepath.Ext(fh.Filename)))
		out, e := os.Create(path)
		if e != nil {
			in.Close()
			fail(w, e, 500)
			return
		}
		_, e = io.Copy(out, in)
		in.Close()
		ce := out.Close()
		if e == nil {
			e = ce
		}
		if e != nil {
			os.Remove(path)
			fail(w, e, 500)
			return
		}
		paths = append(paths, path)
		names[path] = strings.TrimSuffix(filepath.Base(fh.Filename), filepath.Ext(fh.Filename))
	}
	n, e := a.store.addFiles(paths, kind, false)
	if e == nil {
		e = a.store.update(func(st *State) error {
			for i := range st.Tracks {
				if name, ok := names[st.Tracks[i].Path]; ok {
					st.Tracks[i].Title = name
				}
			}
			return nil
		})
	}
	if e != nil {
		fail(w, e, 500)
		return
	}
	send(w, map[string]int{"added": n})
}
func (a *App) queue(w http.ResponseWriter, r *http.Request) {
	var q struct {
		Action    string   `json:"action"`
		TrackIDs  []string `json:"trackIds"`
		EntryID   string   `json:"entryId"`
		BlockID   string   `json:"blockId"`
		Direction int      `json:"direction"`
		QueueInsertion
	}
	if !decode(w, r, &q) {
		return
	}
	var inserted []Entry
	removed := 0
	err := a.store.update(func(st *State) error {
		switch q.Action {
		case "align-clock":
			if len(st.ActivePlaybacks) > 0 {
				return errors.New("aguarde a interrupção completa do áudio antes de alinhar os horários")
			}
			st.PauseHold = false
			st.HoldEntry = nil
			discardPastClockBlocks(st, time.Now())
		case "remove-block", "disable-block":
			if q.BlockID == "" {
				return errors.New("escolha um bloco completo para remover")
			}
			if q.Action == "remove-block" {
				for _, entry := range st.Queue {
					if entry.BlockID != q.BlockID {
						continue
					}
					if err := canRemoveBlock(st, entry.BlockKind); err != nil {
						return err
					}
					if err := canRemoveEntry(st, entry); err != nil {
						return err
					}
				}
			}
			if q.Action == "disable-block" && strings.HasPrefix(q.BlockID, "txt-") {
				rememberDisabledBlockAnchor(st, q.BlockID)
			} else if q.Action == "remove-block" {
				delete(st.DisabledBlockAnchors, q.BlockID)
			}
			remaining := make([]Entry, 0, len(st.Queue))
			for _, entry := range st.Queue {
				if entry.BlockID == q.BlockID {
					removed++
					continue
				}
				remaining = append(remaining, entry)
			}
			if removed == 0 {
				return errors.New("bloco já saiu da programação")
			}
			if q.Action == "disable-block" && !strings.HasPrefix(q.BlockID, "txt-") {
				return errors.New("desativação temporária disponível apenas para blocos TXT")
			}
			if strings.HasPrefix(q.BlockID, "txt-") {
				if st.PlanOverrides == nil {
					st.PlanOverrides = map[string]string{}
				}
				mode := "removed"
				if q.Action == "disable-block" {
					mode = "disabled"
				}
				st.PlanOverrides[q.BlockID] = mode
			}
			st.Queue = remaining
		case "start-from":
			if st.PauseHold || len(st.ActivePlaybacks) > 0 {
				return errors.New("pare a reprodução e conclua a PAUSA antes de escolher onde começar")
			}
			i := -1
			for n, item := range st.Queue {
				if item.ID == q.EntryID {
					i = n
					break
				}
			}
			if i < 0 {
				return errors.New("selecione um áudio pendente para começar daqui")
			}
			if err := canDiscardEntries(st, st.Queue[:i]); err != nil {
				return err
			}
			if st.PlanOverrides == nil {
				st.PlanOverrides = map[string]string{}
			}
			for _, skipped := range st.Queue[:i] {
				if skipped.BlockID != st.Queue[i].BlockID && strings.HasPrefix(skipped.BlockID, "txt-") {
					st.PlanOverrides[skipped.BlockID] = "removed"
				}
			}
			removed = i
			st.Queue = append([]Entry{}, st.Queue[i:]...)
		case "add":
			position, e := insertionPosition(st, q.QueueInsertion)
			if e != nil {
				return e
			}
			block, insideBlock := selectedBlockContext(st, q.QueueInsertion, position)
			entries := []Entry{}
			for _, id := range q.TrackIDs {
				if !entryExists(st, id) {
					return errors.New("áudio não encontrado")
				}
				if insideBlock {
					if err := checkGradePlacement(st, block.BlockKind, id); err != nil {
						return err
					}
				}
				entries = append(entries, Entry{ID: uid(), TrackID: id, Source: "Manual", BlockKind: referenceBlockKind(st, []string{id})})
			}
			insertWithBlockContext(st, position, entries, q.QueueInsertion)
			preselectQueuedAudio(st, time.Now())
			inserted = entries
		case "reorder":
			if q.EntryID == "" {
				return errors.New("item da fila não informado")
			}
			if q.EntryID == q.BeforeID {
				return nil
			}
			from := -1
			for i, e := range st.Queue {
				if e.ID == q.EntryID {
					from = i
					break
				}
			}
			if from < 0 {
				return errors.New("este áudio saiu da fila durante o arraste")
			}
			if q.BeforeID != "" {
				found := false
				for _, e := range st.Queue {
					if e.ID == q.BeforeID {
						found = true
					}
				}
				if !found {
					return errors.New("a fila mudou durante o arraste; tente novamente")
				}
			}
			entry := st.Queue[from]
			if entry.ScheduledAt != "" && q.BeforeID == "" {
				return errors.New("blocos agendados não podem ser arrastados para o fim da grade; o horário determina a posição")
			}
			remaining := append([]Entry{}, st.Queue[:from]...)
			remaining = append(remaining, st.Queue[from+1:]...)
			to := len(remaining)
			for i, e := range remaining {
				if e.ID == q.BeforeID {
					to = i
					break
				}
			}
			if q.BeforeID != "" && to < len(remaining) {
				if entry.ScheduledAt != "" && remaining[to].ScheduledAt != "" && entry.BlockID != remaining[to].BlockID {
					return errors.New("a ordem dos blocos por horário é obrigatória; reorganize somente os arquivos dentro do mesmo bloco")
				}
				if remaining[to].BlockID != "" && remaining[to].BlockID != entry.BlockID {
					if err := checkGradePlacement(st, remaining[to].BlockKind, entry.TrackID); err != nil {
						return err
					}
				}
				if remaining[to].BlockID != "" && remaining[to].BlockID != entry.BlockID {
					repositionInBlock(&entry, remaining[to], st)
				} else if remaining[to].BlockID == "" && entry.BlockID != "" {
					repositionInBlock(&entry, remaining[to], st)
				}
			} else if q.BeforeID == "" && entry.BlockID != "" {
				repositionInBlock(&entry, Entry{}, st)
			}
			queue := append([]Entry{}, remaining[:to]...)
			queue = append(queue, entry)
			st.Queue = append(queue, remaining[to:]...)
		case "clear":
			if err := canDiscardEntries(st, st.Queue); err != nil {
				return err
			}
			st.Queue = []Entry{}
		case "remove", "move":
			i := -1
			for j, e := range st.Queue {
				if e.ID == q.EntryID {
					i = j
					break
				}
			}
			if i < 0 {
				return errors.New("item da fila não encontrado")
			}
			if q.Action == "remove" {
				if err := canRemoveEntry(st, st.Queue[i]); err != nil {
					return err
				}
				st.Queue = append(st.Queue[:i], st.Queue[i+1:]...)
			} else {
				if q.Direction != 1 && q.Direction != -1 {
					return errors.New("movimento inválido")
				}
				j := i + q.Direction
				if j >= 0 && j < len(st.Queue) {
					if st.Queue[i].BlockID != st.Queue[j].BlockID && st.Queue[i].ScheduledAt != "" && st.Queue[j].ScheduledAt != "" {
						return errors.New("não é permitido trocar a ordem cronológica de blocos agendados")
					}
					if st.Queue[i].BlockID != st.Queue[j].BlockID {
						if err := checkGradePlacement(st, st.Queue[j].BlockKind, st.Queue[i].TrackID); err != nil {
							return err
						}
						if err := checkGradePlacement(st, st.Queue[i].BlockKind, st.Queue[j].TrackID); err != nil {
							return err
						}
						first, second := st.Queue[i], st.Queue[j]
						repositionInBlock(&st.Queue[i], second, st)
						repositionInBlock(&st.Queue[j], first, st)
					}
					st.Queue[i], st.Queue[j] = st.Queue[j], st.Queue[i]
				}
			}
		default:
			return errors.New("ação inválida")
		}
		return nil
	})
	if err != nil {
		status := 400
		if errors.Is(err, errInsertionChanged) {
			status = 409
		}
		fail(w, err, status)
		return
	}
	send(w, map[string]any{"ok": true, "entries": inserted, "removed": removed})
}
func (a *App) take(w http.ResponseWriter, r *http.Request) {
	if !a.requireLease(w, r) {
		return
	}
	var q struct {
		OnlyMusic        bool   `json:"onlyMusic"`
		AllowOverlap     bool   `json:"allowOverlap"`
		ExpectedEntryID  string `json:"expectedEntryId"`
		SkipFailedSpeech bool   `json:"skipFailedSpeech"`
		NativeOfficial   bool   `json:"nativeOfficial"`
		NativeQt         bool   `json:"nativeQt"`
		AutoEmpty        bool   `json:"autoEmpty"`
	}
	if !decode(w, r, &q) {
		return
	}
	if q.NativeQt && (!q.NativeOfficial || q.AllowOverlap || q.OnlyMusic || q.ExpectedEntryID == "") {
		fail(w, errors.New("PLAY Qt exige uma entrada identificada e o motor WASAPI oficial"), 400)
		return
	}
	if q.NativeQt && officialAudioRunning() {
		fail(w, errors.New("a saida OFICIAL ja esta reproduzindo; reconecte a janela Qt"), 409)
		return
	}
	if q.AutoEmpty {
		fail(w, errors.New("seleção aleatória fora da GRADE foi removida"), 409)
		return
	}
	if !q.AllowOverlap && !runningGoTests() {
		// Repair chronological order before PLAY without erasing the operator's
		// backlog after an interview or a manually delayed program.
		if _, err := a.store.alignClockQueueIfIdle(time.Now()); err != nil {
			fail(w, err, 409)
			return
		}
	}
	// The first PLAY after opening the app must also be able to start the TXT
	// sequence; it must not depend on waiting for the next 1-second browser tick.
	a.store.mu.Lock()
	needTXT := !a.store.state.PauseHold && len(a.store.state.Queue) == 0
	a.store.mu.Unlock()
	if needTXT {
		if _, err := a.store.feedTXT(time.Now()); err != nil {
			fail(w, err, 409)
			return
		}
	}
	// A TXT block may have been queued before its code was registered. Resolve
	// the original reference at playback time, including TTS/folder commands.
	a.store.mu.Lock()
	pendingID, registered := "", ""
	if !a.store.state.PauseHold && len(a.store.state.Queue) > 0 && strings.HasPrefix(a.store.state.Queue[0].TrackID, pendingPrefix) {
		pendingID = a.store.state.Queue[0].ID
		registered = referenceForTXTCode(&a.store.state, pendingCode(a.store.state.Queue[0].TrackID))
	}
	a.store.mu.Unlock()
	if pendingID != "" && registered != "" {
		if err := a.store.update(func(st *State) error {
			if len(st.Queue) > 0 && st.Queue[0].ID == pendingID && strings.HasPrefix(st.Queue[0].TrackID, pendingPrefix) {
				st.Queue[0].TrackID = registered
			}
			return nil
		}); err != nil {
			fail(w, err, 409)
			return
		}
	}
	if q.NativeQt {
		a.store.mu.Lock()
		guardErr := validateQtTakeHead(&a.store.state, q.ExpectedEntryID)
		a.store.mu.Unlock()
		if guardErr != nil {
			fail(w, guardErr, 409)
			return
		}
	}
	// Folder scans must not be on the critical path of an audio transition.
	// The catalog worker and queued SelectedTrackID handle them in advance.
	// Prepare an upcoming command without consuming it or holding the store lock.
	// A scheduler/reorder race is detected again inside the atomic take below.
	expectedSpeechHead := ""
	a.store.mu.Lock()
	if !q.NativeQt && !a.store.state.PauseHold && len(a.store.state.Queue) > 0 && (strings.HasPrefix(a.store.state.Queue[0].TrackID, speechPrefix) || strings.HasPrefix(a.store.state.Queue[0].TrackID, smartPrefix)) {
		expectedSpeechHead = a.store.state.Queue[0].ID
	}
	a.store.mu.Unlock()
	if expectedSpeechHead != "" {
		if q.OnlyMusic {
			fail(w, errors.New("a locução TTS aguarda o fim da música"), 409)
			return
		}
		// Modo manual nunca chama a nuvem por conta propria. Se o operador
		// nao preparou o audio, a grade automatica passa ao proximo item.
		manualUnprepared := false
		a.store.mu.Lock()
		if len(a.store.state.Queue) > 0 && a.store.state.Queue[0].ID == expectedSpeechHead {
			head := a.store.state.Queue[0]
			if strings.HasPrefix(head.TrackID, smartPrefix) {
				if s, ok := findSmartScript(&a.store.state, strings.TrimPrefix(head.TrackID, smartPrefix)); ok && speechDeliveryMode(s.DeliveryMode) == "manual" {
					_, ready := smartPreparedTrack(&a.store.state, head, time.Now())
					manualUnprepared = !ready
				}
			} else if i := speechIndex(&a.store.state, head.TrackID); i >= 0 && speechDeliveryMode(a.store.state.SpeechCommands[i].DeliveryMode) == "manual" {
				_, ready := preparedSpeechTrack(&a.store.state, head, time.Now(), time.Now())
				manualUnprepared = !ready
			}
		}
		a.store.mu.Unlock()
		if manualUnprepared {
			msg := "TTS manual ainda nao gerado; clique Gerar TTS antes da execucao"
			if q.SkipFailedSpeech && !q.AllowOverlap {
				if skipped, err := a.skipFailedSpeechHead(expectedSpeechHead); err == nil {
					send(w, map[string]any{"skippedSpeech": true, "entry": skipped, "reason": msg})
					return
				}
			}
			fail(w, errors.New(msg), 409)
			return
		}
		wait := 125 * time.Second
		if q.SkipFailedSpeech && !q.AllowOverlap {
			// The next song must not be held off-air for a full cloud TTS timeout.
			// Advance quickly if the 90-second background pre-render missed.
			wait = 3 * time.Second
		}
		ctx, cancel := context.WithTimeout(r.Context(), wait)
		defer cancel()
		var err error
		a.store.mu.Lock()
		smartHead := len(a.store.state.Queue) > 0 && a.store.state.Queue[0].ID == expectedSpeechHead && strings.HasPrefix(a.store.state.Queue[0].TrackID, smartPrefix)
		a.store.mu.Unlock()
		if smartHead {
			_, _, err = a.prepareSmartEntry(ctx, expectedSpeechHead, time.Now())
		} else {
			_, _, err = a.prepareSpeechEntry(ctx, expectedSpeechHead, time.Now())
		}
		if err != nil {
			// A failed voice provider must not strand the upcoming music on
			// automatic playout. Verify the same TTS is still at queue head.
			if q.SkipFailedSpeech && !q.AllowOverlap && r.Context().Err() == nil {
				if skipped, skipErr := a.skipFailedSpeechHead(expectedSpeechHead); skipErr == nil {
					send(w, map[string]any{"skippedSpeech": true, "entry": skipped, "reason": err.Error()})
					return
				}
			}
			fail(w, fmt.Errorf("locução TTS: %w; comando mantido na fila", err), 409)
			return
		}
	}
	var clockReady *ClockMedia
	clockHead := ""
	a.store.mu.Lock()
	if !q.NativeQt && !a.store.state.PauseHold && len(a.store.state.Queue) > 0 && a.store.state.Queue[0].TrackID == "@HC" && a.store.state.Settings.ClockSource != "" {
		clockHead = a.store.state.Queue[0].ID
	}
	a.store.mu.Unlock()
	if clockHead != "" {
		if q.OnlyMusic {
			fail(w, errors.New("a hora certa aguarda o fim da música"), 409)
			return
		}
		ctx, cancel := context.WithTimeout(r.Context(), 125*time.Second)
		defer cancel()
		var err error
		clockReady, err = a.clockMedia(ctx, time.Now)
		if err != nil {
			fail(w, fmt.Errorf("hora certa: %w; comando mantido na fila", err), 409)
			return
		}
	}
	if err := r.Context().Err(); err != nil {
		fail(w, errors.New("carga cancelada; comando mantido na fila"), 409)
		return
	}
	var selected Entry
	var track Track
	e := a.store.update(func(st *State) error {
		if st.PauseHold {
			return errPauseHold
		}
		if q.NativeQt {
			if err := validateQtTakeHead(st, q.ExpectedEntryID); err != nil {
				return err
			}
			if strings.HasPrefix(st.Queue[0].TrackID, speechPrefix) || strings.HasPrefix(st.Queue[0].TrackID, smartPrefix) {
				if _, ready := qtPreparedVoice(st, st.Queue[0], time.Now()); !ready {
					return errors.New("TTS Qt mudou antes do PLAY; comando mantido na grade")
				}
			}
		}
		if err := validateOverlapTake(st, q.AllowOverlap, q.AutoEmpty, q.NativeOfficial, q.ExpectedEntryID); err != nil {
			return err
		}
		if q.AllowOverlap && !q.AutoEmpty {
			ref := st.Queue[0].TrackID
			// A missing TXT code is not a playback boundary. Permit the native
			// prefetch to TAKE it as Kind=missing so the browser can advance to
			// the next real audio without waiting for the current song to end.
			// PAUSA, live readings, clock and unprepared TTS still block overlap.
			if ref == "@PAUSA" || strings.HasPrefix(ref, readingPrefix) || ref == "@HC" ||
				(strings.HasPrefix(ref, speechPrefix) && speechModeForState(st, ref) == "text") ||
				(strings.HasPrefix(ref, smartPrefix) && speechModeForState(st, ref) == "text") {
				return errors.New("este comando aguarda o término do áudio")
			}
		}
		if expectedSpeechHead != "" && (len(st.Queue) == 0 || st.Queue[0].ID != expectedSpeechHead) {
			return errors.New("a fila mudou durante a geração; tente PLAY novamente")
		}
		if clockHead != "" && (len(st.Queue) == 0 || st.Queue[0].ID != clockHead) {
			return errors.New("a fila mudou durante a preparação do HC; tente PLAY novamente")
		}
		if len(st.Queue) > 0 {
			selected = st.Queue[0]
			if q.OnlyMusic {
				if selected.TrackID == "@VINHETA" {
					return errors.New("vinheta aguarda o fim da musica")
				}
				if strings.HasPrefix(selected.TrackID, folderPrefix) {
					idx := folderIndex(st, selected.TrackID)
					if idx < 0 || st.AudioFolders[idx].Kind != "music" {
						return errors.New("pasta nao musical aguarda o fim da musica")
					}
				}
			}
			var t Track
			var e error
			if strings.HasPrefix(selected.TrackID, speechPrefix) || strings.HasPrefix(selected.TrackID, smartPrefix) {
				if q.OnlyMusic {
					return errors.New("a locução TTS aguarda o fim da música")
				}
				var ready bool
				if strings.HasPrefix(selected.TrackID, smartPrefix) {
					t, ready = smartPreparedTrack(st, selected, time.Now())
				} else {
					t, ready = preparedSpeechTrack(st, selected, time.Now(), time.Now())
				}
				if !ready {
					return errors.New("a locução precisa ser preparada novamente; comando mantido na fila")
				}
			} else if selected.TrackID == "@HC" && q.NativeQt {
				var ready bool
				t, ready = qtFileClockTrack(st, time.Now())
				if !ready {
					return errors.New("HC Qt: arquivo do minuto atual indisponivel; comando preservado")
				}
			} else if selected.TrackID == "@HC" && st.Settings.ClockSource != "" {
				_, _, signature, err := clockIdentity(st, time.Now())
				if q.OnlyMusic || err != nil || clockReady == nil || clockReady.Minute != time.Now().Unix()/60 || signature != clockReady.Signature {
					return errors.New("HC precisa ser preparado novamente; comando mantido na fila")
				}
				t = clockReady.Track
			} else if selected.SelectedTrackID != "" {
				chosen, exists := a.store.trackLocked(selected.SelectedTrackID)
				valid := false
				if strings.HasPrefix(selected.SelectedTrackID, readingPrefix) && !q.OnlyMusic {
					chosen, e = a.store.loadReading(st, readingCode(selected.SelectedTrackID))
					valid = e == nil
					if e != nil {
						// An unavailable TXT must not silently substitute a commercial.
						e = nil
					}
				} else if exists {
					info, fileErr := os.Stat(chosen.Path)
					valid = fileErr == nil && info.Mode().IsRegular() && (!q.OnlyMusic || chosen.Kind == "music")
				}
				if strings.HasPrefix(selected.TrackID, commercialGroupPrefix) {
					valid = valid && commercialGroupItemActive(st, selected.TrackID, selected.SelectedTrackID, time.Now().Format("2006-01-02"))
				}
				if strings.HasPrefix(selected.TrackID, folderPrefix) {
					idx := folderIndex(st, selected.TrackID)
					valid = valid && idx >= 0 && chosen.Kind == st.AudioFolders[idx].Kind && folderContains(st.AudioFolders[idx], chosen.Path)
				}
				if valid {
					t = chosen
					if strings.HasPrefix(selected.TrackID, folderPrefix) {
						rememberPreselectedFolderTrack(st, selected.TrackID, t)
					}
					if t.Kind != "reading" {
						rememberSelection(st, t)
					}
				} else {
					// A vanished MP3 may not provoke an unpredictable second
					// draw at PLAY. Let the existing missing-audio skip path work.
					selected.SelectedTrackID = ""
					if queuedAudioNeedsChoice(selected.TrackID) {
						t = unpreparedQueueAudio(selected.TrackID)
					} else {
						t, e = a.store.resolveEntry(st, selected.TrackID, q.OnlyMusic)
					}
				}
			} else if queuedAudioNeedsChoice(selected.TrackID) {
				// Selection belongs to the queue-building/catalog stage, never
				// to the physical handover between songs or jingles.
				t = unpreparedQueueAudio(selected.TrackID)
			} else {
				t, e = a.store.resolveEntry(st, selected.TrackID, q.OnlyMusic)
			}
			if e != nil {
				// An old GRADE/MAPA may still reference a deleted catalog ID.
				// Skip that exact entry without modifying the TXT or guessing a
				// replacement. Never turn a command/TTS error into a skip.
				if q.NativeOfficial && !isCommand(selected.TrackID) && !strings.HasPrefix(selected.TrackID, "@") && e.Error() == "áudio ausente na biblioteca" {
					t = Track{ID: selected.TrackID, Title: "ARQUIVO NÃO ENCONTRADO · " + selected.TrackID, Kind: "missing"}
				} else {
					return e
				}
			}
			if q.NativeOfficial && t.Kind != "missing" && t.Kind != "reading" && t.ID != "@PAUSA" && t.ID != "@HC" {
				// The catalog can outlive a removed/offline MP3. Detect this
				// BEFORE reserving WASAPI, including when already preselected.
				if info, statErr := os.Stat(t.Path); t.Path == "" || statErr != nil || !info.Mode().IsRegular() {
					t = Track{ID: t.ID, Code: t.Code, Title: "ARQUIVO NÃO ENCONTRADO · " + t.Title, Kind: "missing", Artist: "Arquivo removido ou caminho indisponível"}
				}
			}
			if q.NativeQt && (t.Path == "" || t.Kind == "reading" || t.Kind == "missing" || t.ID == "@PAUSA") {
				return errors.New("a proxima entrada precisa da interface completa ou nao possui audio pronto")
			}
			track = t
			st.Queue = st.Queue[1:]
			if !q.OnlyMusic {
				a.store.queuePassageJingle(st, selected, track, time.Now())
			}
			if selected.TrackID == "@PAUSA" || track.Kind == "reading" {
				st.PauseHold = true
				copy := selected
				st.HoldEntry = &copy
			}
			return nil
		}
		// LAB 2L: an empty GRADE never triggers an unrelated music/jingle
		// draw. MUSICA/VINHETA inside a TXT block are preselected separately.
		return errors.New("fila vazia")
	})
	if errors.Is(e, errPauseHold) {
		w.Header().Set("Content-Type", "application/json; charset=utf-8")
		w.WriteHeader(409)
		send(w, map[string]any{"error": e.Error(), "hold": true})
		return
	}
	if e != nil {
		fail(w, e, 409)
		return
	}
	if q.NativeOfficial && track.Kind != "reading" && track.Kind != "missing" && track.ID != "@PAUSA" {
		rememberNativeTake(selected, track)
	}
	send(w, map[string]any{"entry": selected, "track": track, "clock": clockReady})
}

// An automatic playout skip never removes a changed/reordered item, a PAUSA,
// a commercial or the following music. The error is returned to the browser
// for operator visibility and audit history.
func (a *App) skipFailedSpeechHead(entryID string) (Entry, error) {
	var skipped Entry
	err := a.store.update(func(st *State) error {
		if entryID == "" || st.PauseHold || len(st.Queue) == 0 || st.Queue[0].ID != entryID {
			return errors.New("a fila mudou; nenhum comando foi pulado")
		}
		head := st.Queue[0]
		if !strings.HasPrefix(head.TrackID, speechPrefix) && !strings.HasPrefix(head.TrackID, smartPrefix) {
			return errors.New("o próximo item não é uma locução TTS")
		}
		skipped = head
		st.Queue = st.Queue[1:]
		return nil
	})
	return skipped, err
}

func (a *App) editTrack(w http.ResponseWriter, r *http.Request) {
	var q struct {
		ID          string       `json:"id"`
		Title       string       `json:"title"`
		Artist      string       `json:"artist"`
		Kind        string       `json:"kind"`
		Duration    float64      `json:"duration"`
		Code        *string      `json:"code"`
		BedID       *string      `json:"bedId"`
		Remove      bool         `json:"remove"`
		Edit        *AudioEdit   `json:"edit"`
		ClearEdit   bool         `json:"clearEdit"`
		Chorus      *AudioChorus `json:"chorus"`
		ClearChorus bool         `json:"clearChorus"`
		Stamp       *AudioStamp  `json:"stamp"`
		ClearStamp  bool         `json:"clearStamp"`
	}
	if !decode(w, r, &q) {
		return
	}
	done(w, a.store.update(func(st *State) error {
		for i, t := range st.Tracks {
			if t.ID != q.ID {
				continue
			}
			if q.Remove {
				if t.Kind == "jingle" && !st.Settings.AllowRemoveJingles {
					return errors.New("a exclusão de vinhetas está bloqueada em Ajustes > Regras")
				}
				for _, c := range st.SpeechCommands {
					if c.BedID == q.ID {
						return errors.New("trilha usada por comando TTS; altere o comando primeiro")
					}
				}
				for _, en := range st.Queue {
					if en.Speech != nil && en.Speech.TrackID == q.ID {
						return errors.New("áudio preparado para comando TTS na fila; remova o comando primeiro")
					}
				}
				if name := templateReference(st, q.ID); name != "" {
					return errors.New("este áudio é usado no roteiro " + name + "; edite o roteiro primeiro")
				}
				if stampReference(st, q.ID) {
					return errors.New("esta vinheta é usada como carimbo; remova o vínculo primeiro")
				}
				for _, c := range st.Campaigns {
					if c.TrackID == q.ID {
						return errors.New("este áudio está em uma programação comercial; remova-a primeiro")
					}
				}
				if st.Settings.VoiceBedID == q.ID {
					return errors.New("esta é a trilha padrão das locuções; altere a configuração primeiro")
				}
				for _, clip := range st.Tracks {
					if clip.BedID == q.ID {
						return errors.New("esta trilha está vinculada a uma locução; remova o vínculo primeiro")
					}
				}
				for _, sc := range st.Schedules {
					for _, id := range sc.TrackIDs {
						if id == q.ID {
							return errors.New("este áudio está em um bloco agendado; remova o bloco primeiro")
						}
					}
				}
				st.Tracks = append(st.Tracks[:i], st.Tracks[i+1:]...)
				queue := []Entry{}
				for _, en := range st.Queue {
					if en.TrackID != q.ID {
						queue = append(queue, en)
					}
				}
				st.Queue = queue
				for j, id := range st.Carts {
					if id == q.ID {
						st.Carts[j] = ""
					}
				}
				for j, id := range st.Carts2 {
					if id == q.ID { st.Carts2[j] = "" }
				}
				return nil
			}
			for _, c := range st.Campaigns {
				if c.TrackID == q.ID && q.Kind != "commercial" {
					return errors.New("a categoria deve continuar Comercial enquanto houver inserções programadas")
				}
			}
			if q.Kind != "bed" {
				for _, c := range st.SpeechCommands {
					if c.BedID == q.ID {
						return errors.New("mantenha Trilha enquanto este áudio estiver em um comando TTS")
					}
				}
			}
			if q.Kind != "jingle" && stampReference(st, q.ID) {
				return errors.New("esta vinheta é usada como carimbo; mantenha a categoria Vinheta ou remova o vínculo")
			}
			if !validKind(q.Kind) || strings.TrimSpace(q.Title) == "" || len(q.Title) > 300 || len(q.Artist) > 300 || !finite(q.Duration) || q.Duration < 0 {
				return errors.New("dados do áudio inválidos")
			}
			if q.Code != nil {
				code := normalizedCode(*q.Code)
				if code == "" && !st.ManualCodesOnly {
					return errors.New("o código não pode ficar vazio")
				}
				st.Tracks[i].Code = code
			}
			if q.BedID != nil {
				if *q.BedID != "" && *q.BedID != "none" {
					bed, ok := a.store.trackLocked(*q.BedID)
					if !ok || bed.Kind != "bed" {
						return errors.New("selecione uma trilha válida")
					}
				}
				st.Tracks[i].BedID = *q.BedID
			}
			if q.ClearEdit {
				st.Tracks[i].Edit = nil
			} else if q.Edit != nil {
				if e := validateAudioEdit(q.Edit, q.Duration); e != nil {
					return e
				}
				v := *q.Edit
				if v.Gain == 1 && v.In == 0 && v.Out == 0 && v.Segue == 0 && v.TransitionSeconds == nil && v.FadeIn == nil && v.FadeOut == nil {
					st.Tracks[i].Edit = nil
				} else {
					st.Tracks[i].Edit = &v
				}
			}
			st.Tracks[i].Title = q.Title
			st.Tracks[i].Artist = q.Artist
			st.Tracks[i].Kind = q.Kind
			st.Tracks[i].Duration = q.Duration
			if q.ClearChorus {
				st.Tracks[i].Chorus = nil
			} else if q.Chorus != nil {
				if e := validateAudioChorus(q.Chorus, q.Duration); e != nil {
					return e
				}
				v := *q.Chorus
				st.Tracks[i].Chorus = &v
			}
			if q.ClearStamp {
				st.Tracks[i].Stamp = nil
			} else if q.Stamp != nil {
				v := *q.Stamp
				st.Tracks[i].Stamp = &v
			}
			return validateAudioStamp(st, st.Tracks[i], true)
		}
		return errors.New("áudio não encontrado")
	}))
}
func (a *App) settings(w http.ResponseWriter, r *http.Request) {
	var q Settings
	if !decode(w, r, &q) {
		return
	}
	q.AutoFill = false // LAB 2L: a saved legacy option cannot silently reactivate shuffle.
	if !validSettings(q) {
		fail(w, errors.New("configuração inválida"), 400)
		return
	}
	limitsChanged := false
	err := a.store.update(func(st *State) error {
		if err := shortcutCartCollision(q.Shortcuts, st.CartOptions); err != nil {
			return err
		}
		if err := shortcutCartCollision(q.Shortcuts, st.CartOptions2); err != nil { return err }
		if q.ClockPresetID != "" {
			if _, ok := presetIn(st, q.ClockPresetID); !ok {
				return errors.New("voz TTS do HC não encontrada")
			}
		}
		if q.VoiceBedID != "" {
			bed, ok := a.store.trackLocked(q.VoiceBedID)
			if !ok || bed.Kind != "bed" {
				return errors.New("trilha padrão inválida")
			}
		}
		if q.TextPlanEnabled && strings.TrimSpace(q.TextPlanPath) == "" {
			return errors.New("informe o arquivo TXT ou a pasta de grades")
		}
		if q.MapPlanEnabled && strings.TrimSpace(q.MapPlanPath) == "" {
			return errors.New("informe a pasta MAPA com os blocos comerciais")
		}
		if q.TextPlanEnabled && q.MapPlanEnabled && pathKey(q.TextPlanPath) == pathKey(q.MapPlanPath) {
			return errors.New("selecione pastas ou arquivos diferentes para GRADE e MAPA")
		}
		limitsChanged = st.Settings.GradeBlockMinutes != q.GradeBlockMinutes || st.Settings.MapBlockMinutes != q.MapBlockMinutes || st.Settings.BlockOverrunSeconds != q.BlockOverrunSeconds
		st.Settings = q
		return nil
	})
	if err == nil && limitsChanged {
		// Alterar os minutos deve atualizar também os blocos TXT ainda intactos
		// na fila, sem interromper a música que já começou nem editar os TXT.
		a.store.planWriteMu.Lock()
		_, err = a.store.reconcileTXTQueue(time.Now(), q, true)
		a.store.planWriteMu.Unlock()
	}
	done(w, err)
}
func (a *App) schedule(w http.ResponseWriter, r *http.Request) {
	var q struct {
		Schedule Schedule `json:"schedule"`
		Remove   bool     `json:"remove"`
	}
	if !decode(w, r, &q) {
		return
	}
	done(w, a.store.update(func(st *State) error {
		if q.Remove {
			for i, sc := range st.Schedules {
				if sc.ID == q.Schedule.ID {
					st.Schedules = append(st.Schedules[:i], st.Schedules[i+1:]...)
					return nil
				}
			}
			return errors.New("bloco não encontrado")
		}
		if e := validateSchedule(q.Schedule); e != nil {
			return e
		}
		for _, id := range q.Schedule.TrackIDs {
			if !entryExists(st, id) {
				return errors.New("áudio do bloco não encontrado")
			}
		}
		if q.Schedule.ID == "" {
			q.Schedule.ID = uid()
			st.Schedules = append(st.Schedules, q.Schedule)
		} else {
			for i, sc := range st.Schedules {
				if sc.ID == q.Schedule.ID {
					st.Schedules[i] = q.Schedule
					return nil
				}
			}
			return errors.New("bloco não encontrado")
		}
		return nil
	}))
}
func (a *App) event(w http.ResponseWriter, r *http.Request) {
	if !a.requireLease(w, r) {
		return
	}
	var ev Event
	if !decode(w, r, &ev) {
		return
	}
	switch ev.Action {
	case "inicio", "fim", "transicao", "interrompido", "erro", "pausa", "retomada", "silencio", "pausa_grade", "play_grade":
	default:
		fail(w, errors.New("evento inválido"), 400)
		return
	}
	if len(ev.EntryID) > 128 || len(ev.Code) > 32 || len(ev.Source) > 1000 || !finite(ev.Duration) || !finite(ev.PlayedSeconds) || ev.Duration < 0 || ev.PlayedSeconds < 0 {
		fail(w, errors.New("dados de reprodução inválidos"), 400)
		return
	}
	if len(ev.Detail) > 1000 {
		ev.Detail = ev.Detail[:1000]
	}
	if ev.Channel != "programa" && ev.Channel != "cart" && ev.Channel != "trilha" && ev.Channel != "pre-escuta" && ev.Channel != "carimbo" {
		fail(w, errors.New("canal inválido"), 400)
		return
	}
	a.store.mu.Lock()
	e := a.store.eventLocked(ev)
	a.store.mu.Unlock()
	done(w, e)
}
func (a *App) history(w http.ResponseWriter, r *http.Request) {
	a.store.mu.Lock()
	events, e := a.store.eventsLocked(2000)
	a.store.mu.Unlock()
	if e != nil {
		fail(w, e, 500)
		return
	}
	if r.URL.Query().Get("download") == "1" {
		w.Header().Set("Content-Disposition", "attachment; filename=historico-catarina.json")
	}
	send(w, events)
}
func (a *App) backup(w http.ResponseWriter, r *http.Request) {
	a.store.mu.Lock()
	defer a.store.mu.Unlock()
	w.Header().Set("Content-Disposition", "attachment; filename=catarina-cadastros-"+time.Now().Format("20060102-1504")+".json")
	send(w, a.store.state)
}
func (a *App) exportM3U(w http.ResponseWriter, r *http.Request) {
	a.store.mu.Lock()
	defer a.store.mu.Unlock()
	w.Header().Set("Content-Type", "audio/x-mpegurl; charset=utf-8")
	w.Header().Set("Content-Disposition", "attachment; filename=catarina-fila.m3u8")
	fmt.Fprintln(w, "#EXTM3U")
	for _, q := range a.store.state.Queue {
		if t, ok := a.store.trackLocked(q.TrackID); ok {
			title := strings.NewReplacer("\r", " ", "\n", " ").Replace(t.Title)
			fmt.Fprintf(w, "#EXTINF:%d,%s\n%s\n", int(t.Duration), title, t.Path)
		}
	}
}
func (a *App) media(w http.ResponseWriter, r *http.Request) {
	a.store.mu.Lock()
	t, ok := a.store.trackLocked(r.PathValue("id"))
	a.store.mu.Unlock()
	if !ok {
		http.NotFound(w, r)
		return
	}
	f, e := os.Open(t.Path)
	if e != nil {
		fail(w, errors.New("arquivo ausente: verifique a pasta de origem"), 404)
		return
	}
	defer f.Close()
	info, e := f.Stat()
	if e != nil || !info.Mode().IsRegular() {
		http.NotFound(w, r)
		return
	}
	if r.URL.Query().Get("download") == "1" {
		w.Header().Set("Content-Disposition", mime.FormatMediaType("attachment", map[string]string{"filename": filepath.Base(t.Path)}))
	}
	http.ServeContent(w, r, filepath.Base(t.Path), info.ModTime(), f)
}

// Resolve a pending teaser while the previous track is still playing. The
// operator's queue stays in place; only the linked music selection is saved.
func (a *App) prepareChorus(w http.ResponseWriter, r *http.Request) {
	if !a.requireLease(w, r) {
		return
	}
	var q struct {
		EntryID string `json:"entryId"`
	}
	if !decode(w, r, &q) {
		return
	}
	var clip Track
	err := a.store.update(func(st *State) error {
		if len(st.Queue) == 0 || st.Queue[0].TrackID != "@REFRAO" || st.Queue[0].ID != q.EntryID {
			return errors.New("REFRAO: a posição da fila mudou; atualize a grade")
		}
		var e error
		clip, e = a.store.resolveEntry(st, "@REFRAO", false)
		return e
	})
	if err != nil {
		fail(w, err, 409)
		return
	}
	send(w, map[string]any{"trackId": clip.ID, "start": clip.Edit.In, "length": clip.Edit.Out - clip.Edit.In, "title": clip.Title, "entryId": q.EntryID})
}
