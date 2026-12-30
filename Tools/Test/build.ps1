# Builds the editor target when no Unreal process is running, and prints only errors, warnings and the result.
#   powershell -ExecutionPolicy Bypass -NoProfile -File Tools\Test\build.ps1 [-Full]     (-Full: as a fresh clone does)
param([switch]$Full)
$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$p = Get-Process | Where-Object { $_.ProcessName -match 'UnrealEditor' }
if ($p) { Write-Output "NOT BUILT: running: $($p.ProcessName -join ',')"; exit 3 }
$x = @('ZombieshooterEditor', 'Win64', 'Development', "-Project=$Root\Zombieshooter.uproject", '-WaitMutex')
if ($Full) { $x += '-DisableAdaptiveUnity' }
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat' @x 2>&1 | Out-File "$Root\Saved\Logs\build_last.txt" -Encoding utf8
$t = Get-Content "$Root\Saved\Logs\build_last.txt" | Select-String -Pattern 'error|warning C|Result:' | ForEach-Object { $_.Line } | Sort-Object -Unique
$t | Select-Object -First 60 | ForEach-Object { $_.Substring(0, [Math]::Min(330, $_.Length)) }
if (($t -join ' ') -notmatch 'Result: Succeeded') { exit 1 }
