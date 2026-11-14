# Catarina Automacao FM — compilacao EXPERIMENTAL local para Windows 11
# Nao modifica a V41 instalada nem os fontes aprovados.
# Executar: powershell -NoProfile -ExecutionPolicy Bypass -File .\tts-center\integration\StudioPilot\CRIAR-EXE-TESTE.ps1
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$root = (Resolve-Path (Join-Path $scriptDir '..\..\..')).Path
Set-Location $root

if (-not [System.Runtime.InteropServices.RuntimeInformation]::IsOSPlatform(
        [System.Runtime.InteropServices.OSPlatform]::Windows)) {
    throw 'Este pacote so pode ser compilado e testado no Windows.'
}
$dotnet = Get-Command dotnet -ErrorAction SilentlyContinue
if (-not $dotnet) {
    throw 'Instale o SDK do .NET 10 x64 antes de executar o build: https://dotnet.microsoft.com/download/dotnet/10.0'
}
$sdk = @(dotnet --list-sdks)
if (-not ($sdk | Where-Object { $_ -match '^10\.' })) {
    throw 'Nao foi encontrado o .NET SDK 10. Instale o SDK (nao somente o runtime).'
}
$py = Get-Command py -ErrorAction SilentlyContinue
$python = Get-Command python -ErrorAction SilentlyContinue
if ($py) { $pythonCommand = 'py'; $pythonArg = @('-3') }
elseif ($python) { $pythonCommand = 'python'; $pythonArg = @() }
else { throw 'Python 3 e necessario para aplicar os patches aprovados da V41.' }

function RunPython([string]$file, [string[]]$arguments) {
    & $pythonCommand @pythonArg $file @arguments
    if ($LASTEXITCODE -ne 0) { throw "Falha Python: $file" }
}

$sourceZip = Join-Path $root 'Catarina_V40_Rev8_5_Fonte_Playlist_Plano_WPF.zip'
if (-not (Test-Path $sourceZip)) { throw 'ZIP fonte aprovada da V41 nao encontrado.' }
$expectedHash = '42b662f74046494c4ca5d833b3c9c201028930c9da6b08d6c74a585d324516ee'
if ((Get-FileHash $sourceZip -Algorithm SHA256).Hash.ToLowerInvariant() -ne $expectedHash) {
    throw 'ZIP fonte da V41 nao corresponde a base aprovada. Abortado.'
}

Write-Host 'CATARINA TTS: auditando ganchos do motor nativo sem modificá-lo...'
RunPython 'tts-center/integration/StudioPilot/verify_tts_native_pilot.py' @($root)
Write-Host 'CATARINA TTS: executando testes antes de gerar EXE...'
dotnet run --project 'tts-center/tests/Catarina.TtsCenter.Acceptance/Catarina.TtsCenter.Acceptance.csproj' -c Release
if ($LASTEXITCODE -ne 0) { throw 'Testes da Central TTS falharam. Nao foi criado EXE.' }

$stage = Join-Path $env:TEMP ("CatarinaTtsPilot-" + [Guid]::NewGuid().ToString('N'))
$dist = Join-Path $stage 'publicado'
$stageSource = Join-Path $stage 'fonte'
New-Item -ItemType Directory -Path $stageSource -Force | Out-Null

try {
    Expand-Archive -LiteralPath $sourceZip -DestinationPath $stageSource -Force
    foreach ($patch in @('rev8_5_1_hotfix.py','rev8_5_2_delete_hotfix.py',
              'rev8_5_3_instant_edit.py','rev8_5_4_stale_card.py',
              'rev8_5_4_empty_block.py','rev8_5_5_safe_cache_rebuild.py',
              'rev8_5_6_future_pause_integrity.py')) {
        RunPython "tools/$patch" @($stageSource)
    }
    RunPython 'playlist-v2/integration/StudioPilot/apply_studio_eta_pilot.py' @($stageSource, $root)
    $xaml = Join-Path $stageSource 'main/MainWindow.xaml'
    $originalXamlHash = (Get-FileHash $xaml -Algorithm SHA256).Hash
    RunPython 'tts-center/integration/StudioPilot/apply_tts_center_pilot.py' @($stageSource,$root)
    if ((Get-FileHash $xaml -Algorithm SHA256).Hash -ne $originalXamlHash) {
        throw 'Protecao de layout: a V41 original foi alterada. Abortado.'
    }
    dotnet publish (Join-Path $stageSource 'main/Catarina.Native.csproj') -c Release -r win-x64 --self-contained true -p:PublishSingleFile=false -p:PublishReadyToRun=false -o $dist
    if ($LASTEXITCODE -ne 0) { throw 'Publicacao do EXE Windows falhou.' }
    $exe = Join-Path $dist 'Catarina.Native.exe'
    if (-not (Test-Path $exe)) { throw 'Arquivo EXE nao encontrado na compilacao.' }
    Copy-Item 'tts-center/integration/StudioPilot/LEIA-ANTES-DO-TESTE.txt' (Join-Path $dist 'LEIA-ANTES-DO-TESTE.txt')
    "SHA256: $((Get-FileHash $exe -Algorithm SHA256).Hash)" |
        Out-File (Join-Path $dist 'SHA256-EXE.txt') -Encoding ascii
    $stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
    $package = Join-Path $root ("Catarina_V41_Central_Operacoes_TTS_TESTE_WIN64_$stamp.zip")
    Compress-Archive -Path (Join-Path $dist '*') -DestinationPath $package -Force
    Write-Host ''
    Write-Host 'PACOTE DE TESTE GERADO COM SUCESSO:' -ForegroundColor Green
    Write-Host $package -ForegroundColor Green
    Write-Host 'NAO USE NO AR. TESTE EM OUTRO PERFIL/COMPUTADOR WINDOWS.'
    Write-Host 'Abra Catarina.Native.exe e depois CENTRAL DE OPERACOES TTS.'
    Write-Host 'OpenAI escreve, Google gera a voz; PLAY manual no teste usa a saida padrao do Windows.'
}
finally {
    if (Test-Path $stage) {
        Remove-Item $stage -Recurse -Force -ErrorAction SilentlyContinue
    }
}
