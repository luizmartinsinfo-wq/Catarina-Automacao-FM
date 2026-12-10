@echo off
setlocal
chcp 65001 >nul
cd /d "%~dp0"
echo ===================================================
echo CATARINA AUTOMACAO FM - REPARAR DLLs DO QT 6
echo Usa MSYS2 ja instalado. Nao precisa recompilar.
echo ===================================================
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0REPARAR_DLLS_CATARINA.ps1" -ExePath "%~1"
set "RESULTADO=%ERRORLEVEL%"
echo.
if not "%RESULTADO%"=="0" (
 echo Reparacao nao concluida. Veja RELATORIO_DLLS_CATARINA.txt
) else (
 echo Reparacao concluida. Tente abrir o Catarina na pasta dist.
)
echo.
pause
exit /b %RESULTADO%
