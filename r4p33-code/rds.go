package main

import (
	"errors"
	"os"
	"path/filepath"
	"strings"
)

// O player de streaming lê sempre o mesmo arquivo: RDS/musica_atual.txt.
// O conteúdo é uma única linha UTF-8: ARTISTA - música ou aviso comercial.
const rdsMusicFilename = "musica_atual.txt"
const rdsCompatibilityFilename = "RDS.txt"

func openRDSFolder(dataDir string) (string, error) {
	// Metadata is an internal runtime file, not a radio media directory.
	// Keep it out of the folder containing the portable EXE.
	for _, dir := range []string{filepath.Join(dataDir, "RDS")} {
		if err := os.MkdirAll(dir, 0700); err != nil {
			return "", err
		}
		file, err := os.OpenFile(filepath.Join(dir, rdsMusicFilename), os.O_WRONLY|os.O_CREATE|os.O_EXCL, 0600)
		if errors.Is(err, os.ErrExist) {
			// Keep both output names for streaming encoders: legacy
			// musica_atual.txt and the station-requested RDS.txt.
			if _, e := os.Stat(filepath.Join(dir, rdsCompatibilityFilename)); errors.Is(e, os.ErrNotExist) {
				if original, readErr := os.ReadFile(filepath.Join(dir, rdsMusicFilename)); readErr == nil {
					_ = os.WriteFile(filepath.Join(dir, rdsCompatibilityFilename), original, 0600)
				}
			}
			return dir, nil // Preserve the last song when the app restarts.
		}
		if err != nil {
			return "", err
		}
		if err := file.Close(); err != nil {
			return "", err
		}
		if err := os.WriteFile(filepath.Join(dir, rdsCompatibilityFilename), []byte{}, 0600); err != nil {
			return "", err
		}
		return dir, nil
	}
	return "", errors.New("não foi possível criar o arquivo de metadados")
}

func (s *Store) writeCurrentMusicRDS(t Track) error {
	if t.Kind != "music" {
		return nil
	}
	title := strings.ToLower(strings.Join(strings.Fields(t.Title), " "))
	if title == "" {
		return nil
	}
	artist := strings.ToUpper(strings.Join(strings.Fields(t.Artist), " "))
	if artist != "" {
		title = artist + " - " + title
	}
	return s.writeRDSLine(title)
}

func (s *Store) writeRDSLine(value string) error {
	// Do not allow metadata line breaks or extra control characters in the TXT.
	line := strings.Join(strings.Fields(value), " ")
	if line == "" {
		return nil
	}
	if err := writeRDSOutput(s.rdsRoot, rdsMusicFilename, line); err != nil {
		return err
	}
	return writeRDSOutput(s.rdsRoot, rdsCompatibilityFilename, line)
}

func writeRDSOutput(folder, filename, line string) error {
	file, err := os.CreateTemp(folder, "rds-*.tmp")
	if err != nil {
		return err
	}
	tmp := file.Name()
	defer os.Remove(tmp)
	if _, err = file.WriteString(line); err == nil {
		err = file.Sync()
	}
	if closeErr := file.Close(); err == nil {
		err = closeErr
	}
	if err != nil {
		return err
	}
	path := filepath.Join(folder, filename)
	if err := os.Rename(tmp, path); err != nil {
		// Some Windows streaming programs keep the TXT opened without delete
		// sharing. Update in place in that case instead of losing RDS output.
		return os.WriteFile(path, []byte(line), 0600)
	}
	return nil
}
