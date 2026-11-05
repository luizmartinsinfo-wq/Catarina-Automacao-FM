//go:build windows

package main

import (
	"crypto/sha256"
	"encoding/hex"
	"errors"
	"fmt"
	"path/filepath"
	"strings"
	"syscall"
	"unsafe"
)

var (
	nativeKernel32    = syscall.NewLazyDLL("kernel32.dll")
	nativeCreateMutex = nativeKernel32.NewProc("CreateMutexW")
	nativeCloseHandle = nativeKernel32.NewProc("CloseHandle")
)

// Keep the Windows kernel mutex for the entire lifetime of the native Go
// motor. Two GUI launches must never open and mutate the same LAB database.
// It also blocks a second start if an existing motor is alive but temporarily
// too busy to answer Qt's status request.
func acquireNativeDataLock(dir string) (func(), error) {
	absolute, err := filepath.Abs(dir)
	if err != nil {
		return nil, err
	}
	fingerprint := sha256.Sum256([]byte(strings.ToLower(filepath.Clean(absolute))))
	name := "Local\\CatarinaFM-LAB-" + hex.EncodeToString(fingerprint[:16])
	namePtr, err := syscall.UTF16PtrFromString(name)
	if err != nil {
		return nil, err
	}
	handle, _, callErr := nativeCreateMutex.Call(0, 0, uintptr(unsafe.Pointer(namePtr)))
	if handle == 0 {
		return nil, fmt.Errorf("nao foi possivel proteger o banco do laboratorio: %w", callErr)
	}
	if errors.Is(callErr, syscall.ERROR_ALREADY_EXISTS) {
		_, _, _ = nativeCloseHandle.Call(handle)
		return nil, errors.New("outro motor Qt ja esta aberto para esta pasta do laboratorio; nunca execute dois motores sobre a mesma grade")
	}
	return func() { _, _, _ = nativeCloseHandle.Call(handle) }, nil
}
