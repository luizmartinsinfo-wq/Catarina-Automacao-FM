package main

import (
	"encoding/base64"
	"encoding/json"
	"errors"
	"net/http"
	"os"
	"path/filepath"
	"strings"
)

type credentialFile struct {
	Version int               `json:"version"`
	Keys    map[string]string `json:"keys"`
}

func credentialProvider(provider string) bool {
	return provider == "google" || provider == "openai" || provider == "elevenlabs" || provider == "weather"
}
func (s *Store) readCredentialsLocked() (credentialFile, error) {
	result := credentialFile{Version: 1, Keys: map[string]string{}}
	b, e := os.ReadFile(filepath.Join(s.dir, "chaves-api.json"))
	if errors.Is(e, os.ErrNotExist) {
		return result, nil
	}
	if e != nil {
		return result, errors.New("não foi possível ler as chaves salvas")
	}
	if len(b) > 32768 || json.Unmarshal(b, &result) != nil || result.Version != 1 || result.Keys == nil {
		return result, errors.New("o arquivo de chaves está ilegível; nenhuma chave foi sobrescrita")
	}
	return result, nil
}
func (s *Store) saveCredential(provider, key string, remove bool) error {
	if !credentialProvider(provider) {
		return errors.New("serviço de chave inválido")
	}
	key = strings.TrimSpace(key)
	if !remove {
		for _, c := range key {
			if c < 33 || c > 126 {
				return errors.New("cole a chave original da API, sem espaços ou marcadores")
			}
		}
	}
	if !remove && (len(key) < 15 || len(key) > 4096 || strings.ContainsAny(key, "\r\n")) {
		return errors.New("informe uma chave de API válida para salvar")
	}
	s.keyMu.Lock()
	defer s.keyMu.Unlock()
	data, e := s.readCredentialsLocked()
	if e != nil {
		return e
	}
	if remove {
		delete(data.Keys, provider)
	} else {
		plain := []byte(key)
		protected, err := protectAPIKey(s.dir, plain)
		clear(plain)
		if err != nil {
			return err
		}
		data.Keys[provider] = base64.StdEncoding.EncodeToString(protected)
	}
	b, _ := json.MarshalIndent(data, "", "  ")
	f, e := os.CreateTemp(s.dir, "chaves-api-*.tmp")
	if e != nil {
		return errors.New("não foi possível salvar a chave")
	}
	name := f.Name()
	defer os.Remove(name)
	if _, e = f.Write(b); e == nil {
		e = f.Sync()
	}
	ce := f.Close()
	if e == nil {
		e = ce
	}
	if e != nil {
		return errors.New("falha ao gravar a chave")
	}
	if e = os.Rename(name, filepath.Join(s.dir, "chaves-api.json")); e != nil {
		return errors.New("falha ao concluir o salvamento da chave")
	}
	return nil
}
func (s *Store) loadCredential(provider string) (string, error) {
	if !credentialProvider(provider) {
		return "", nil
	}
	s.keyMu.Lock()
	defer s.keyMu.Unlock()
	data, e := s.readCredentialsLocked()
	if e != nil {
		return "", e
	}
	if data.Keys[provider] == "" {
		return "", nil
	}
	cipher, e := base64.StdEncoding.DecodeString(data.Keys[provider])
	if e != nil {
		return "", errors.New("chave salva inválida; informe e salve a chave novamente")
	}
	plain, e := unprotectAPIKey(s.dir, cipher)
	if e != nil {
		return "", errors.New("não foi possível abrir a chave protegida neste usuário; informe e salve a chave novamente")
	}
	defer clear(plain)
	return string(plain), nil
}
func (a *App) credentials(w http.ResponseWriter, r *http.Request) {
	if r.Method == http.MethodGet {
		a.store.keyMu.Lock()
		data, e := a.store.readCredentialsLocked()
		a.store.keyMu.Unlock()
		if e != nil {
			fail(w, e, 400)
			return
		}
		send(w, map[string]bool{"google": data.Keys["google"] != "", "openai": data.Keys["openai"] != "", "elevenlabs": data.Keys["elevenlabs"] != "", "weather": data.Keys["weather"] != ""})
		return
	}
	var q struct {
		Provider string `json:"provider"`
		Key      string `json:"key"`
		Remove   bool   `json:"remove"`
	}
	if !decode(w, r, &q) {
		return
	}
	e := a.store.saveCredential(q.Provider, q.Key, q.Remove)
	q.Key = ""
	done(w, e)
}
