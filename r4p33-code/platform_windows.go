//go:build windows

package main

import (
	"context"
	"encoding/base64"
	"encoding/binary"
	"encoding/json"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"runtime"
	"strings"
	"syscall"
	"unicode/utf16"
	"unsafe"
)

func isWindows() bool { return true }
func fatal(e error) {
	fmt.Fprintln(os.Stderr, e)
	p, _ := syscall.UTF16PtrFromString(e.Error())
	title, _ := syscall.UTF16PtrFromString("Catarina Automação")
	_, _, _ = syscall.NewLazyDLL("user32.dll").NewProc("MessageBoxW").Call(0, uintptr(unsafe.Pointer(p)), uintptr(unsafe.Pointer(title)), 0x10)
	runtime.KeepAlive(p)
	runtime.KeepAlive(title)
}
func openWindow(address, dir string) error {
	candidates := []string{
		filepath.Join(os.Getenv("ProgramFiles"), "Google", "Chrome", "Application", "chrome.exe"),
		filepath.Join(os.Getenv("ProgramFiles(x86)"), "Google", "Chrome", "Application", "chrome.exe"),
		filepath.Join(os.Getenv("LOCALAPPDATA"), "Google", "Chrome", "Application", "chrome.exe"),
		filepath.Join(os.Getenv("ProgramFiles(x86)"), "Microsoft", "Edge", "Application", "msedge.exe"),
		filepath.Join(os.Getenv("ProgramFiles"), "Microsoft", "Edge", "Application", "msedge.exe"),
		filepath.Join(os.Getenv("LOCALAPPDATA"), "Microsoft", "Edge", "Application", "msedge.exe"),
	}
	for _, p := range candidates {
		if _, e := os.Stat(p); e == nil {
			cmd := exec.Command(p, "--app="+address, "--user-data-dir="+filepath.Join(dir, "interface"), "--disable-background-timer-throttling", "--disable-renderer-backgrounding", "--no-first-run")
			cmd.SysProcAttr = &syscall.SysProcAttr{HideWindow: true}
			if e = cmd.Start(); e != nil {
				return e
			}
			return cmd.Process.Release()
		}
	}
	return fmt.Errorf("Microsoft Edge ou Google Chrome não encontrado")
}
func scheduleSelfRestart() error {
	exe, e := os.Executable()
	if e != nil {
		return fmt.Errorf("não foi possível localizar o executável para reiniciar: %w", e)
	}
	argsJSON, e := json.Marshal(os.Args[1:])
	if e != nil {
		return fmt.Errorf("não foi possível preservar os argumentos de inicialização: %w", e)
	}
	// A helper PowerShell survives the current process, waits for the HTTP
	// listener and audio devices to be released, then starts the same EXE.
	script := `$ErrorActionPreference='Stop'; Start-Sleep -Milliseconds 1100; $json=[Text.Encoding]::UTF8.GetString([Convert]::FromBase64String($env:CATARINA_RESTART_ARGS)); $restartArgs=@(); if($json){$parsed=ConvertFrom-Json $json; if($null -ne $parsed){if($parsed -is [System.Array]){$restartArgs=@($parsed)}else{$restartArgs=@([string]$parsed)}}}; if($restartArgs.Count -gt 0){$safe=@($restartArgs | ForEach-Object {'"' + ([string]$_).Replace('"','\"') + '"'}); Start-Process -FilePath $env:CATARINA_RESTART_EXE -ArgumentList $safe}else{Start-Process -FilePath $env:CATARINA_RESTART_EXE}`
	codes := utf16.Encode([]rune(script))
	raw := make([]byte, len(codes)*2)
	for i, code := range codes {
		binary.LittleEndian.PutUint16(raw[i*2:], code)
	}
	cmd := exec.Command("powershell.exe", "-NoProfile", "-NonInteractive", "-STA", "-EncodedCommand", base64.StdEncoding.EncodeToString(raw))
	cmd.Env = append(os.Environ(),
		"CATARINA_RESTART_EXE="+exe,
		"CATARINA_RESTART_ARGS="+base64.StdEncoding.EncodeToString(argsJSON),
	)
	cmd.SysProcAttr = &syscall.SysProcAttr{HideWindow: true}
	if e = cmd.Start(); e != nil {
		return fmt.Errorf("não foi possível preparar o reinício do Catarina Automação: %w", e)
	}
	return cmd.Process.Release()
}
func runPS(ctx context.Context, script string, env []string) ([]byte, error) {
	codes := utf16.Encode([]rune(script))
	b := make([]byte, len(codes)*2)
	for i, c := range codes {
		binary.LittleEndian.PutUint16(b[i*2:], c)
	}
	cmd := exec.CommandContext(ctx, "powershell.exe", "-NoProfile", "-NonInteractive", "-STA", "-EncodedCommand", base64.StdEncoding.EncodeToString(b))
	cmd.Env = append(os.Environ(), env...)
	cmd.SysProcAttr = &syscall.SysProcAttr{HideWindow: true}
	out, e := cmd.Output()
	if e != nil {
		return nil, fmt.Errorf("não foi possível executar o recurso do Windows; confira as vozes instaladas e se o PowerShell está disponível")
	}
	return out, nil
}
func chooseFolder(ctx context.Context) (string, error) {
	out, e := runPS(ctx, `$ErrorActionPreference='Stop'; Add-Type -AssemblyName System.Windows.Forms; $d=New-Object System.Windows.Forms.FolderBrowserDialog; $d.Description='Selecione a pasta de áudios da Catarina FM'; if($d.ShowDialog() -eq 'OK'){[Console]::OutputEncoding=[Text.Encoding]::UTF8; [Console]::Write($d.SelectedPath)}; $d.Dispose()`, nil)
	return strings.TrimSpace(strings.TrimPrefix(string(out), "\ufeff")), e
}
func chooseTXT(ctx context.Context) (string, error) {
	out, e := runPS(ctx, `$ErrorActionPreference='Stop'; Add-Type -AssemblyName System.Windows.Forms; $d=New-Object System.Windows.Forms.OpenFileDialog; $d.Filter='Grade de texto (*.txt)|*.txt'; if($d.ShowDialog() -eq 'OK'){[Console]::OutputEncoding=[Text.Encoding]::UTF8; [Console]::Write($d.FileName)}; $d.Dispose()`, nil)
	return strings.TrimSpace(strings.TrimPrefix(string(out), "\ufeff")), e
}
