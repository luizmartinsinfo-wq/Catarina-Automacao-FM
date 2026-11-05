@echo off
setlocal EnableExtensions
cd /d "%~dp0"

echo =====================================================
echo CATARINA AUTOMACAO FM - R4P29 - WINDOWS 11 64 BITS
echo =====================================================
echo.

where go.exe >nul 2>&1
if errorlevel 1 (
  echo Go nao encontrado neste computador.
  echo Instale Go 1.24 ou superior em https://go.dev/dl/
  echo Abra este gerador novamente depois da instalacao.
  pause
  exit /b 1
)

echo [1/4] Conferindo testes da interface...
where node.exe >nul 2>&1
if errorlevel 1 (
  echo AVISO: Node.js nao instalado. Etapa de testes JS ignorada.
) else (
  node --test *.test.cjs
  if errorlevel 1 goto :erro
)

echo [2/4] Testando o motor Go...
go test ./...
if errorlevel 1 goto :erro

echo [3/4] Validando o codigo Go...
go vet ./...
if errorlevel 1 goto :erro

echo [4/4] Gerando executavel Windows...
set "GOOS=windows"
set "GOARCH=amd64"
set "CGO_ENABLED=0"
if not exist "dist" mkdir "dist"
go build -buildvcs=false -trimpath -ldflags="-s -w -H=windowsgui" -o "dist\Catarina_Automacao_FM_R4P29_Windows.exe" .
if errorlevel 1 goto :erro

echo.
echo SUCESSO: executavel criado em:
echo %CD%\dist\Catarina_Automacao_FM_R4P29_Windows.exe
echo.
echo Teste fora do AR antes de substituir a versao estavel.
pause
exit /b 0

:erro
echo.
echo FALHA: a compilacao ou a validacao nao terminou.
echo Nenhum executavel anterior foi substituido.
pause
exit /b 1
