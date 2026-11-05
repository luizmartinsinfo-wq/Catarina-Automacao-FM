package main

import (
	"bytes"
	"errors"
	"image/png"
	"io"
	"net/http"
	"os"
	"path/filepath"
)

// Keep the logo in the existing profile data directory. It is neither an
// audio folder nor a generated code, and it never changes station audio.
const studioLogoName = "logo-estudio.png"
const studioLogoLimit = 2 << 20 // 2 MiB for a transparent PNG.

func (a *App) studioLogo(w http.ResponseWriter, r *http.Request) {
	path := filepath.Join(a.store.dir, studioLogoName)
	switch r.Method {
	case http.MethodGet:
		content, err := os.ReadFile(path)
		if errors.Is(err, os.ErrNotExist) {
			http.NotFound(w, r)
			return
		}
		if err != nil {
			fail(w, errors.New("não foi possível carregar a logo"), 500)
			return
		}
		w.Header().Set("Content-Type", "image/png")
		_, _ = w.Write(content)
	case http.MethodPost:
		if !a.requireLease(w, r) {
			return
		}
		r.Body = http.MaxBytesReader(w, r.Body, studioLogoLimit+64<<10)
		file, _, err := r.FormFile("logo")
		if err != nil {
			fail(w, errors.New("selecione um arquivo PNG válido de até 2 MB"), 400)
			return
		}
		defer file.Close()
		content, err := io.ReadAll(io.LimitReader(file, studioLogoLimit+1))
		if err != nil || len(content) == 0 || len(content) > studioLogoLimit {
			fail(w, errors.New("a logo deve ter no máximo 2 MB"), 400)
			return
		}
		if err := validateStudioLogo(content); err != nil {
			fail(w, err, 400)
			return
		}
		if err := writeStudioLogo(path, content); err != nil {
			fail(w, errors.New("não foi possível salvar a logo"), 500)
			return
		}
		send(w, map[string]bool{"ok": true})
	case http.MethodDelete:
		if !a.requireLease(w, r) {
			return
		}
		if err := os.Remove(path); err != nil && !errors.Is(err, os.ErrNotExist) {
			fail(w, errors.New("não foi possível remover a logo"), 500)
			return
		}
		send(w, map[string]bool{"ok": true})
	default:
		w.WriteHeader(http.StatusMethodNotAllowed)
	}
}

func validateStudioLogo(data []byte) error {
	// Reject JPEG, SVG and arbitrary file contents before decoding.
	if len(data) < 8 || !bytes.Equal(data[:8], []byte("\x89PNG\r\n\x1a\n")) {
		return errors.New("a imagem deve ser PNG; prefira fundo transparente")
	}
	config, err := png.DecodeConfig(bytes.NewReader(data))
	if err != nil || config.Width < 1 || config.Height < 1 || config.Width > 2048 || config.Height > 2048 {
		return errors.New("PNG inválido ou maior que 2048 × 2048 pixels")
	}
	if _, err = png.Decode(bytes.NewReader(data)); err != nil {
		return errors.New("o PNG está incompleto ou corrompido")
	}
	return nil
}

func writeStudioLogo(path string, data []byte) error {
	tmp, err := os.CreateTemp(filepath.Dir(path), ".logo-estudio-*.png")
	if err != nil {
		return err
	}
	defer os.Remove(tmp.Name())
	if err = tmp.Chmod(0600); err == nil {
		_, err = tmp.Write(data)
	}
	if closeErr := tmp.Close(); err == nil {
		err = closeErr
	}
	if err != nil {
		return err
	}
	return os.Rename(tmp.Name(), path)
}
