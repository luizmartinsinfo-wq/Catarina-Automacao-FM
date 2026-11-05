//go:build !windows

package main

import (
	"crypto/aes"
	"crypto/cipher"
	"crypto/rand"
	"errors"
	"io"
	"os"
	"path/filepath"
)

// Development builds use an account-local AES-GCM key. Windows uses only DPAPI.
func portableVault(dir string, create bool) (cipher.AEAD, error) {
	path := filepath.Join(dir, "vault-local.key")
	b, e := os.ReadFile(path)
	if errors.Is(e, os.ErrNotExist) && create {
		b = make([]byte, 32)
		if _, e = rand.Read(b); e != nil {
			return nil, e
		}
		f, err := os.OpenFile(path, os.O_CREATE|os.O_EXCL|os.O_WRONLY, 0600)
		if err != nil {
			return nil, err
		}
		_, e = f.Write(b)
		if e == nil {
			e = f.Sync()
		}
		ce := f.Close()
		if e == nil {
			e = ce
		}
		if e != nil {
			return nil, e
		}
	}
	if e != nil {
		return nil, e
	}
	block, e := aes.NewCipher(b)
	clear(b)
	if e != nil {
		return nil, e
	}
	return cipher.NewGCM(block)
}
func protectAPIKey(dir string, plain []byte) ([]byte, error) {
	a, e := portableVault(dir, true)
	if e != nil {
		return nil, e
	}
	nonce := make([]byte, a.NonceSize())
	if _, e = io.ReadFull(rand.Reader, nonce); e != nil {
		return nil, e
	}
	return a.Seal(nonce, nonce, plain, []byte("CatarinaAutomacao/API/v1")), nil
}
func unprotectAPIKey(dir string, b []byte) ([]byte, error) {
	a, e := portableVault(dir, false)
	if e != nil {
		return nil, e
	}
	if len(b) < a.NonceSize() {
		return nil, errors.New("chave protegida incompleta")
	}
	return a.Open(nil, b[:a.NonceSize()], b[a.NonceSize():], []byte("CatarinaAutomacao/API/v1"))
}
