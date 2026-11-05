//go:build !windows

package main

import "time"

func officialQtSession() string                                          { return "" }
func (a *App) enqueueQtNext(_ automationHealthResult, _ time.Time) error { return nil }
