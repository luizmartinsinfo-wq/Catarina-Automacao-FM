package main

import (
	"encoding/binary"
	"errors"
	"fmt"
	"io"
	"math"
	"os"
	"path/filepath"
)

// WAV is used for station IDs, commercials and locally generated tests. The
// shared WASAPI mixer always receives stereo signed 16-bit samples. Decoding
// takes place outside the real-time audio thread.
func decodeNativeWAV(f *os.File, path string) (*mediaTrack, error) {
	stat, err := f.Stat()
	if err != nil {
		return nil, err
	}
	if stat.Size() < 44 {
		return nil, errors.New("WAV incompleto")
	}
	var riff [12]byte
	if _, err = f.ReadAt(riff[:], 0); err != nil || string(riff[:4]) != "RIFF" || string(riff[8:]) != "WAVE" {
		return nil, errors.New("WAV precisa estar no formato RIFF/WAVE")
	}
	var audioFormat, channels, bits uint16
	var rate uint32
	var dataOffset, dataLength int64 = -1, 0
	for offset := int64(12); offset+8 <= stat.Size(); {
		var header [8]byte
		if _, err := f.ReadAt(header[:], offset); err != nil {
			return nil, err
		}
		size := int64(binary.LittleEndian.Uint32(header[4:]))
		start := offset + 8
		if size < 0 || size > stat.Size()-start {
			return nil, errors.New("WAV com bloco de dados inconsistente")
		}
		switch string(header[:4]) {
		case "fmt ":
			if size < 16 || size > 4096 {
				return nil, errors.New("WAV com cabeçalho de formato inválido")
			}
			b := make([]byte, size)
			if _, err = f.ReadAt(b, start); err != nil {
				return nil, err
			}
			audioFormat = binary.LittleEndian.Uint16(b[0:2])
			channels = binary.LittleEndian.Uint16(b[2:4])
			rate = binary.LittleEndian.Uint32(b[4:8])
			bits = binary.LittleEndian.Uint16(b[14:16])
			if audioFormat == 0xfffe {
				if len(b) < 40 || binary.LittleEndian.Uint16(b[16:18]) < 22 {
					return nil, errors.New("WAV extensível com cabeçalho incompleto")
				}
				audioFormat = binary.LittleEndian.Uint16(b[24:26])
			}
		case "data":
			dataOffset, dataLength = start, size
		}
		offset = start + size + size%2
		if dataOffset >= 0 && audioFormat != 0 {
			break
		}
	}
	if dataOffset < 0 || dataLength <= 0 || rate < 8000 || rate > 192000 || (channels != 1 && channels != 2) {
		return nil, errors.New("WAV sem áudio PCM válido em mono ou estéreo")
	}
	if (audioFormat != 1 || (bits != 16 && bits != 24 && bits != 32)) && (audioFormat != 3 || bits != 32) {
		return nil, fmt.Errorf("WAV de %d bits/formato %d não suportado pelo motor nativo", bits, audioFormat)
	}
	frameBytes := int64(channels) * int64(bits/8)
	if dataLength%frameBytes != 0 {
		return nil, errors.New("WAV com amostras incompletas")
	}
	frames := dataLength / frameBytes
	if frames <= 0 || frames > maxDecodedPCMBytes/4 {
		return nil, errors.New("WAV ultrapassa o limite de pré-carregamento do WASAPI")
	}
	samples := make([]int16, int(frames)*2)
	reader := io.NewSectionReader(f, dataOffset, dataLength)
	batch := make([]byte, 1024*frameBytes)
	for base := int64(0); base < frames; {
		count := frames - base
		if count > 1024 {
			count = 1024
		}
		data := batch[:count*frameBytes]
		if _, err = io.ReadFull(reader, data); err != nil {
			return nil, fmt.Errorf("WAV truncado: %w", err)
		}
		for i := int64(0); i < count; i++ {
			frame := data[i*frameBytes : (i+1)*frameBytes]
			left := nativeWAVSample(frame, bits, audioFormat)
			right := left
			if channels == 2 {
				right = nativeWAVSample(frame[bits/8:], bits, audioFormat)
			}
			samples[2*(base+i)], samples[2*(base+i)+1] = left, right
		}
		base += count
	}
	return &mediaTrack{name: filepath.Base(path), sampleRate: int(rate), pcm16: samples}, nil
}

func nativeWAVSample(data []byte, bits uint16, format uint16) int16 {
	if format == 3 {
		value := float64(math.Float32frombits(binary.LittleEndian.Uint32(data)))
		if math.IsNaN(value) || math.IsInf(value, 0) {
			return 0
		}
		return int16(math.Round(math.Max(-1, math.Min(1, value)) * 32767))
	}
	switch bits {
	case 16:
		return int16(binary.LittleEndian.Uint16(data))
	case 24:
		value := int32(data[0]) | int32(data[1])<<8 | int32(data[2])<<16
		return int16(value << 8 >> 16)
	case 32:
		return int16(int32(binary.LittleEndian.Uint32(data)) >> 16)
	}
	return 0
}
