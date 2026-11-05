//go:build windows

package main

import (
	"context"
	"encoding/base64"
	"encoding/binary"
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
