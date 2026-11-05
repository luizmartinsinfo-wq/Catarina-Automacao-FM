@echo off
setlocal EnableExtensions
cd /d "%~dp0"

echo =====================================================
echo CATARINA AUTOMACAO FM - R4P30 - WINDOWS 11 64 BITS
echo =====================================================
echo.

where go.exe >nul 2>&1
if errorlevel 1 (
  echo Go nao encontrado. Instale Go 1.24 ou superior em https://go.dev/dl/
  pause
  exit /b 1
)

where node.exe >nul 2>&1
if not errorlevel 1 (
  node --test *.test.cjs
  if errorlevel 1 goto :erro
)

go test ./...
if errorlevel 1 goto :erro
go vet ./...
if errorlevel 1 goto :erro

set "GOOS=windows"
set "GOARCH=amd64"
set "CGO_ENABLED=0"
if not exist "dist" mkdir "dist"
go build -buildvcs=false -trimpath -ldflags="-s -w -H=windowsgui" -o "dist\Catarina_Automacao_FM_R4P30_Windows.exe" .
if errorlevel 1 goto :erro

echo SUCESSO: dist\Catarina_Automacao_FM_R4P30_Windows.exe
echo Teste fora do AR antes de substituir a versao estavel.
pause
exit /b 0

:erro
echo FALHA na validacao ou na compilacao.
pause
exit /b 1
