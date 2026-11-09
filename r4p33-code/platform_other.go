//go:build !windows

package main

import (
	"context"
	"fmt"
	"os"
	"os/exec"
)

func isWindows() bool                      { return false }
func fatal(e error)                        { fmt.Fprintln(os.Stderr, e) }
func openWindow(address, dir string) error { return exec.Command("xdg-open", address).Start() }
func scheduleSelfRestart() error {
	return fmt.Errorf("reinício automático disponível somente no Windows")
}
func runPS(ctx context.Context, script string, env []string) ([]byte, error) {
	return nil, fmt.Errorf("este recurso usa as vozes locais do Windows; escolha OpenAI ou execute no Windows")
}
func chooseFolder(ctx context.Context) (string, error) {
	return "", fmt.Errorf("cole o caminho da pasta; o seletor nativo está disponível no Windows")
}
func chooseTXT(ctx context.Context) (string, error) {
	return "", fmt.Errorf("cole o caminho completo do arquivo TXT")
}
