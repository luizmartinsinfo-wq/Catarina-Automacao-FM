package main

import (
	"errors"
	"sync"
	"time"
)

// The official WASAPI transport may play only the exact track previously
// selected by the server's atomic /api/take operation. A browser cannot send
// arbitrary disk paths or substitute a different song after a queue change.
type nativeTakenTrack struct {
	entry   Entry
	track   Track
	created time.Time
}

var nativeTakeRegistry = struct {
	sync.Mutex
	items map[string]nativeTakenTrack
}{items: map[string]nativeTakenTrack{}}

func rememberNativeTake(entry Entry, track Track) {
	if entry.ID == "" || track.ID == "" || track.Path == "" {
		return
	}
	nativeTakeRegistry.Lock()
	defer nativeTakeRegistry.Unlock()
	now := time.Now()
	for key, item := range nativeTakeRegistry.items {
		if now.Sub(item.created) > 10*time.Minute {
			delete(nativeTakeRegistry.items, key)
		}
	}
	if len(nativeTakeRegistry.items) >= 32 {
		var oldestKey string
		var oldest time.Time
		for key, item := range nativeTakeRegistry.items {
			if oldestKey == "" || item.created.Before(oldest) {
				oldestKey, oldest = key, item.created
			}
		}
		delete(nativeTakeRegistry.items, oldestKey)
	}
	nativeTakeRegistry.items[entry.ID] = nativeTakenTrack{entry: entry, track: track, created: now}
}

func getNativeTake(entryID, trackID string) (nativeTakenTrack, error) {
	nativeTakeRegistry.Lock()
	defer nativeTakeRegistry.Unlock()
	item, ok := nativeTakeRegistry.items[entryID]
	if !ok || item.track.ID != trackID || time.Since(item.created) > 10*time.Minute {
		return nativeTakenTrack{}, errors.New("item não preparado para o PLAY WASAPI; tente Próximo")
	}
	return item, nil
}

func consumeNativeTake(entryID string) {
	nativeTakeRegistry.Lock()
	delete(nativeTakeRegistry.items, entryID)
	nativeTakeRegistry.Unlock()
}
