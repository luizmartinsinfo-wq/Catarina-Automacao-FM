package main

import (
	"crypto/sha256"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"slices"
	"strings"
	"time"
)

// The Catarina Maker / Mapa TXT remains authoritative. This small, private
// journal saves the operator's changes separately from both TXT and cadastro.
// No operation in this file writes to the media library or the original TXT.
const operatorGradeFile = "grade-operador.json"

type savedOperatorGrade struct {
	Version int                     `json:"version"`
	Edits   map[string]livePlanEdit `json:"edits"`
}

func operatorSourceSignature(line string) string {
	sum := sha256.Sum256([]byte(strings.TrimSpace(line)))
	return hex.EncodeToString(sum[:])
}

func (s *Store) loadOperatorGrade() {
	s.livePlanEdits = map[string]livePlanEdit{}
	path := filepath.Join(s.dir, operatorGradeFile)
	b, err := os.ReadFile(path)
	if errors.Is(err, os.ErrNotExist) {
		return
	}
	if err != nil || len(b) > 2<<20 {
		s.livePlanReadOnly = true
		s.livePlanError = "Não foi possível ler a grade local; arquivo preservado: " + path
		return
	}
	var saved savedOperatorGrade
	if err = json.Unmarshal(b, &saved); err != nil || saved.Version != 1 || saved.Edits == nil {
		s.livePlanReadOnly = true
		s.livePlanError = "Grade local com formato inválido; arquivo preservado: " + path
		return
	}
	for key, edit := range saved.Edits {
		separator := strings.LastIndex(key, "/")
		if separator < 1 || separator == len(key)-1 || edit.Source == "" || edit.File == "" || edit.BaseRevision == "" || edit.OriginalSignature == "" ||
			len(edit.Codes) > 250 || len(edit.Codes) != len(edit.References) || len(edit.Selected) != len(edit.References) ||
			(edit.Source != "GRADE" && edit.Source != "MAPA") || !filepath.IsAbs(edit.File) {
			s.livePlanReadOnly = true
			s.livePlanError = "Grade local contém dados inválidos; arquivo preservado: " + path
			s.livePlanEdits = map[string]livePlanEdit{}
			return
		}
		if _, err := time.Parse("2006-01-02", key[separator+1:]); err != nil {
			s.livePlanReadOnly = true
			s.livePlanError = "Grade local contém data inválida; arquivo preservado: " + path
			s.livePlanEdits = map[string]livePlanEdit{}
			return
		}
		s.livePlanEdits[key] = edit.clone()
	}
}

// Store.mu must be held. Atomically replace only the operator journal;
// if it cannot be saved, the caller restores the previous in-memory map.
func (s *Store) saveOperatorGradeLocked() error {
	if s.livePlanReadOnly {
		return errors.New(s.livePlanError)
	}
	data, err := json.MarshalIndent(savedOperatorGrade{Version: 1, Edits: s.livePlanEdits}, "", "  ")
	if err != nil {
		return err
	}
	temp, err := os.CreateTemp(s.dir, "grade-operador-*.tmp")
	if err != nil {
		return err
	}
	tempPath := temp.Name()
	defer os.Remove(tempPath)
	if err = temp.Chmod(0600); err == nil {
		_, err = temp.Write(data)
	}
	if err == nil {
		err = temp.Sync()
	}
	closeErr := temp.Close()
	if err == nil {
		err = closeErr
	}
	if err != nil {
		return err
	}
	if err = os.Rename(tempPath, filepath.Join(s.dir, operatorGradeFile)); err == nil {
		s.livePlanError = ""
	}
	return err
}

func copyLivePlanMap(input map[string]livePlanEdit) map[string]livePlanEdit {
	out := make(map[string]livePlanEdit, len(input))
	for k, edit := range input {
		out[k] = edit.clone()
	}
	return out
}

// Store.mu must be held. No operation is acknowledged until disk persistence
// succeeds. Existing changes survive normal application restart.
func (s *Store) commitOperatorGradeLocked(key string, edit *livePlanEdit) error {
	previous := copyLivePlanMap(s.livePlanEdits)
	if edit == nil {
		delete(s.livePlanEdits, key)
	} else {
		s.livePlanEdits[key] = edit.clone()
	}
	if err := s.saveOperatorGradeLocked(); err != nil {
		s.livePlanEdits = previous
		return fmt.Errorf("não foi possível salvar a grade local: %w", err)
	}
	s.lastTXTFeed = time.Time{}
	return nil
}

// Called with Store.mu. A Maker edit in a DIFFERENT clock block updates its
// TXT revision without displacing this block's saved sequence. A change to
// the SAME block suspends the operator override and raises an explicit choice.
func (s *Store) reconcileOperatorGradeLocked(file, contents, revision string, schedules []Schedule) {
	if len(s.livePlanEdits) == 0 {
		return
	}
	previous := copyLivePlanMap(s.livePlanEdits)
	changed := false
	for key, edit := range s.livePlanEdits {
		if pathKey(edit.File) != pathKey(file) || edit.BaseRevision == revision || edit.Conflict {
			continue
		}
		dateSep := strings.LastIndex(key, "/")
		if dateSep < 0 {
			continue
		}
		day, err := time.Parse("2006-01-02", key[dateSep+1:])
		if err != nil {
			continue
		}
		found := false
		for _, block := range schedules {
			if block.ID != key[:dateSep] || !slices.Contains(block.Days, int(day.Weekday())) {
				continue
			}
			line, _, ok := findTXTBlockLine(contents, file, int(day.Weekday()), block.At)
			if ok {
				lines := strings.Split(contents, "\n")
				if line >= 0 && line < len(lines) && operatorSourceSignature(lines[line]) == edit.OriginalSignature {
					edit.BaseRevision = revision
					edit.Revision = livePlanRevision(revision, edit.Codes, edit.Selected)
					found = true
				}
			}
			break
		}
		if !found {
			edit.Conflict = true
		}
		s.livePlanEdits[key] = edit
		changed = true
	}
	if !changed {
		return
	}
	if err := s.saveOperatorGradeLocked(); err != nil {
		s.livePlanEdits = previous
		s.livePlanError = "Falha ao sincronizar a grade local: " + err.Error()
	} else {
		s.lastTXTFeed = time.Time{}
	}
}
