package main

import (
	"os"
	"sync"
)

// Pre-decodes the next official track off the real-time WASAPI thread. A
// bounded cache avoids decoding the same MP3 again between warmup and TAKE.
type nativePCMCache struct {
	mu    sync.Mutex
	items map[string]nativeCachedPCM
	order []string
	bytes int
	limit int
}

type nativeCachedPCM struct {
	track *mediaTrack
	size  int64
	mtime int64
	bytes int
}

const officialCacheLimit = 160 * 1024 * 1024

var officialPCMCache nativePCMCache
// Keep background cart decoding separate from the official program cache:
// a cold button must never hold the AR preloading mutex while decoding.
var buttonsPCMCache = nativePCMCache{limit: 96 * 1024 * 1024}

// A cart's PLAY path must not wait for a background warmup to finish.
// Return the ready PCM immediately, or let the caller choose a progressive
// startup without blocking the cache's decoding lock.
func (c *nativePCMCache) ready(path string) (*mediaTrack, bool) {
	stat, err := os.Stat(path)
	if err != nil || !c.mu.TryLock() {
		return nil, false
	}
	defer c.mu.Unlock()
	if hit, ok := c.items[path]; ok && hit.size == stat.Size() && hit.mtime == stat.ModTime().UnixNano() {
		c.touch(path)
		return hit.track, true
	}
	return nil, false
}

func (c *nativePCMCache) load(path string) (*mediaTrack, error) {
	limit := c.limit
	if limit <= 0 { limit = officialCacheLimit }
	// Serializing cache misses prevents two large simultaneous decodes from
	// starving the WASAPI callback on lower-powered studio computers.
	c.mu.Lock()
	defer c.mu.Unlock()
	stat, statErr := os.Stat(path)
	if statErr == nil {
		if hit, ok := c.items[path]; ok && hit.size == stat.Size() && hit.mtime == stat.ModTime().UnixNano() {
			c.touch(path)
			return hit.track, nil
		}
	}
	decoded, err := decodeMP3(path)
	if err != nil {
		return nil, err
	}
	if statErr != nil {
		return decoded, nil
	}
	weight := len(decoded.pcm16)*2 + len(decoded.samples)*4
	if weight == 0 || weight > limit {
		return decoded, nil
	}
	if c.items == nil {
		c.items = make(map[string]nativeCachedPCM)
	}
	if old, ok := c.items[path]; ok {
		c.bytes -= old.bytes
		delete(c.items, path)
	}
	for i, key := range c.order {
		if key == path {
			c.order = append(c.order[:i], c.order[i+1:]...)
			break
		}
	}
	for c.bytes+weight > limit && len(c.order) > 0 {
		victim := c.order[0]
		c.order = c.order[1:]
		if old, ok := c.items[victim]; ok {
			c.bytes -= old.bytes
			delete(c.items, victim)
		}
	}
	c.items[path] = nativeCachedPCM{track: decoded, size: stat.Size(), mtime: stat.ModTime().UnixNano(), bytes: weight}
	c.order = append(c.order, path)
	c.bytes += weight
	return decoded, nil
}

func (c *nativePCMCache) touch(path string) {
	for i, key := range c.order {
		if key == path {
			c.order = append(c.order[:i], c.order[i+1:]...)
			c.order = append(c.order, path)
			return
		}
	}
}
