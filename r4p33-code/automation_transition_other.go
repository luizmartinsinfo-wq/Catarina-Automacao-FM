//go:build !windows

package main

import "time"

func (a *App) enqueueDetachedNext(_ automationHealthResult, _ time.Time) error {
	return nil
}

func (a *App) observeDetachedAudio() error { return nil }
