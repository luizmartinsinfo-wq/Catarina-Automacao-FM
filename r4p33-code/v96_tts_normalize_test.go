package main

import (
	"encoding/binary"
	"os"
	"path/filepath"
	"testing"
)

func TestV96GeneratedWAVPeakGainWithoutEditingOtherFiles(t *testing.T) {
	path := filepath.Join(t.TempDir(), "locucao.wav")
	if err := writeTone(path, .6, 300); err != nil {
		t.Fatal(err)
	}
	before, err := os.ReadFile(path)
	if err != nil {
		t.Fatal(err)
	}
	if err := normalizeGeneratedSpeech(path); err != nil {
		t.Fatal(err)
	}
	after, err := os.ReadFile(path)
	if err != nil {
		t.Fatal(err)
	}
	if len(before) != len(after) || string(before[:44]) != string(after[:44]) {
		t.Fatal("normalização alterou duração ou cabeçalho do WAV")
	}
	peak := 0
	for i := 44; i+1 < len(after); i += 2 {
		value := int(int16(binary.LittleEndian.Uint16(after[i:])))
		if value < 0 {
			value = -value
		}
		if value > peak {
			peak = value
		}
	}
	if peak < 19000 || peak > 29205 {
		t.Fatalf("nível de voz não foi aumentado de forma segura: %d", peak)
	}
	if string(before[44:]) == string(after[44:]) {
		t.Fatal("locução baixa não recebeu ganho")
	}
	// Production processes each newly synthesized file only once. A safety
	// amplification ceiling can keep exceptionally quiet clips below target.
	other := filepath.Join(t.TempDir(), "musica.mp3")
	if err := os.WriteFile(other, []byte("MP3 sem alterações"), 0600); err != nil {
		t.Fatal(err)
	}
	if err := normalizeGeneratedSpeech(other); err != nil {
		t.Fatal(err)
	}
	unchanged, _ := os.ReadFile(other)
	if string(unchanged) != "MP3 sem alterações" {
		t.Fatal("MP3 do acervo foi alterado")
	}
}

func TestV96WAVSilenceAndUnknownEncodingPreserved(t *testing.T) {
	path := filepath.Join(t.TempDir(), "silencio.wav")
	if err := writeTone(path, .2, 0); err != nil {
		t.Fatal(err)
	}
	b, _ := os.ReadFile(path)
	for i := 44; i < len(b); i++ {
		b[i] = 0
	}
	if err := os.WriteFile(path, b, 0600); err != nil {
		t.Fatal(err)
	}
	if err := normalizeGeneratedSpeech(path); err != nil {
		t.Fatal(err)
	}
	after, _ := os.ReadFile(path)
	if string(after) != string(b) {
		t.Fatal("silêncio não pode gerar ruído")
	}

	unknown := filepath.Join(t.TempDir(), "float.wav")
	copyUnknown := append([]byte(nil), b...)
	binary.LittleEndian.PutUint16(copyUnknown[20:], 3) // IEEE floating-point
	if err := os.WriteFile(unknown, copyUnknown, 0600); err != nil {
		t.Fatal(err)
	}
	if err := normalizeGeneratedSpeech(unknown); err != nil {
		t.Fatal(err)
	}
	same, _ := os.ReadFile(unknown)
	if string(same) != string(copyUnknown) {
		t.Fatal("formato desconhecido precisa ser preservado")
	}
}
