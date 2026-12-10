@echo off
setlocal
cd /d "%~dp0"
title CATARINA AUTOMACAO FM 1.0.1 - ESTABILIDADE
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0COMPILAR_WINDOWS_AUTOMATICO.ps1"
if errorlevel 1 (
    echo.
    echo FALHA NA COMPILACAO. Envie COMPILACAO_WINDOWS_LOG.txt.
    echo A versao em uso NAO foi modificada.
    pause
    exit /b 1
)
if not exist "%~dp0dist\CatarinaFM_1_0_1.exe" (
    echo Erro: EXE nao foi criado. Confira COMPILACAO_WINDOWS_LOG.txt.
    pause
    exit /b 2
)
echo.
echo EXE GERADO COM SUCESSO NA PASTA dist.
echo Arquivo: CatarinaFM_1_0_1.exe
echo Teste com a saida AR isolada do transmissor.
explorer.exe "%~dp0dist"
pause
exit /b 0
