@echo off
setlocal EnableExtensions
cd /d "%~dp0"

echo ====================================================
echo CATARINA AUTOMACAO FM - R4P13 - EXE WINDOWS 64 BITS
echo ====================================================
echo.

where go.exe >nul 2>&1
if errorlevel 1 (
  echo ERRO: Go 1.24 ou superior nao foi encontrado neste Windows.
  echo Instale o Go e abra este arquivo novamente.
  echo Nenhum EXE novo foi criado.
  pause
  exit /b 1
)

go version
echo.
echo [1/3] Testando o motor e as regras de meia-noite...
go test ./...
if errorlevel 1 goto :erro

echo.
echo [2/3] Conferindo o codigo do motor...
go vet ./...
if errorlevel 1 goto :erro

echo.
echo [3/3] Gerando o executavel Windows 64 bits...
set "GOOS=windows"
set "GOARCH=amd64"
set "CGO_ENABLED=0"
if not exist "dist" mkdir "dist"
go build -buildvcs=false -trimpath -ldflags="-s -w -H=windowsgui" -o "dist\Catarina_Automacao_FM_R4P13_Windows.exe" .
if errorlevel 1 goto :erro

if not exist "dist\Catarina_Automacao_FM_R4P13_Windows.exe" goto :erro
echo.
echo EXE GERADO:
echo %CD%\dist\Catarina_Automacao_FM_R4P13_Windows.exe
echo.
echo TESTE PRIMEIRO FORA DO AR. NAO SUBSTITUA O MOTOR EM TRANSMISSAO.
pause
exit /b 0

:erro
echo.
echo FALHA NA VALIDACAO OU NA COMPILACAO.
echo Nenhum executavel novo foi confirmado.
pause
exit /b 1
