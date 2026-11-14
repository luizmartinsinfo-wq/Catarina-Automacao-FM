@echo off
setlocal
cd /d "%~dp0..\..\.."
echo ============================================================
echo CATARINA V41 + CENTRAL TTS - EXE DE TESTE OFF-AIR
echo Este procedimento NAO substitui o Catarina instalado.
echo Requer Windows 11, Python 3 e .NET SDK 10.
echo ============================================================
echo.
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "tts-center\integration\StudioPilot\CRIAR-EXE-TESTE.ps1"
if errorlevel 1 (
  echo.
  echo BUILD NAO CONCLUIDO. Leia as mensagens acima.
  pause
  exit /b 1
)
echo.
echo Pacote ZIP salvo na pasta do repositorio.
pause
endlocal
