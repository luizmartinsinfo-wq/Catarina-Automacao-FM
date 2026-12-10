# Catarina Automacao FM Qt 6 - reparacao do pacote de execucao
# Uso: powershell -NoProfile -ExecutionPolicy Bypass -File .\REPARAR_DLLS_CATARINA.ps1 -ExePath "C:\...\dist\CatarinaAutomacaoFM.exe"
param([string]$ExePath = "")
$ErrorActionPreference = 'Stop'
$script:Report = Join-Path $PSScriptRoot 'RELATORIO_DLLS_CATARINA.txt'
'=== REPARO DE DLLS DO CATARINA QT 6 ===' | Set-Content -LiteralPath $script:Report -Encoding UTF8
function Log([string]$msg) {
    Write-Host $msg
    Add-Content -LiteralPath $script:Report -Value $msg -Encoding UTF8
}
function Resolve-Exe([string]$requested) {
    if ($requested -and (Test-Path -LiteralPath $requested -PathType Leaf)) {
        return (Resolve-Path -LiteralPath $requested).Path
    }
    $candidates = @(
        (Join-Path $PSScriptRoot 'dist\CatarinaAutomacaoFM.exe'),
        (Join-Path $PSScriptRoot 'CatarinaQt_V0_02_2\dist\CatarinaAutomacaoFM.exe'),
        (Join-Path $PSScriptRoot 'CatarinaQt_V0_02\dist\CatarinaAutomacaoFM.exe'),
        (Join-Path $PSScriptRoot 'dist\CatarinaQtLab.exe')
    )
    foreach ($candidate in $candidates) {
        if (Test-Path -LiteralPath $candidate -PathType Leaf) {
            return (Resolve-Path -LiteralPath $candidate).Path
        }
    }
    # Abrir seletor apenas se a localizacao nao foi passada ou encontrada.
    Add-Type -AssemblyName System.Windows.Forms
    $picker = New-Object System.Windows.Forms.OpenFileDialog
    $picker.Title = 'Escolha o CatarinaAutomacaoFM.exe que apresentou erro de DLL'
    $picker.Filter = 'Catarina (*.exe)|*.exe'
    $picker.CheckFileExists = $true
    if ($picker.ShowDialog() -eq [System.Windows.Forms.DialogResult]::OK) {
        return $picker.FileName
    }
    throw 'Nenhum EXE selecionado. Selecione o CatarinaAutomacaoFM.exe na pasta dist.'
}
function Find-Msys2 {
    $possible = @($env:CATARINA_MSYS2_ROOT, 'C:\msys64', (Join-Path $env:LOCALAPPDATA 'msys64'),
        (Join-Path $env:LOCALAPPDATA 'Programs\MSYS2'),
        (Join-Path $env:ProgramFiles 'MSYS2'))
    foreach ($p in $possible) {
        if ($p -and (Test-Path -LiteralPath (Join-Path $p 'mingw64\bin\Qt6Core.dll'))) {
            return $p
        }
    }
    throw 'Qt6 nao encontrado no MSYS2. Execute antes COMPILAR_WINDOWS_AUTOMATICO.bat do Catarina.'
}
function Copy-Dependency([string]$filename, [string]$sourceDir, [string]$destinationDir) {
    $source = Join-Path $sourceDir $filename
    $target = Join-Path $destinationDir $filename
    if ((Test-Path -LiteralPath $source -PathType Leaf) -and
        !(Test-Path -LiteralPath $target -PathType Leaf)) {
        Copy-Item -LiteralPath $source -Destination $target -Force
        Log ('DLL copiada: ' + $filename)
        return $true
    }
    return $false
}
try {
    $exe = Resolve-Exe $ExePath
    $exeName = [IO.Path]::GetFileName($exe)
    if ($exeName -notin @('CatarinaAutomacaoFM.exe', 'CatarinaQtLab.exe')) {
        throw 'Por seguranca, escolha apenas CatarinaAutomacaoFM.exe ou CatarinaQtLab.exe.'
    }
    $dir = [IO.Path]::GetDirectoryName($exe)
    $msys = Find-Msys2
    $bin = Join-Path $msys 'mingw64\bin'
    $env:PATH = "$bin;$env:PATH"
    Log ('Programa: ' + $exe)
    Log ('Bibliotecas: ' + $bin)
    Log '[1/4] Rodando o empacotador oficial do Qt...'
    $deploy = @((Join-Path $bin 'windeployqt6.exe'), (Join-Path $bin 'windeployqt.exe')) |
        Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } | Select-Object -First 1
    if ($deploy) {
        $process = New-Object System.Diagnostics.Process
        $process.StartInfo.FileName = $deploy
        $process.StartInfo.Arguments = '--release --compiler-runtime --no-translations "' + $exe + '"'
        $process.StartInfo.WorkingDirectory = $dir
        $process.StartInfo.UseShellExecute = $false
        $process.StartInfo.RedirectStandardOutput = $true
        $process.StartInfo.RedirectStandardError = $true
        [void]$process.Start()
        $out = $process.StandardOutput.ReadToEnd()
        $err = $process.StandardError.ReadToEnd()
        $process.WaitForExit()
        if ($out.Trim()) { Log $out.Trim() }
        if ($err.Trim()) { Log ('Saida Qt: ' + $err.Trim()) }
        if ($process.ExitCode -ne 0) {
            Log ('AVISO: windeployqt retornou ' + $process.ExitCode + '; tentando reparo manual adicional.')
        }
    } else {
        Log 'AVISO: windeployqt nao encontrado; realizando copia direta das dependencias.'
    }

    Log '[2/4] Copiando plugins fundamentais do Qt...'
    $pluginPaths = @(
        (Join-Path $msys 'mingw64\share\qt6\plugins'),
        (Join-Path $msys 'mingw64\lib\qt6\plugins'),
        (Join-Path $msys 'mingw64\plugins')
    )
    $qtpaths = Join-Path $bin 'qtpaths6.exe'
    if (Test-Path -LiteralPath $qtpaths -PathType Leaf) {
        $probe = @(& $qtpaths --query QT_INSTALL_PLUGINS 2>$null) | Select-Object -First 1
        if ($probe -and (Test-Path -LiteralPath $probe -PathType Container)) {
            $pluginPaths = @($probe) + $pluginPaths
        }
    }
    $plugins = $pluginPaths | Where-Object { Test-Path -LiteralPath $_ -PathType Container } |
        Select-Object -First 1
    if ($plugins) {
        foreach ($type in @('platforms','multimedia','tls','imageformats','styles','iconengines',
                           'networkinformation','audio','sqldrivers')) {
            $source = Join-Path $plugins $type
            if (!(Test-Path -LiteralPath $source -PathType Container)) { continue }
            $dest = Join-Path $dir $type
            if (!(Test-Path -LiteralPath $dest -PathType Container)) {
                New-Item -ItemType Directory -Path $dest -Force | Out-Null
            }
            Get-ChildItem -LiteralPath $source -File -Filter '*.dll' |
                ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination $dest -Force }
            Log ('Plugin incluído: ' + $type)
        }
    } else {
        Log 'AVISO: pasta de plugins Qt nao encontrada.'
    }
    if (!(Test-Path -LiteralPath (Join-Path $dir 'qt.conf') -PathType Leaf)) {
        "[Paths]`r`nPrefix = .`r`nPlugins = .`r`n" |
            Set-Content -LiteralPath (Join-Path $dir 'qt.conf') -Encoding ASCII
    }

    Log '[3/4] Rastreando DLLs dependentes (Qt, FFmpeg e MinGW)...'
    # Copia diretamente algumas DLLs de runtime que o windeployqt pode nao instalar.
    foreach ($name in @('libstdc++-6.dll','libgcc_s_seh-1.dll','libgcc_s_dw2-1.dll',
                        'libwinpthread-1.dll','Qt6Core.dll','Qt6Gui.dll',
                        'Qt6Widgets.dll','Qt6Multimedia.dll','Qt6Network.dll','Qt6Concurrent.dll')) {
        [void](Copy-Dependency $name $bin $dir)
    }
    $objdump = Join-Path $bin 'objdump.exe'
    $missing = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
    if (Test-Path -LiteralPath $objdump -PathType Leaf) {
        $queue = New-Object 'System.Collections.Generic.Queue[string]'
        $seen = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
        Get-ChildItem -LiteralPath $dir -File -Recurse |
            Where-Object { $_.Extension -in @('.dll','.exe') } |
            ForEach-Object { $queue.Enqueue($_.FullName) }
        while ($queue.Count -gt 0) {
            $file = $queue.Dequeue()
            if (!$seen.Add($file)) { continue }
            $lines = @(& $objdump -p $file 2>$null)
            $names = @($lines | Select-String -Pattern '^\s*DLL Name:\s*([^\s]+)' -AllMatches |
                ForEach-Object { $_.Matches } | ForEach-Object { $_.Groups[1].Value })
            foreach ($name in $names) {
                $target = Join-Path $dir $name
                if (!(Test-Path -LiteralPath $target -PathType Leaf)) {
                    if (Copy-Dependency $name $bin $dir) {
                        $queue.Enqueue($target)
                    } else {
                        $windowsSystem = Join-Path $env:WINDIR ('System32\' + $name)
                        if (!(Test-Path -LiteralPath $windowsSystem -PathType Leaf) -and
                            !$name.StartsWith('api-ms-', [StringComparison]::OrdinalIgnoreCase) -and
                            !$name.StartsWith('ext-ms-', [StringComparison]::OrdinalIgnoreCase)) {
                            [void]$missing.Add($name)
                        }
                    }
                }
            }
        }
    } else {
        Log 'AVISO: objdump nao encontrado; a verificacao recursiva foi ignorada.'
    }

    Log '[4/4] Conferindo o pacote...'
    foreach ($critical in @('Qt6Core.dll','Qt6Gui.dll','Qt6Widgets.dll','Qt6Multimedia.dll','Qt6Concurrent.dll')) {
        if (!(Test-Path -LiteralPath (Join-Path $dir $critical))) {
            throw ('Nao foi possivel localizar a DLL obrigatoria ' + $critical)
        }
    }
    if (!(Test-Path -LiteralPath (Join-Path $dir 'platforms\qwindows.dll'))) {
        throw 'O plugin platforms\qwindows.dll nao foi encontrado.'
    }
    foreach ($file in $missing) { Log ('OBSERVACAO: dependencia fora do pacote: ' + $file) }
    Log ('REPARO CONCLUIDO. Pasta: ' + $dir)
    Log ('Tente abrir: ' + $exe)
    Log 'Este programa ainda e um laboratorio; nao conectar ao AR.'
    exit 0
} catch {
    Log ('ERRO: ' + $_.Exception.Message)
    Log 'Envie RELATORIO_DLLS_CATARINA.txt para analise.'
    exit 1
}
