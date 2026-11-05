//go:build windows

package main

import (
	"encoding/binary"
	"errors"
	"io"
	"os"
	"path/filepath"
	"strings"
	"sync"
	"time"

	"github.com/hajimehoshi/go-mp3"
)

// startProgressiveCue decodes the first ~0.6 second of an MP3 before opening
// the isolated headphone WASAPI session. The remainder is filled in a
// background goroutine, without touching the on-air PCM cache or its lock.
// The fixed-size slice is never reallocated, and readyFrames publishes only
// samples that have been completely written. A rare slow decoder produces
// temporary silence rather than blocking the real-time audio callback.
func startProgressiveCue(path string) (*mediaTrack, func(), error) {
	if !strings.EqualFold(filepath.Ext(path), ".mp3") {
		return nil, nil, errors.New("reprodução progressiva somente para MP3")
	}
	if !filepath.IsAbs(path) {
		if _, err := os.Stat(path); err != nil {
			if exe, e := os.Executable(); e == nil {
				path = filepath.Join(filepath.Dir(exe), path)
			}
		}
	}
	file, err := os.Open(path)
	if err != nil {
		return nil, nil, err
	}
	decoder, err := mp3.NewDecoder(file)
	if err != nil {
		file.Close()
		return nil, nil, err
	}
	rate, length := decoder.SampleRate(), decoder.Length()
	if rate < 8000 || rate > 192000 || length <= 0 || length > maxDecodedPCMBytes || length%4 != 0 {
		file.Close()
		return nil, nil, errors.New("MP3 sem comprimento PCM confiável para pré-escuta progressiva")
	}
	progress := &cuePCMProgress{}
	media := &mediaTrack{
		name: filepath.Base(path), sampleRate: rate,
		pcm16: make([]int16, int(length/2)), stream: progress,
	}
	cancel := make(chan struct{})
	var once sync.Once
	stop := func() { once.Do(func() { close(cancel) }) }
	firstReady := make(chan struct{})
	threshold := min(int(length/4), rate*3/5)
	go func() {
		defer file.Close()
		defer progress.finished.Store(true)
		var readyOnce sync.Once
		notify := func() { readyOnce.Do(func() { close(firstReady) }) }
		defer notify()
		buffer := make([]byte, 16*1024)
		written := 0
		for {
			select {
			case <-cancel:
				return
			default:
			}
			n, readErr := io.ReadFull(decoder, buffer)
			if n%4 != 0 || written+n/2 > len(media.pcm16) {
				return // Invalid/truncated data; stop safely after published frames.
			}
			for j := 0; j < n; j += 2 {
				media.pcm16[written+j/2] = int16(binary.LittleEndian.Uint16(buffer[j : j+2]))
			}
			written += n / 2
			frames := written / 2
			progress.readyFrames.Store(int64(frames))
			if frames >= threshold {
				notify()
			}
			if readErr == io.EOF || readErr == io.ErrUnexpectedEOF {
				return
			}
			if readErr != nil {
				return
			}
		}
	}()
	select {
	case <-firstReady:
		if progress.readyFrames.Load() == 0 {
			stop()
			return nil, nil, errors.New("o MP3 não possui amostras de áudio")
		}
		return media, stop, nil
	case <-time.After(2 * time.Second):
		stop()
		return nil, nil, errors.New("o início da decodificação demorou mais de 2 segundos")
	}
}
