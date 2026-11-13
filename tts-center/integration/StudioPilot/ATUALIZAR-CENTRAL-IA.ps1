# Atualiza apenas os modulos de IA do repositorio de testes, sem tocar
# na instalacao principal da radio. Executar atraves do .cmd ao lado.
$ErrorActionPreference='Stop'
$root=(Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$branch='feature/tts-production-center-v1'
$files=@(
    'tts-center/src/Catarina.TtsCenter/Models.cs',
    'tts-center/src/Catarina.TtsCenter/TtsDialogueCatalogueBootstrap.cs',
    'tts-center/src/Catarina.TtsCenter/TtsProductionRecipes.cs',
    'tts-center/src/Catarina.TtsCenter/TtsProgramAirtime.cs',
    'tts-center/src/Catarina.TtsCenter/TtsPublishedDialogueStore.cs',
    'tts-center/src/Catarina.TtsCenter.Wpf/TtsCenterAdminWindow.xaml',
    'tts-center/src/Catarina.TtsCenter.Wpf/TtsCenterAdminWindow.xaml.cs',
    'tts-center/src/Catarina.TtsCenter.Wpf/TtsOperationsCenterWindow.xaml',
    'tts-center/src/Catarina.TtsCenter.Wpf/TtsOperationsCenterWindow.xaml.cs',
    'tts-center/src/Catarina.TtsCenter.Wpf/TtsLiveDialogueWindow.xaml',
    'tts-center/src/Catarina.TtsCenter.Wpf/TtsLiveDialogueWindow.xaml.cs',
    'tts-center/tests/Catarina.TtsCenter.Acceptance/TtsProductionRecipeTests.cs',
    'tts-center/tests/Catarina.TtsCenter.Acceptance/TtsPublishedDialogueTests.cs',
    'tts-center/tests/Catarina.TtsCenter.Acceptance/TtsDialogueTests.cs',
    'tts-center/tests/Catarina.TtsCenter.Acceptance/Program.cs',
    'tts-center/src/Catarina.TtsCenter.Wpf/TtsDialogueWindow.xaml',
    'tts-center/src/Catarina.TtsCenter.Wpf/TtsDialogueWindow.xaml.cs',
    'tts-center/src/Catarina.TtsCenter.Wpf/TtsProviderCredentialVault.cs',
    'tts-center/src/Catarina.TtsCenter.Wpf/TtsProviderSettingsWindow.xaml',
    'tts-center/src/Catarina.TtsCenter.Wpf/TtsProviderSettingsWindow.xaml.cs',
    'tts-center/src/Catarina.TtsCenter.Wpf/TtsOpenAiTextService.cs',
    'tts-center/integration/StudioPilot/CRIAR-EXE-TESTE.ps1',
    'tts-center/integration/StudioPilot/CRIAR-EXE-TESTE.cmd',
    'tts-center/integration/StudioPilot/MainWindow.TtsCenterPilot.cs',
    'tts-center/README.md'
)
$staging=Join-Path $env:TEMP ('CatarinaIaUpdate-'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $staging | Out-Null
try {
    foreach($relative in $files) {
        $url='https://raw.githubusercontent.com/luizmartinsinfo-wq/Catarina-Automacao-FM/'+
            $branch+'/'+$relative
        $temp=Join-Path $staging ($relative.Replace('/','\'))
        New-Item -ItemType Directory -Force -Path (Split-Path $temp -Parent) | Out-Null
        & curl.exe -fLsS --retry 2 --connect-timeout 12 -o $temp $url
        if($LASTEXITCODE -ne 0 -or -not (Test-Path $temp) -or
           (Get-Item $temp).Length -lt 200) {
            throw 'Falha no download de '+$relative+'; arquivos atuais preservados.'
        }
        Write-Host ('Baixado: '+$relative)
    }
    $backups=Join-Path $root ('_backup_fontes_tts_'+(Get-Date -Format 'yyyyMMdd-HHmmss'))
    foreach($relative in $files) {
        $windowsRelative=$relative.Replace('/','\')
        $source=Join-Path $staging $windowsRelative
        $destination=Join-Path $root $windowsRelative
        if(Test-Path $destination) {
            $backup=Join-Path $backups $windowsRelative
            New-Item -ItemType Directory -Force -Path (Split-Path $backup -Parent) | Out-Null
            Copy-Item -LiteralPath $destination -Destination $backup
        }
        New-Item -ItemType Directory -Force -Path (Split-Path $destination -Parent) | Out-Null
        Copy-Item -LiteralPath $source -Destination $destination -Force
    }
    Write-Host ''
    Write-Host 'CENTRAL TTS ATUALIZADA COM SUCESSO' -ForegroundColor Green
    Write-Host ('Fontes antigos preservados em: '+$backups)
    Write-Host 'OpenAI: texto. Google AI Studio: voz. Chaves salvas em Windows Credentials.'
    Write-Host 'Agora execute CRIAR-EXE-TESTE.cmd para gerar um NOVO ZIP de teste.'
}
finally {
    Remove-Item $staging -Recurse -Force -ErrorAction SilentlyContinue
}
