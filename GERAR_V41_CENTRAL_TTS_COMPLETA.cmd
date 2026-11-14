@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0"
title CATARINA V41 - GERAR CENTRAL TTS COMPLETA - TESTE
echo.
echo ===============================================================
echo CATARINA AUTOMACAO FM - CENTRAL DE OPERACOES TTS
echo COMPILACAO LIMPA DO PROJETO COMPLETO - WINDOWS 11
echo ===============================================================
echo Este gerador NAO copia arquivos de versoes anteriores.
echo Nao atualiza nem substitui sua instalacao de radio.
echo OpenAI: texto  /  Google AI Studio: voz.
echo.
if not exist "Catarina_V40_Rev8_5_Fonte_Playlist_Plano_WPF.zip" (
  echo ERRO: o pacote precisa conter a fonte WPF aprovada.
  echo Extraia o projeto INTEIRO do ZIP do GitHub antes de executar.
  pause
  exit /b 1
)
if not exist "tts-center\integration\StudioPilot\CRIAR-EXE-TESTE.ps1" (
  echo ERRO: scripts de compilacao nao encontrados.
  echo Extraia todos os arquivos da pasta do projeto.
  pause
  exit /b 1
)
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0tts-center\integration\StudioPilot\CRIAR-EXE-TESTE.ps1"
if errorlevel 1 (
  echo.
  echo A GERACAO NAO FOI CONCLUIDA. O projeto existente NAO foi atualizado.
  echo Verifique a mensagem de erro acima.
  pause
  exit /b 1
)
echo.
echo ===============================================================
echo PACOTE DE TESTE:
dir /b "%~dp0Catarina_V41_Central_Operacoes_TTS_TESTE_WIN64_*.zip" 2>nul
echo ===============================================================
echo EXTRAIA O ZIP EM PASTA NOVA. NAO USE ESTA VERSAO NO AR.
echo.
pause
endlocal
