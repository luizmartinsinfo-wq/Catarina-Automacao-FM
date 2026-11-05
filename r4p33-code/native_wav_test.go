package main

import (
	"bytes"
	"encoding/binary"
	"math"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func writeNativeTestWAV(t *testing.T, format uint16, channels uint16, bits uint16, frames [][]float64) string {
	t.Helper()
	var data bytes.Buffer
	for _, frame := range frames {
		if len(frame) != int(channels) {
			t.Fatal("fixture mono/stereo incorreta")
		}
		for _, sample := range frame {
			sample = math.Max(-1, math.Min(1, sample))
			switch {
			case format == 3 && bits == 32:
				_ = binary.Write(&data, binary.LittleEndian, math.Float32bits(float32(sample)))
			case bits == 16:
				_ = binary.Write(&data, binary.LittleEndian, int16(math.Round(sample*32767)))
			case bits == 24:
				v := int32(math.Round(sample * 8388607))
				data.Write([]byte{byte(v), byte(v >> 8), byte(v >> 16)})
			case bits == 32:
				_ = binary.Write(&data, binary.LittleEndian, int32(math.Round(sample*2147483647)))
			default:
				t.Fatal("fixture bits incorreta")
			}
		}
	}
	var out bytes.Buffer
	out.WriteString("RIFF")
	_ = binary.Write(&out, binary.LittleEndian, uint32(36+data.Len()))
	out.WriteString("WAVEfmt ")
	_ = binary.Write(&out, binary.LittleEndian, uint32(16))
	_ = binary.Write(&out, binary.LittleEndian, format)
	_ = binary.Write(&out, binary.LittleEndian, channels)
	_ = binary.Write(&out, binary.LittleEndian, uint32(44100))
	_ = binary.Write(&out, binary.LittleEndian, uint32(44100*int(channels)*int(bits)/8))
	_ = binary.Write(&out, binary.LittleEndian, uint16(int(channels)*int(bits)/8))
	_ = binary.Write(&out, binary.LittleEndian, bits)
	out.WriteString("data")
	_ = binary.Write(&out, binary.LittleEndian, uint32(data.Len()))
	out.Write(data.Bytes())
	path := filepath.Join(t.TempDir(), "teste.wav")
	if err := os.WriteFile(path, out.Bytes(), 0600); err != nil {
		t.Fatal(err)
	}
	return path
}

func TestNativeWAVMonoAndStereoDecodedInStereo(t *testing.T) {
	for _, tc := range []struct {
		name, description      string
		format, channels, bits uint16
		frames                 [][]float64
	}{
		{"mono16", "voz mono", 1, 1, 16, [][]float64{{-0.5}, {0.5}}},
		{"stereo16", "estereo 16-bit", 1, 2, 16, [][]float64{{-0.5, 0.5}, {0.25, -0.25}}},
		{"stereo24", "estereo 24-bit", 1, 2, 24, [][]float64{{-0.5, 0.5}, {0.25, -0.25}}},
		{"stereo32", "estereo 32-bit", 1, 2, 32, [][]float64{{-0.5, 0.5}, {0.25, -0.25}}},
		{"float32", "estereo float", 3, 2, 32, [][]float64{{-0.5, 0.5}, {0.25, -0.25}}},
	} {
		t.Run(tc.name, func(t *testing.T) {
			decoded, err := decodeMP3(writeNativeTestWAV(t, tc.format, tc.channels, tc.bits, tc.frames))
			if err != nil {
				t.Fatalf("%s: %v", tc.description, err)
			}
			if decoded.sampleRate != 44100 || decoded.frames() != len(tc.frames) || len(decoded.samples) != 0 || len(decoded.pcm16) != 2*len(tc.frames) {
				t.Fatalf("metadados da faixa: %+v", decoded)
			}
			for i, frame := range tc.frames {
				for channel := 0; channel < 2; channel++ {
					want := frame[0]
					if tc.channels == 2 {
						want = frame[channel]
					}
					if got := decoded.sample(i*2 + channel); math.Abs(got-want) > 0.0002 {
						t.Fatalf("quadro %d canal %d: %.5f, esperado %.5f", i, channel, got, want)
					}
				}
			}
		})
	}
}

func TestNativeWAVGeneratedStationVoice(t *testing.T) {
	path := filepath.Join(t.TempDir(), "vinheta.wav")
	if err := writeTone(path, 0.1, 440); err != nil {
		t.Fatal(err)
	}
	track, err := decodeMP3(path)
	if err != nil {
		t.Fatal(err)
	}
	if track.frames() == 0 || track.duration() < 0.09 || track.duration() > 0.11 {
		t.Fatalf("duracao incorreta: %.3f", track.duration())
	}
}

func TestNativeWAVRejectsMalformedAndUnsupported(t *testing.T) {
	bad := filepath.Join(t.TempDir(), "truncado.wav")
	if err := os.WriteFile(bad, []byte("RIFF"), 0600); err != nil {
		t.Fatal(err)
	}
	if _, err := decodeMP3(bad); err == nil {
		t.Fatal("WAV truncado foi aceito")
	}
	badRate := writeNativeTestWAV(t, 1, 1, 16, [][]float64{{0}})
	data, err := os.ReadFile(badRate)
	if err != nil {
		t.Fatal(err)
	}
	binary.LittleEndian.PutUint32(data[24:28], 0)
	if err := os.WriteFile(badRate, data, 0600); err != nil {
		t.Fatal(err)
	}
	if _, err := decodeMP3(badRate); err == nil || !strings.Contains(err.Error(), "WAV") {
		t.Fatalf("WAV sem amostragem valida: %v", err)
	}
	unsupported := filepath.Join(t.TempDir(), "audio.aac")
	if _, err := decodeMP3(unsupported); err == nil || !strings.Contains(err.Error(), "MP3 e WAV") {
		t.Fatalf("formato nao suportado: %v", err)
	}
}

func TestMediaMixerDecodesInt16TrackWithoutFloatBuffer(t *testing.T) {
	track := &mediaTrack{name: "entrada.wav", sampleRate: 44100, pcm16: []int16{8192, -8192, 16384, -16384}}
	if track.duration() < 0.00004 || track.frames() != 2 || len(track.samples) != 0 {
		t.Fatalf("faixa PCM16 inconsistente: %+v", track)
	}
	voice := &mediaVoice{track: track}
	l, r, ok := voice.nextSample(44100)
	if !ok || math.Abs(l-0.25) > 0.0001 || math.Abs(r+0.25) > 0.0001 {
		t.Fatalf("quadro PCM16: %.3f %.3f %v", l, r, ok)
	}
}
