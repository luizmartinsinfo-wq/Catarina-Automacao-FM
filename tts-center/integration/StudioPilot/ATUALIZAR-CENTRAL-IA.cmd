@echo off
setlocal EnableExtensions
cd /d "%~dp0"
echo ===========================================================
echo CATARINA - ATUALIZAR CENTRAL IA SEM BAIXAR TODO O PROJETO
echo OpenAI = texto / Google AI Studio = voz
echo As chaves ficam protegidas no Windows, fora da grade.
echo ===========================================================
echo.
echo Baixando atualizador oficial do seu repositorio...
curl.exe -fLsS --retry 2 --connect-timeout 12 -o "ATUALIZAR-CENTRAL-IA.ps1.download" "https://raw.githubusercontent.com/luizmartinsinfo-wq/Catarina-Automacao-FM/feature/tts-production-center-v1/tts-center/integration/StudioPilot/ATUALIZAR-CENTRAL-IA.ps1"
if errorlevel 1 (
  echo Nao foi possivel baixar o atualizador. Nenhum fonte foi alterado.
  pause
  exit /b 1
)
move /Y "ATUALIZAR-CENTRAL-IA.ps1.download" "ATUALIZAR-CENTRAL-IA.ps1" >nul
if errorlevel 1 (
  echo Nao foi possivel salvar o atualizador.
  pause
  exit /b 1
)
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0ATUALIZAR-CENTRAL-IA.ps1"
if errorlevel 1 (
  echo.
  echo ATUALIZACAO NAO CONCLUIDA. Verifique a mensagem acima.
  pause
  exit /b 1
)
echo.
echo Fontes TTS atualizados. Para testar, execute CRIAR-EXE-TESTE.cmd.
pause
endlocal
