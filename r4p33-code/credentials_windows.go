//go:build windows

package main

import (
	"errors"
	"runtime"
	"syscall"
	"unsafe"
)

type dataBlob struct {
	Size uint32
	Data *byte
}

func protectAPIKey(dir string, plain []byte) ([]byte, error)    { return dpapiKey(plain, false) }
func unprotectAPIKey(dir string, cipher []byte) ([]byte, error) { return dpapiKey(cipher, true) }
func dpapiKey(input []byte, decode bool) ([]byte, error) {
	if len(input) == 0 {
		return nil, errors.New("chave vazia")
	}
	in := dataBlob{Size: uint32(len(input)), Data: &input[0]}
	var out dataBlob
	name := "CryptProtectData"
	if decode {
		name = "CryptUnprotectData"
	}
	result, _, _ := syscall.NewLazyDLL("crypt32.dll").NewProc(name).Call(uintptr(unsafe.Pointer(&in)), 0, 0, 0, 0, 1, uintptr(unsafe.Pointer(&out)))
	runtime.KeepAlive(input)
	runtime.KeepAlive(in)
	if result == 0 {
		return nil, errors.New("o Windows não conseguiu proteger ou abrir a chave de API")
	}
	if out.Data == nil {
		return nil, errors.New("o Windows retornou uma chave protegida inválida")
	}
	defer syscall.NewLazyDLL("kernel32.dll").NewProc("LocalFree").Call(uintptr(unsafe.Pointer(out.Data)))
	if out.Size == 0 || out.Size > 32768 {
		return nil, errors.New("tamanho de chave protegida inválido")
	}
	bytes := unsafe.Slice(out.Data, int(out.Size))
	copied := append([]byte{}, bytes...)
	if decode {
		clear(bytes)
	}
	return copied, nil
}
