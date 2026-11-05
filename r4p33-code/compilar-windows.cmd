@echo off
setlocal
cd /d "%~dp0"
echo =========================================================
echo CATARINA FM LAB 2M - compilacao COMPLETA no Windows 64-bit
echo =========================================================
echo Este comando compila o motor Go e a janela nativa Qt.
echo Requer Go, CMake, Qt 6 e Visual Studio C++ instalados.
echo Nao altera a base original e nao produz instalador.
echo.
powershell.exe -NoProfile -File "%~dp0Build-Windows-LAB2M.ps1"
if errorlevel 1 (
  echo.
  echo Compilacao nao concluida. Consulte a mensagem acima.
  pause
  exit /b 1
)
echo.
echo Consulte o ZIP gerado na pasta dist.
pause
