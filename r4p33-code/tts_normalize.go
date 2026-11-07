package main

import (
	"encoding/binary"
	"errors"
	"math"
	"os"
	"path/filepath"
	"strings"
)

// Normalize a freshly generated WAV to approximately -1 dBFS peak. The gain
// ceiling keeps nearly silent or damaged recordings from amplifying noise
// without limit. MP3 and unknown WAV encodings are left unchanged; a format
// conversion is never attempted on the broadcast audio path.
func normalizeGeneratedSpeech(path string) error {
	if !strings.EqualFold(filepath.Ext(path), ".wav") {
		return nil
	}
	return normalizePCM16WAV(path)
}

func normalizePCM16WAV(path string) error {
	b, err := os.ReadFile(path)
	if err != nil {
		return err
	}
	if len(b) < 44 || string(b[:4]) != "RIFF" || string(b[8:12]) != "WAVE" {
		return errors.New("a gravação TTS não é um WAV íntegro")
	}
	var format, channels, bits, align uint16
	dataAt, dataEnd := 0, 0
	foundFmt := false
	for at := 12; at+8 <= len(b); {
		size := uint64(binary.LittleEndian.Uint32(b[at+4:]))
		start := at + 8
		if size > uint64(len(b)-start) {
			return errors.New("o WAV do TTS está incompleto")
		}
		end := start + int(size)
		switch string(b[at : at+4]) {
		case "fmt ":
			if size >= 16 {
				format = binary.LittleEndian.Uint16(b[start:])
				channels = binary.LittleEndian.Uint16(b[start+2:])
				align = binary.LittleEndian.Uint16(b[start+12:])
				bits = binary.LittleEndian.Uint16(b[start+14:])
				foundFmt = true
			}
		case "data":
			if dataAt == 0 {
				dataAt, dataEnd = start, end
			}
		}
		at = end + int(size%2)
	}
	// 16-bit integer PCM is the common Windows and Gemini speech format.
	// Leave other variants as generated, preserving compatibility.
	if !foundFmt || format != 1 || channels == 0 || bits != 16 || align != channels*2 || dataAt == 0 || dataEnd-dataAt < 2 || (dataEnd-dataAt)%int(align) != 0 {
		return nil
	}
	peak := 0
	for at := dataAt; at < dataEnd; at += 2 {
		value := int(int16(binary.LittleEndian.Uint16(b[at:])))
		if value < 0 {
			value = -value
		}
		if value > peak {
			peak = value
		}
	}
	if peak < 1 {
		return nil
	}
	const targetPeak = 0.89125 * 32767 // -1 dBFS, leaving headroom.
	factor := math.Min(8, targetPeak/float64(peak))
	// Peak normalization alone does not make low-RMS speech sound as loud
	// as mastered songs. Measure RMS after the safe peak gain and apply a
	// gentle memoryless soft-knee to lift quiet syllables without clipping.
	var energy float64
	for at := dataAt; at < dataEnd; at += 2 {
		v := float64(int16(binary.LittleEndian.Uint16(b[at:]))) * factor / 32768
		energy += v * v
	}
	rms := math.Sqrt(energy / float64((dataEnd-dataAt)/2))
	boost := 1.0
	if rms > .008 && rms < .13 {
		boost = math.Min(3.2, .13/rms)
	}
	if math.Abs(factor-1) < 0.005 && boost == 1 {
		return nil
	}
	// Change only the PCM data chunk. Preserve metadata and exact WAV layout.
	pcm := make([]byte, dataEnd-dataAt)
	copy(pcm, b[dataAt:dataEnd])
	for at := 0; at < len(pcm); at += 2 {
		valueFloat := float64(int16(binary.LittleEndian.Uint16(pcm[at:]))) * factor
		if boost > 1 {
			// At the target peak the transfer is unity; low-level vowels get
			// upward compression and transients retain their headroom.
			valueFloat = targetPeak * math.Tanh(boost*valueFloat/targetPeak) / math.Tanh(boost)
		}
		value := int(math.Round(valueFloat))
		if value > 32767 {
			value = 32767
		} else if value < -32768 {
			value = -32768
		}
		binary.LittleEndian.PutUint16(pcm[at:], uint16(int16(value)))
	}
	f, err := os.OpenFile(path, os.O_WRONLY, 0600)
	if err != nil {
		return err
	}
	_, writeErr := f.WriteAt(pcm, int64(dataAt))
	if writeErr == nil {
		writeErr = f.Sync()
	}
	closeErr := f.Close()
	if writeErr != nil {
		return writeErr
	}
	return closeErr
}
