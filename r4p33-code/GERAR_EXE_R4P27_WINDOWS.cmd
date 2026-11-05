@echo off
setlocal EnableExtensions
cd /d "%~dp0"

echo =====================================================
echo CATARINA AUTOMACAO FM - R4P27 - WINDOWS 11 64 BITS
echo =====================================================
echo.

where go.exe >nul 2>&1
if errorlevel 1 (
  echo Go nao encontrado. Instale o Go 1.24 ou superior e execute novamente.
  pause
  exit /b 1
)

echo [1/4] Testando os componentes JavaScript...
where node.exe >nul 2>&1
if errorlevel 1 (
  echo AVISO: Node.js nao instalado. Testes JavaScript nao executados neste PC.
) else (
  node --test *.test.cjs
  if errorlevel 1 goto :erro
)

echo [2/4] Testando o motor...
go test ./...
if errorlevel 1 goto :erro

echo [3/4] Conferindo integridade do codigo...
go vet ./...
if errorlevel 1 goto :erro

echo [4/4] Compilando o EXE...
set "GOOS=windows"
set "GOARCH=amd64"
set "CGO_ENABLED=0"
if not exist "dist" mkdir "dist"
go build -buildvcs=false -trimpath -ldflags="-s -w -H=windowsgui" -o "dist\Catarina_Automacao_FM_R4P27_Windows.exe" .
if errorlevel 1 goto :erro

echo.
echo EXE criado em:
echo %CD%\dist\Catarina_Automacao_FM_R4P27_Windows.exe
echo.
echo Teste primeiro fora do ar. Preserve a versao anterior.
pause
exit /b 0

:erro
echo.
echo FALHA na validacao ou compilacao. Nao substitua a versao no ar.
pause
exit /b 1
