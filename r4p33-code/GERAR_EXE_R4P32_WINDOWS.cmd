@echo off
setlocal EnableExtensions
cd /d "%~dp0"
echo CATARINA AUTOMACAO FM - R4P32 - WINDOWS 11 X64

where go.exe >nul 2>&1
if errorlevel 1 (
 echo Instale Go 1.24 ou superior em https://go.dev/dl/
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
go build -buildvcs=false -trimpath -ldflags="-s -w -H=windowsgui" -o "dist\Catarina_Automacao_FM_R4P32_Windows.exe" .
if errorlevel 1 goto :erro
echo EXE compilado: dist\Catarina_Automacao_FM_R4P32_Windows.exe
echo Teste fora do AR antes de usar em transmissao oficial.
pause
exit /b 0
:erro
echo Falha na verificacao ou compilacao. Nenhum EXE anterior foi apagado.
pause
exit /b 1
