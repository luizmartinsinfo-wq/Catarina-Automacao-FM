package main

import (
	"os"
	"testing"
	"time"
)

func TestOfficialCachePreloadsAndInvalidatesEditedAudio(t *testing.T) {
	path := writeNativeTestWAV(t, 1, 2, 16, [][]float64{{0.25, -0.25}, {0.5, -0.5}})
	cache := &nativePCMCache{}
	first, err := cache.load(path)
	if err != nil { t.Fatal(err) }
	second, err := cache.load(path)
	if err != nil { t.Fatal(err) }
	if first != second { t.Fatal("o cache não reutilizou a decodificação antecipada") }
	if err := os.Chtimes(path, time.Now().Add(2*time.Minute), time.Now().Add(2*time.Minute)); err != nil { t.Fatal(err) }
	third, err := cache.load(path)
	if err != nil { t.Fatal(err) }
	if third == first { t.Fatal("o cache reutilizou áudio modificado") }
	if len(cache.order) != 1 { t.Fatalf("o cache duplicou sua ordem: %v", cache.order) }
}
