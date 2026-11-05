//go:build !windows

package main

// The distributed native Qt shell is Windows-only. A no-op allows the
// platform-independent scheduling tests to run on Linux and macOS.
func acquireNativeDataLock(_ string) (func(), error) {
	return func() {}, nil
}
