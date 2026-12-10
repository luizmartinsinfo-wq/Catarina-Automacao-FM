# Catarina Automacao FM Qt 6 V0.17.0 - compilar SEM reinstalar MSYS2/Qt.
$ErrorActionPreference = 'Stop'
$script:Log = Join-Path $PSScriptRoot 'COMPILACAO_WINDOWS_LOG.txt'
"=== Catarina Qt R21Z18F - TTS UNIFICADO - Windows (OFFLINE) - $(Get-Date -Format s) ===" | Out-File -LiteralPath $script:Log -Encoding UTF8
function Log([string]$message) {
    Write-Host $message
    Add-Content -LiteralPath $script:Log -Value $message -Encoding UTF8
}
function Find-Msys2 {
    $candidates = @($env:CATARINA_MSYS2_ROOT, 'C:\msys64', (Join-Path $env:LOCALAPPDATA 'msys64'),
        (Join-Path $env:LOCALAPPDATA 'Programs\MSYS2'),
        (Join-Path $env:ProgramFiles 'MSYS2'))
    foreach ($p in $candidates) {
        if ($p -and (Test-Path -LiteralPath (Join-Path $p 'usr\bin\bash.exe') -PathType Leaf)) {
            return $p
        }
    }
    return $null
}
try {
    Log 'Compilacao local: nao sera acessada a internet nem executado pacman -Sy.'
    $root = Find-Msys2
    if (-not $root) { throw 'C:\msys64 nao encontrado. Este pacote exige MSYS2 previamente instalado.' }
    Log "MSYS2 encontrado: $root"
    $bash = Join-Path $root 'usr\bin\bash.exe'
    $cygpath = Join-Path $root 'usr\bin\cygpath.exe'
    if (!(Test-Path -LiteralPath $cygpath)) { throw 'Falta cygpath.exe na instalacao do MSYS2.' }
    $posix = (& $cygpath -u $PSScriptRoot).Trim()
    if ($LASTEXITCODE -ne 0 -or !$posix) { throw 'Erro ao converter o caminho do projeto no MSYS2.' }
    $scriptPosix = $posix.TrimEnd('/') + '/COMPILAR_MSYS2.sh'
    $env:MSYSTEM = 'MINGW64'
    $env:CHERE_INVOKING = '1'
    $env:MSYS2_PATH_TYPE = 'inherit'
    # Executa o arquivo diretamente, como argumento unico. Sem 'bash -c',
    # sem interpretacao extra de caminhos com espacos e sem /etc/profile.
    Log 'Iniciando compilacao com Qt 6 ja instalado...'
    $ErrorActionPreference = 'Continue' # STDERR nativo nao pode cancelar o PowerShell 5.1.
    & $bash --noprofile --norc $scriptPosix 2>&1 | Tee-Object -FilePath $script:Log -Append
    $exit = $LASTEXITCODE
    $ErrorActionPreference = 'Stop'
    if ($exit -ne 0) { throw "Compilacao falhou (codigo $exit). Confira as ULTIMAS linhas do COMPILACAO_WINDOWS_LOG.txt." }
    $exe = Join-Path $PSScriptRoot 'dist\CatarinaAutomacaoFM.exe'
    if (!(Test-Path -LiteralPath $exe -PathType Leaf)) { throw 'Compilacao terminou mas o EXE nao apareceu na pasta dist.' }
    Log 'Instalando DLLs Qt e plugins necessarios ao EXE (reparo que funcionou na V0.2.2)...'
    $repair = Join-Path $PSScriptRoot 'REPARAR_DLLS_CATARINA.ps1'
    if (!(Test-Path -LiteralPath $repair -PathType Leaf)) { throw 'Reparador de DLLs nao encontrado.' }
    & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $repair -ExePath $exe
    if ($LASTEXITCODE -ne 0) { throw 'Reparo das DLLs nao concluiu. Envie RELATORIO_DLLS_CATARINA.txt.' }
    $platform = Join-Path $PSScriptRoot 'dist\platforms\qwindows.dll'
    if (!(Test-Path -LiteralPath $platform -PathType Leaf)) {
        throw 'Faltou platforms\qwindows.dll na pasta dist, veja RELATORIO_DLLS_CATARINA.txt.'
    }
    foreach ($needed in @('CatarinaSupervisor.exe','CatarinaRestaurador.exe')) {
        if (!(Test-Path -LiteralPath (Join-Path $PSScriptRoot ('dist\' + $needed)) -PathType Leaf)) {
            throw "Nao gerou $needed. Pacote de recuperacao incompleto."
        }
    }
    # A R21Z18E usa um segundo nome EXCLUSIVO para impedir confusao com
    # executaveis de outras versoes chamados CatarinaAutomacaoFM.exe.
    # Copiar SOMENTE apos compilar e preparar todas as DLLs corretamente.
    $uniqueExe = Join-Path $PSScriptRoot 'dist\CatarinaFM_1_0_3.exe'
    Copy-Item -LiteralPath $exe -Destination $uniqueExe -Force -ErrorAction Stop
    if (!(Test-Path -LiteralPath $uniqueExe -PathType Leaf) -or
        (Get-Item -LiteralPath $uniqueExe).Length -ne (Get-Item -LiteralPath $exe).Length) {
        throw 'Falha ao criar executavel identificado da 1.0.3.'
    }
    $identityPath = Join-Path $PSScriptRoot 'dist\IDENTIFICACAO_DA_VERSAO.txt'
    @(
        'CATARINA AUTOMACAO FM - 1.0.3 - BASE REV6.14.9F',
        'Executavel: CatarinaFM_1_0_3.exe',
        ('Compilado em: ' + (Get-Date -Format s)),
        ('Origem: ' + $PSScriptRoot)
    ) | Set-Content -LiteralPath $identityPath -Encoding UTF8
    Log "SUCESSO - CATARINA AUTOMACAO FM 1.0.3: $uniqueExe"
    Log 'VALIDACAO: placa AR fisicamente isolada do transmissor ate homologacao.'
    exit 0
}
catch {
    Log ('ERRO: ' + $_.Exception.Message)
    exit 1
}
