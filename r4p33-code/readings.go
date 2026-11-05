package main

import (
	"encoding/binary"
	"errors"
	"fmt"
	"net/http"
	"os"
	"path/filepath"
	"reflect"
	"sort"
	"strings"
	"time"
	"unicode/utf16"
	"unicode/utf8"
)

// Every reading has its own editable .TXT file in Textos, preferably under
// the chosen media root; the isolated profile is a safe pre-root fallback.
// The registry only stores display metadata: the live text is read from disk
// when the presenter reaches it, so external edits never become stale.
const readingPrefix = "@LEITURA:"

type LiveReading struct {
	Code  string `json:"code"`
	Title string `json:"title"`
	BedID string `json:"bedId,omitempty"`
}

func readingDir(s *Store) string {
	if root := strings.TrimSpace(s.state.Settings.MediaRoot); root != "" {
		folder := filepath.Join(root, "Textos")
		if info, err := os.Stat(folder); err == nil && info.IsDir() {
			return folder
		}
	}
	return s.readingRoot
}

func installationFolder(name, fallback string) string {
	if path, err := os.Executable(); err == nil {
		// Test binaries run from a shared temporary Go build directory. Keep
		// every test's editable TXT fixtures inside its own sandbox instead.
		if strings.HasSuffix(strings.ToLower(path), ".test") || strings.HasSuffix(strings.ToLower(path), ".test.exe") {
			return filepath.Join(fallback, name)
		}
		return filepath.Join(filepath.Dir(path), name)
	}
	return filepath.Join(fallback, name)
}

// Migrate older readings without overwriting files that were edited manually.
func migrateLegacyReadings(oldFolder, newFolder string) error {
	if filepath.Clean(oldFolder) == filepath.Clean(newFolder) {
		return nil
	}
	files, err := os.ReadDir(oldFolder)
	if os.IsNotExist(err) {
		return nil
	}
	if err != nil {
		return err
	}
	for _, f := range files {
		if f.IsDir() || !strings.EqualFold(filepath.Ext(f.Name()), ".txt") {
			continue
		}
		data, err := os.ReadFile(filepath.Join(oldFolder, f.Name()))
		if err != nil {
			return err
		}
		to, err := os.OpenFile(filepath.Join(newFolder, f.Name()), os.O_WRONLY|os.O_CREATE|os.O_EXCL, 0600)
		if os.IsExist(err) {
			continue
		}
		if err != nil {
			return err
		}
		_, writeErr := to.Write(data)
		closeErr := to.Close()
		if writeErr != nil {
			return writeErr
		}
		if closeErr != nil {
			return closeErr
		}
	}
	return nil
}

// Windows Notepad may use UTF-8, UTF-8 with BOM, or UTF-16.
func decodeNotepadTXT(data []byte) (string, error) {
	if len(data) > 128*1024 {
		return "", errors.New("TXT maior que 128 KB")
	}
	if len(data) >= 2 && (data[0] == 0xff && data[1] == 0xfe || data[0] == 0xfe && data[1] == 0xff) {
		if (len(data)-2)%2 != 0 {
			return "", errors.New("TXT UTF-16 incompleto")
		}
		little := data[0] == 0xff
		units := make([]uint16, 0, (len(data)-2)/2)
		for i := 2; i < len(data); i += 2 {
			if little {
				units = append(units, binary.LittleEndian.Uint16(data[i:]))
			} else {
				units = append(units, binary.BigEndian.Uint16(data[i:]))
			}
		}
		return strings.TrimSpace(string(utf16.Decode(units))), nil
	}
	text := strings.TrimPrefix(string(data), "\ufeff")
	if !utf8.ValidString(text) {
		return "", errors.New("TXT precisa estar em UTF-8 ou UTF-16 (Bloco de Notas)")
	}
	return strings.TrimSpace(text), nil
}

func readingCode(ref string) string { return strings.TrimPrefix(ref, readingPrefix) }

func readingPath(s *Store, code string) (string, error) {
	if !codePattern.MatchString(code) || code != normalizedCode(code) || reservedCode(code) {
		return "", errors.New("código de leitura inválido")
	}
	return filepath.Join(readingDir(s), code+".txt"), nil
}

func readingTitle(st *State, code string) string {
	for _, reading := range st.Readings {
		if reading.Code == code {
			return reading.Title
		}
	}
	return strings.ReplaceAll(code, "_", " ")
}

func readingCodeConflict(st *State, code string) bool {
	if reservedCode(code) || code == "VHT" {
		return true
	}
	for _, t := range st.Tracks {
		if normalizedCode(t.Code) == code {
			return true
		}
	}
	for _, p := range st.AudioFolders {
		if p.Code == code {
			return true
		}
	}
	for _, c := range st.SpeechCommands {
		if c.Code == code {
			return true
		}
	}
	for _, c := range st.SmartScripts {
		if c.Code == code {
			return true
		}
	}
	return false
}

func (s *Store) readingCatalog(st *State) ([]LiveReading, error) {
	items, err := os.ReadDir(readingDir(s))
	if err != nil {
		return nil, err
	}
	readings := make([]LiveReading, 0, len(items))
	seen := map[string]bool{}
	for _, item := range items {
		if item.IsDir() || !strings.EqualFold(filepath.Ext(item.Name()), ".txt") {
			continue
		}
		code := normalizedCode(strings.TrimSuffix(item.Name(), filepath.Ext(item.Name())))
		if !codePattern.MatchString(code) || readingCodeConflict(st, code) || seen[code] {
			continue
		}
		if !strings.EqualFold(item.Name(), code+".txt") {
			continue
		}
		seen[code] = true
		bedID := ""
		for _, old := range st.Readings {
			if old.Code == code {
				bedID = old.BedID
				break
			}
		}
		readings = append(readings, LiveReading{Code: code, Title: readingTitle(st, code), BedID: bedID})
	}
	sort.Slice(readings, func(i, j int) bool { return readings[i].Code < readings[j].Code })
	return readings, nil
}

func (s *Store) syncReadings(now time.Time, force bool) (bool, error) {
	s.mu.Lock()
	defer s.mu.Unlock()
	if !force && !s.lastReadingScan.IsZero() && now.Sub(s.lastReadingScan) < 5*time.Second {
		return false, nil
	}
	s.lastReadingScan = now
	readings, err := s.readingCatalog(&s.state)
	if err != nil {
		return false, err
	}
	if reflect.DeepEqual(readings, s.state.Readings) {
		return false, nil
	}
	s.state.Readings = readings
	return true, s.saveLocked()
}

func (s *Store) loadReading(st *State, code string) (Track, error) {
	file, err := readingPath(s, code)
	if err != nil {
		return Track{}, err
	}
	data, err := os.ReadFile(file)
	if err != nil {
		return Track{}, fmt.Errorf("TXT de leitura %s não encontrado; confira a pasta LEITURA: %w", code, err)
	}
	text, err := decodeNotepadTXT(data)
	if err != nil {
		return Track{}, fmt.Errorf("TXT %s: %w", code, err)
	}
	if text == "" {
		return Track{}, fmt.Errorf("TXT de leitura %s está vazio", code)
	}
	var bedID string
	for _, reading := range st.Readings {
		if reading.Code == code {
			bedID = reading.BedID
			break
		}
	}
	return Track{ID: readingPrefix + code, Code: code, Title: "LEITURA AO VIVO · " + readingTitle(st, code), Kind: "reading", ReadingText: text, BedID: bedID}, nil
}

func (a *App) readingsInfo(w http.ResponseWriter, r *http.Request) {
	if _, err := a.store.syncReadings(time.Now(), true); err != nil {
		fail(w, err, 500)
		return
	}
	a.store.mu.Lock()
	defer a.store.mu.Unlock()
	send(w, map[string]any{"folder": readingDir(a.store), "readings": a.store.state.Readings})
}

func (a *App) readingInfo(w http.ResponseWriter, r *http.Request) {
	code := normalizedCode(r.PathValue("code"))
	a.store.mu.Lock()
	defer a.store.mu.Unlock()
	t, err := a.store.loadReading(&a.store.state, code)
	if err != nil {
		fail(w, err, 404)
		return
	}
	send(w, map[string]any{"code": code, "title": readingTitle(&a.store.state, code), "text": t.ReadingText, "bedId": t.BedID})
}

func (a *App) saveReading(w http.ResponseWriter, r *http.Request) {
	if !a.requireLease(w, r) {
		return
	}
	var q struct {
		Code  string `json:"code"`
		Title string `json:"title"`
		Text  string `json:"text"`
		BedID string `json:"bedId"`
	}
	if !decode(w, r, &q) {
		return
	}
	code := normalizedCode(q.Code)
	if code == "" {
		// The code is reserved and saved before creating the TXT so two
		// concurrent requests cannot receive the same reading identifier.
		if err := a.store.update(func(st *State) error {
			code = nextAvailableCode(st, "R")
			return nil
		}); err != nil {
			fail(w, err, 500)
			return
		}
	}
	// Do not create arbitrary media folders. Textos is the one explicit
	// destination requested for new live-reading TXT documents.
	a.store.mu.Lock()
	selectedRoot := strings.TrimSpace(a.store.state.Settings.MediaRoot)
	a.store.mu.Unlock()
	if selectedRoot != "" {
		folder := filepath.Join(selectedRoot, "Textos")
		if err := os.MkdirAll(folder, 0700); err != nil {
			fail(w, fmt.Errorf("não foi possível preparar Textos: %w", err), 500)
			return
		}
		if err := migrateLegacyReadings(a.store.readingRoot, folder); err != nil {
			fail(w, fmt.Errorf("não foi possível preservar os textos anteriores: %w", err), 500)
			return
		}
	}
	file, err := readingPath(a.store, code)
	if err != nil {
		fail(w, err, 400)
		return
	}
	q.Title = strings.TrimSpace(q.Title)
	q.Text = strings.TrimSpace(q.Text)
	if len(q.Title) == 0 || utf8.RuneCountInString(q.Title) > 160 || q.Text == "" || len(q.Text) > 128*1024 || !utf8.ValidString(q.Text) {
		fail(w, errors.New("informe um título (até 160 caracteres) e um texto UTF-8 válido (até 128 KB)"), 400)
		return
	}
	a.store.mu.Lock()
	conflict := readingCodeConflict(&a.store.state, code)
	if q.BedID != "" {
		bed, ok := a.store.trackLocked(q.BedID)
		if !ok || bed.Kind != "bed" {
			a.store.mu.Unlock()
			fail(w, errors.New("trilha de leitura não encontrada"), 400)
			return
		}
	}
	a.store.mu.Unlock()
	if conflict {
		fail(w, errors.New("código já usado por áudio, pasta ou comando; escolha outro código"), 400)
		return
	}
	// Preserve the last good text before replacing a file also editable externally.
	if previous, e := os.ReadFile(file); e == nil {
		if e = os.WriteFile(file+".bak", previous, 0600); e != nil {
			fail(w, e, 500)
			return
		}
	}
	if err := os.WriteFile(file, []byte(q.Text+"\n"), 0600); err != nil {
		fail(w, err, 500)
		return
	}
	err = a.store.update(func(st *State) error {
		for i := range st.Readings {
			if st.Readings[i].Code == code {
				st.Readings[i].Title = q.Title
				st.Readings[i].BedID = q.BedID
				return nil
			}
		}
		st.Readings = append(st.Readings, LiveReading{Code: code, Title: q.Title, BedID: q.BedID})
		sort.Slice(st.Readings, func(i, j int) bool { return st.Readings[i].Code < st.Readings[j].Code })
		return nil
	})
	if err != nil {
		fail(w, err, 500)
		return
	}
	send(w, map[string]any{"ok": true, "code": code, "path": file})
}
