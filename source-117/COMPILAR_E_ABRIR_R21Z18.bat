@echo off
setlocal
cd /d "%~dp0"
title CATARINA FM R21Z18F - COMPILAR E ABRIR APENAS PARA TESTE
echo.
echo IMPORTANTE: teste com o AR ISOLADO do transmissor.
echo Esta janela compila e abre a R21Z18F em teste.
echo.
choice /C SN /M "A saida AR esta fisicamente isolada e deseja continuar"
if errorlevel 2 exit /b 1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0COMPILAR_WINDOWS_AUTOMATICO.ps1"
if errorlevel 1 (
 echo FALHA; Nenhum EXE sera aberto.
 pause
 exit /b 1
)
if not exist "%~dp0dist\CatarinaFM_1_0_3.exe" (
 echo EXE R21Z18F nao encontrado.
 pause
 exit /b 2
)
start "" "%~dp0dist\CatarinaFM_1_0_3.exe"
exit /b 0
