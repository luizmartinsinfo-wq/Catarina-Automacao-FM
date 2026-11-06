package main

import (
	"crypto/sha256"
	"encoding/hex"
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"strings"
	"time"
)

// /api/take may synthesize @HC as in-memory WAV/MP3 data. The official
// WASAPI mixer, however, is deliberately limited to registered file-backed
// tracks. Stage exactly those validated clock bytes before removing @HC
// from the queue, without changing the audio mixer or the TTS provider.
func stageNativeClock(root string, media *ClockMedia) error {
	if media == nil || media.Track.ID != "@HC" || len(media.Audio) == 0 || media.Minute <= 0 {
		return errors.New("hora certa sem audio pronto para a saida WASAPI")
	}
	ext := ""
	switch media.MIME {
	case "audio/wav":
		ext = ".wav"
	case "audio/mpeg":
		ext = ".mp3"
	default:
		return fmt.Errorf("formato da hora certa nao suportado no WASAPI: %s", media.MIME)
	}
	dir := filepath.Join(root, "hc-wasapi")
	if err := os.MkdirAll(dir, 0700); err != nil {
		return fmt.Errorf("preparar pasta da hora certa: %w", err)
	}
	sum := sha256.Sum256(media.Audio)
	name := fmt.Sprintf("HC_%d_%s%s", media.Minute, hex.EncodeToString(sum[:12]), ext)
	path := filepath.Join(dir, name)
	if info, err := os.Stat(path); err != nil || !info.Mode().IsRegular() || info.Size() != int64(len(media.Audio)) {
		file, err := os.CreateTemp(dir, "HC-stage-*"+ext)
		if err != nil {
			return err
		}
		temp := file.Name()
		defer os.Remove(temp)
		if _, err = file.Write(media.Audio); err != nil {
			file.Close()
			return err
		}
		if err = file.Close(); err != nil {
			return err
		}
		if err = os.Rename(temp, path); err != nil {
			return fmt.Errorf("guardar hora certa para WASAPI: %w", err)
		}
	}
	media.Track.Path = path
	// A clock file is needed only for an imminent TAKE and the few minutes of
	// native playback. Keep the staging folder bounded on 24-hour stations.
	pruneNativeClockFiles(dir, time.Now().Add(-45*time.Minute))
	return nil
}

func pruneNativeClockFiles(dir string, olderThan time.Time) {
	items, err := os.ReadDir(dir)
	if err != nil {
		return
	}
	for _, item := range items {
		name := item.Name()
		if item.IsDir() || !strings.HasPrefix(name, "HC_") ||
			(!strings.HasSuffix(name, ".wav") && !strings.HasSuffix(name, ".mp3")) {
			continue
		}
		info, err := item.Info()
		if err == nil && info.Mode().IsRegular() && info.ModTime().Before(olderThan) {
			_ = os.Remove(filepath.Join(dir, name))
		}
	}
}
