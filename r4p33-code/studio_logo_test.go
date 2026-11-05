package main

import (
	"bytes"
	"image"
	"image/color"
	"image/png"
	"mime/multipart"
	"net/http"
	"net/http/httptest"
	"os"
	"path/filepath"
	"testing"
	"time"
)

func testStudioLogoPNG(t *testing.T) []byte {
	t.Helper()
	img := image.NewNRGBA(image.Rect(0, 0, 24, 24))
	img.SetNRGBA(4, 4, color.NRGBA{R: 44, G: 215, B: 186, A: 127})
	var out bytes.Buffer
	if err := png.Encode(&out, img); err != nil {
		t.Fatal(err)
	}
	return out.Bytes()
}

func TestStudioLogoValidation(t *testing.T) {
	if err := validateStudioLogo(testStudioLogoPNG(t)); err != nil {
		t.Fatalf("PNG válido recusado: %v", err)
	}
	for _, bad := range [][]byte{nil, []byte("fake.png"), []byte("\x89PNG\r\n\x1a\ncorrompido")} {
		if err := validateStudioLogo(bad); err == nil {
			t.Fatalf("conteúdo inválido aceito: %q", bad)
		}
	}
	large := image.NewNRGBA(image.Rect(0, 0, 2049, 1))
	var out bytes.Buffer
	if err := png.Encode(&out, large); err != nil {
		t.Fatal(err)
	}
	if err := validateStudioLogo(out.Bytes()); err == nil {
		t.Fatal("resolução excessiva aceita")
	}
}

func TestStudioLogoSettingsOnlyAndPersistence(t *testing.T) {
	dir := t.TempDir()
	owner := "operator-1234567890123456789"
	a := &App{store: &Store{dir: dir, lease: owner, leaseAt: time.Now()}}
	content := testStudioLogoPNG(t)
	var body bytes.Buffer
	w := multipart.NewWriter(&body)
	f, err := w.CreateFormFile("logo", "catarina.png")
	if err != nil {
		t.Fatal(err)
	}
	if _, err = f.Write(content); err != nil {
		t.Fatal(err)
	}
	if err = w.Close(); err != nil {
		t.Fatal(err)
	}
	request := httptest.NewRequest(http.MethodPost, "/api/studio-logo", &body)
	request.Header.Set("Content-Type", w.FormDataContentType())
	request.Header.Set("X-Playout-Owner", owner)
	reply := httptest.NewRecorder()
	a.studioLogo(reply, request)
	if reply.Code != http.StatusOK {
		t.Fatalf("upload retornou %d: %s", reply.Code, reply.Body.String())
	}
	if _, err = os.Stat(filepath.Join(dir, studioLogoName)); err != nil {
		t.Fatalf("arquivo não persistido no perfil de dados: %v", err)
	}
	get := httptest.NewRecorder()
	a.studioLogo(get, httptest.NewRequest(http.MethodGet, "/api/studio-logo", nil))
	if get.Code != http.StatusOK || get.Header().Get("Content-Type") != "image/png" || !bytes.Equal(get.Body.Bytes(), content) {
		t.Fatal("leitura da imagem PNG salva falhou")
	}
	remove := httptest.NewRequest(http.MethodDelete, "/api/studio-logo", nil)
	remove.Header.Set("X-Playout-Owner", owner)
	answer := httptest.NewRecorder()
	a.studioLogo(answer, remove)
	if answer.Code != http.StatusOK {
		t.Fatalf("remoção retornou %d: %s", answer.Code, answer.Body.String())
	}
	if _, err = os.Stat(filepath.Join(dir, studioLogoName)); !os.IsNotExist(err) {
		t.Fatal("arquivo ainda presente após remoção")
	}
	missing := httptest.NewRecorder()
	a.studioLogo(missing, httptest.NewRequest(http.MethodGet, "/api/studio-logo", nil))
	if missing.Code != http.StatusNotFound {
		t.Fatalf("logo removida deveria retornar 404: %d", missing.Code)
	}
}
