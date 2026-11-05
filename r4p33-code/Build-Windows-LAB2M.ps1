# Catarina Automacao FM - Qt LAB 2M. Execute no Windows com Go 1.24+,
# CMake 3.21+, Qt 6.5+ (Widgets/Network) e compilador C++ correspondente.
# Nao instala o aplicativo e nao modifica o cadastro da radio.
[CmdletBinding()]
param(
    [string]$QtPrefix = "",
    [ValidateSet("msvc", "mingw")][string]$Compiler = "msvc"
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$stamp = Get-Date -Format "yyyyMMdd-HHmmss"
$build = Join-Path $env:TEMP "CatarinaFM-LAB2M-Qt-$stamp"
$releaseName = "CatarinaFM-LAB2M-Win64-$stamp"
$release = Join-Path $root "dist\$releaseName"
$archive = Join-Path $root "dist\$releaseName.zip"

function Require-Command([string]$command) {
    $found = Get-Command $command -ErrorAction SilentlyContinue
    if ($null -eq $found) { throw "Comando necessario ausente: $command" }
    return $found.Source
}
function Require-Success([string]$step) {
    if ($LASTEXITCODE -ne 0) { throw "$step falhou (codigo $LASTEXITCODE). Nenhum pacote completo foi gerado." }
}

$go = Require-Command "go.exe"
$cmake = Require-Command "cmake.exe"
$deploy = Require-Command "windeployqt.exe"
if ([string]::IsNullOrWhiteSpace($QtPrefix)) {
    $QtPrefix = Split-Path -Parent (Split-Path -Parent $deploy)
}
if (-not (Test-Path (Join-Path $QtPrefix "lib\cmake\Qt6\Qt6Config.cmake"))) {
    throw "Qt6Config.cmake ausente em $QtPrefix. Informe -QtPrefix 'C:\Qt\...\msvc2022_64'."
}

Write-Host "Catarina FM LAB 2M: testes, compilacao Go e Qt para Windows x64"
Set-Location $root
& $go version
Require-Success "Versao Go"
& $go test ./...
Require-Success "Testes Go"
& $go vet ./...
Require-Success "Analise estatica Go"

# Falhas anteriores nao podem deixar um pacote com nome de release valido.
New-Item -ItemType Directory -Path $release -Force | Out-Null
$motor = Join-Path $release "Catarina_Automacao_FM_Motor.exe"
& $go build -buildvcs=false -trimpath -ldflags="-s -w -H=windowsgui" -o $motor .
Require-Success "Motor Go Windows"
if (-not (Test-Path $motor)) { throw "Motor Go nao foi criado." }

$cmakeArgs = @("-S", (Join-Path $root "native-qt"), "-B", $build,
    "-DCMAKE_PREFIX_PATH=$QtPrefix", "-DCMAKE_BUILD_TYPE=Release")
if ($Compiler -eq "mingw") {
    $cmakeArgs += @("-G", "MinGW Makefiles")
} else {
    $cmakeArgs += @("-G", "Visual Studio 17 2022", "-A", "x64")
}
& $cmake @cmakeArgs
Require-Success "Configuracao CMake/Qt"
& $cmake --build $build --config Release --parallel 2
Require-Success "Compilacao da janela Qt"

$qtExecutable = Get-ChildItem -Path $build -Recurse -Filter "CatarinaAutomacaoQt.exe" -File |
    Where-Object { $_.FullName -notmatch '\\CMakeFiles\\' } |
    Select-Object -First 1
if ($null -eq $qtExecutable) { throw "Janela Qt nao foi encontrada no diretorio de build." }
Copy-Item $qtExecutable.FullName (Join-Path $release "CatarinaAutomacaoQt.exe")
& $deploy --release --no-translations --compiler-runtime --dir $release (Join-Path $release "CatarinaAutomacaoQt.exe")
Require-Success "Empacotamento Qt"

foreach ($needed in @("CatarinaAutomacaoQt.exe", "Catarina_Automacao_FM_Motor.exe",
    "Qt6Core.dll", "Qt6Gui.dll", "Qt6Widgets.dll", "Qt6Network.dll", "platforms\qwindows.dll")) {
    if (-not (Test-Path (Join-Path $release $needed))) { throw "Dependencia Windows ausente: $needed" }
}
Copy-Item (Join-Path $root "LEIA_PRIMEIRO_LAB2M.txt") (Join-Path $release "LEIA_PRIMEIRO.txt")
New-Item -ItemType Directory -Path (Split-Path -Parent $archive) -Force | Out-Null
Compress-Archive -Path $release -DestinationPath $archive -CompressionLevel Optimal
Write-Host "PACOTE PORTATIL PRONTO: $archive"
Write-Host "Laboratorio somente: teste em computador Windows fora da transmissao."
