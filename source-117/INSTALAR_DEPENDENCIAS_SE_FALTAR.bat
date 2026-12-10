@echo off
setlocal
cd /d "%~dp0"
echo Instala as bibliotecas SOMENTE se a compilacao informar dependencias ausentes.
echo Exige acesso a internet e pode baixar arquivos grandes.
echo Pressione CTRL+C para cancelar, ou qualquer tecla para continuar.
pause >nul
if not exist "C:\msys64\usr\bin\bash.exe" (
  echo MSYS2 nao encontrado em C:\msys64. Instale primeiro pelo site oficial MSYS2.
  pause
  exit /b 1
)
set "MSYSTEM=MINGW64"
"C:\msys64\usr\bin\bash.exe" --noprofile --norc -c "pacman -Sy --needed --noconfirm mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake mingw-w64-x86_64-ninja mingw-w64-x86_64-qt6-base mingw-w64-x86_64-qt6-multimedia mingw-w64-x86_64-qt6-tools"
set "RESULT=%ERRORLEVEL%"
if not "%RESULT%"=="0" echo Falha de rede ou de instalacao. Tente novamente mais tarde.
pause
exit /b %RESULT%
