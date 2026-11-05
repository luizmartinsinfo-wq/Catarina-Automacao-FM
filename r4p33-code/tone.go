package main

import (
	"encoding/binary"
	"errors"
	"fmt"
	"math"
)

// pcmFormat is deliberately independent of Windows so its sample generation
// can be tested on another platform before the Windows hardware tests.
type pcmFormat struct {
	sampleRate int
	channels   int
	bits       int
	validBits  int
	blockAlign int
	floating   bool
}

func parseWaveFormat(data []byte) (pcmFormat, error) {
	if len(data) < 18 {
		return pcmFormat{}, errors.New("formato de áudio incompleto")
	}
	tag := binary.LittleEndian.Uint16(data[0:2])
	fmtAudio := pcmFormat{
		channels:   int(binary.LittleEndian.Uint16(data[2:4])),
		sampleRate: int(binary.LittleEndian.Uint32(data[4:8])),
		blockAlign: int(binary.LittleEndian.Uint16(data[12:14])),
		bits:       int(binary.LittleEndian.Uint16(data[14:16])),
	}
	fmtAudio.validBits = fmtAudio.bits
	switch tag {
	case 1: // WAVE_FORMAT_PCM
	case 3: // WAVE_FORMAT_IEEE_FLOAT
		fmtAudio.floating = true
	case 0xfffe: // WAVE_FORMAT_EXTENSIBLE, with PCM or IEEE_FLOAT subformat
		if len(data) < 40 || binary.LittleEndian.Uint16(data[16:18]) < 22 {
			return pcmFormat{}, errors.New("WAVE_FORMAT_EXTENSIBLE incompleto")
		}
		fmtAudio.validBits = int(binary.LittleEndian.Uint16(data[18:20]))
		if fmtAudio.validBits == 0 {
			fmtAudio.validBits = fmtAudio.bits
		}
		// Verify the canonical KS audio subformat GUID tail, not just Data1.
		// Windows mixes use 00000001/00000003-0000-0010-8000-00AA00389B71.
		if binary.LittleEndian.Uint16(data[28:30]) != 0 || binary.LittleEndian.Uint16(data[30:32]) != 0x0010 ||
			data[32] != 0x80 || data[33] != 0x00 || data[34] != 0x00 || data[35] != 0xaa ||
			data[36] != 0x00 || data[37] != 0x38 || data[38] != 0x9b || data[39] != 0x71 {
			return pcmFormat{}, errors.New("subformato de áudio não reconhecido")
		}
		switch binary.LittleEndian.Uint32(data[24:28]) {
		case 1:
		case 3:
			fmtAudio.floating = true
		default:
			return pcmFormat{}, errors.New("subformato de áudio não suportado")
		}
	default:
		return pcmFormat{}, fmt.Errorf("formato %d não suportado pelo teste", tag)
	}
	if fmtAudio.channels < 1 || fmtAudio.channels > 16 || fmtAudio.sampleRate < 8000 || fmtAudio.sampleRate > 384000 ||
		fmtAudio.bits != 16 && fmtAudio.bits != 24 && fmtAudio.bits != 32 || fmtAudio.blockAlign != fmtAudio.channels*fmtAudio.bits/8 ||
		fmtAudio.validBits < 1 || fmtAudio.validBits > fmtAudio.bits || fmtAudio.floating && (fmtAudio.bits != 32 || fmtAudio.validBits != 32) {
		return pcmFormat{}, errors.New("profundidade, canais ou taxa de amostragem não suportados")
	}
	return fmtAudio, nil
}

func writeNativeTone(destination []byte, cfg pcmFormat, freq float64, phase *float64) error {
	if cfg.sampleRate <= 0 || cfg.blockAlign <= 0 || len(destination)%cfg.blockAlign != 0 {
		return errors.New("buffer PCM inválido")
	}
	for frame := 0; frame < len(destination)/cfg.blockAlign; frame++ {
		v := math.Sin(*phase) * 0.045 // A deliberately quiet hardware test tone.
		*phase += 2 * math.Pi * freq / float64(cfg.sampleRate)
		if *phase >= 2*math.Pi {
			*phase -= 2 * math.Pi
		}
		writeStereoFrame(destination, cfg, frame, v, v)
	}
	return nil
}

func writeStereoFrame(destination []byte, cfg pcmFormat, frame int, left, right float64) {
	bytesPerSample := cfg.bits / 8
	for ch := 0; ch < cfg.channels; ch++ {
		v := 0.0
		if ch == 0 {
			v = left
		} else if ch == 1 {
			v = right
		}
		v = math.Max(-1, math.Min(1, v))
		offset := frame*cfg.blockAlign + ch*bytesPerSample
		b := destination[offset : offset+bytesPerSample]
		if cfg.floating {
			binary.LittleEndian.PutUint32(b, math.Float32bits(float32(v)))
			continue
		}
		value := int32(math.Round(v * float64(int64(1)<<(cfg.validBits-1)-1)))
		value <<= cfg.bits - cfg.validBits
		switch cfg.bits {
		case 16:
			binary.LittleEndian.PutUint16(b, uint16(value))
		case 24:
			b[0], b[1], b[2] = byte(value), byte(value>>8), byte(value>>16)
		case 32:
			binary.LittleEndian.PutUint32(b, uint32(value))
		}
	}
}
