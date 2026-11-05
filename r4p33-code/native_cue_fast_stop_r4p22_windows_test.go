//go:build windows

package main

import (
 "testing"
 "time"
)

func TestR4P22CueStopDoesNotWaitForDecoderOrDeviceLock(t *testing.T) {
 manager := &nativePreviewManager{}
 // Simulate a slow MP3 decode/device start holding opMu.
 manager.opMu.Lock()
 finished := make(chan struct{})
 go func() { manager.cancelCurrent(); close(finished) }()
 select {
 case <-finished:
 case <-time.After(200 * time.Millisecond):
  t.Fatal("STOP blocked behind the in-flight PLAY")
 }
 manager.opMu.Unlock()
}

func TestR4P22CueStopInvalidatesPendingPlay(t *testing.T) {
 manager := &nativePreviewManager{}
 ticket := manager.nextRequest()
 manager.mu.Lock()
 pending := make(chan struct{})
 manager.pending = pending
 manager.mu.Unlock()
 manager.cancelCurrent()
 select {
 case <-pending:
 default:
  t.Fatal("pending WASAPI initialization was not cancelled")
 }
 if manager.requestActive(ticket) {
  t.Fatal("late PLAY must not re-open output after STOP")
 }
}
