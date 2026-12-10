@echo off
setlocal
chcp 65001 >nul
cd /d "%~dp0"
if exist "%~dp0dist\CatarinaRestaurador.exe" (
  start "" "%~dp0dist\CatarinaRestaurador.exe"
  exit /b 0
)
echo O restaurador nao esta compilado. Execute GERAR_EXE_WINDOWS.bat
pause
exit /b 1
