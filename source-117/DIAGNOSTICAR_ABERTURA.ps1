$ErrorActionPreference = 'Stop'
$exe = Join-Path $PSScriptRoot 'dist\CatarinaFM_1_0_1.exe'
$log = Join-Path $PSScriptRoot 'DIAGNOSTICO_ABERTURA.txt'
function Log($message) { $message | Out-File -LiteralPath $log -Append -Encoding utf8; Write-Host $message }
'CATARINA 1.0.1 - diagnostico local' | Out-File -LiteralPath $log -Encoding utf8
if (!(Test-Path -LiteralPath $exe -PathType Leaf)) { Log 'EXE nao encontrado. Compile primeiro.'; exit 2 }
if (Get-Process -ErrorAction SilentlyContinue | Where-Object { $_.ProcessName -like 'CatarinaFM_*' -or $_.ProcessName -eq 'CatarinaAutomacaoFM' }) { Log 'Outra instancia Catarina esta aberta. Nenhum processo foi encerrado.'; exit 3 }
$start = Get-Date
Log ('Inicio: ' + $start.ToString('o'))
Log ('Executavel: ' + $exe)
try {
    $p = Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -PassThru -Wait
    Log ('Codigo de saida: {0} (0x{0:X8})' -f $p.ExitCode)
} catch { Log ('Falha ao iniciar: ' + $_.Exception.Message) }
Start-Sleep -Seconds 3
try {
    $events = Get-WinEvent -FilterHashtable @{LogName='Application'; StartTime=$start; Id=1000,1001,1002} -ErrorAction Stop | Where-Object { $_.Message -match 'CatarinaFM_1_0_1\.exe|CatarinaAutomacaoFM\.exe' }
    foreach ($ev in $events) { Log ($ev | Format-List TimeCreated,Id,ProviderName,Message | Out-String) }
} catch { Log ('Consulta de eventos: ' + $_.Exception.Message) }
Log 'Fim. Envie DIAGNOSTICO_ABERTURA.txt se a falha persistir.'
