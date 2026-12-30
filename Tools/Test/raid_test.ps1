<#
One automated test launch of the game that can never touch the save, with its proof pictures collected.

  powershell -ExecutionPolicy Bypass -NoProfile -File Tools\Test\raid_test.ps1 -Name b01_dropoff -Shot 16 -Extra '-ZSAutoGod "-ZSAutoSteps=ZSAim+1|shot"'

- Refuses to start while any UnrealEditor that is NOT one of these test runs is open (the owner's game or editor).
- Always passes -ZSNoSave and -ZSAutoShot, checks the SHA-256 of Saved/SaveGames/Profile0.sav before and after.
- Writes its own log (Saved/Logs/RaidTest_<Name>.log), copies the new screenshots to -Out as <Name>_NN.png, and prints
  the log's errors, the raid's own lines and the result. Stops only the process it started (by id) if that hangs.
#>
param(
    [Parameter(Mandatory = $true)][string]$Name,
    [int]$Shot = 15,
    [string]$Map = '/Game/ZS/Maps/L_Raid?game=Raid',
    [string]$Extra = '',
    [string]$Out = '',
    [int]$ResX = 1600,
    [int]$ResY = 900,
    [string]$Grep = 'Raid',
    # Console variables for this run, e.g. 'zs.Raid.SunPitch=4,zs.Raid.Haze=0.02'.
    [string]$CVars = '',
    # Frame rate cap, set from the console one second in (the dev movement commands push input on a 100 Hz timer and
    # starve at several hundred frames a second). 0 = no cap.
    [int]$MaxFPS = 60
)
$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$Save = Join-Path $Root 'Saved\SaveGames\Profile0.sav'
$Shots = Join-Path $Root 'Saved\Screenshots\WindowsEditor'
$Log = Join-Path $Root "Saved\Logs\RaidTest_$Name.log"
$Exe = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe'

$others = Get-CimInstance Win32_Process | Where-Object { $_.Name -like 'UnrealEditor*.exe' } | Where-Object { $_.CommandLine -notmatch '-ZSNoSave' }
if ($others) { Write-Output "ABORT: an UnrealEditor that is not a test run is open (pid $($others.ProcessId -join ',')). Not starting."; exit 3 }

$before = if (Test-Path $Save) { (Get-FileHash $Save -Algorithm SHA256).Hash } else { 'none' }
$had = @{}
if (Test-Path $Shots) { Get-ChildItem $Shots -Filter *.png | ForEach-Object { $had[$_.Name] = $_.LastWriteTimeUtc } }

$cvArg = ''
if ($CVars) { $cvArg = "-dpcvars=$CVars" }
$fpsArg = ''
if ($MaxFPS -gt 0 -and $Extra -notmatch 'ZSAutoExec=') { $fpsArg = "-ZSAutoExec=t.MaxFPS+$MaxFPS -ZSAutoExecAt=1" }
$argLine = "`"$Root\Zombieshooter.uproject`" `"$Map`" -game -windowed -ForceRes -RenderOffscreen -ResX=$ResX -ResY=$ResY -nosplash -ZSNoSave -ZSAutoShot=$Shot -abslog=`"$Log`" $cvArg $fpsArg $Extra"
$p = Start-Process -FilePath $Exe -ArgumentList $argLine -PassThru
$limit = ($Shot + 75) * 1000
$fail = 0
if (-not $p.WaitForExit($limit)) {
    Write-Output "HUNG: stopping test process $($p.Id) after $($limit / 1000) s"
    $fail = 2
    try { if (-not $p.HasExited) { $p.Kill() } } catch {}
}
Start-Sleep -Milliseconds 500

$n = 0
if ($Out -and (Test-Path $Shots)) {
    New-Item -ItemType Directory -Force $Out | Out-Null
    Get-ChildItem $Shots -Filter *.png | Sort-Object LastWriteTimeUtc | Where-Object { -not $had.ContainsKey($_.Name) -or $had[$_.Name] -ne $_.LastWriteTimeUtc } | ForEach-Object {
        $n++
        Copy-Item $_.FullName (Join-Path $Out ("{0}_{1:D2}.png" -f $Name, $n)) -Force
    }
}
Write-Output "shots copied: $n"
if (Test-Path $Log) {
    $lines = Get-Content $Log
    $bad = $lines | Select-String -Pattern 'Error:|Fatal|Ensure condition failed|Unhandled Exception|Assertion failed|Accessed None' | Where-Object { $_ -notmatch 'LogSteam|OnlineSubsystem|SteamAPI|LogAudioMixer|LogStreaming: Warning' }
    Write-Output "log errors: $(@($bad).Count)"
    $bad | Select-Object -First 25 | ForEach-Object { Write-Output ("  " + $_.Line.Substring(0, [Math]::Min(260, $_.Line.Length))) }
    if ($Grep) { $lines | Select-String -Pattern $Grep | Select-Object -First 60 | ForEach-Object { Write-Output ("  | " + $_.Line.Substring(0, [Math]::Min(240, $_.Line.Length))) } }
} else { Write-Output 'NO LOG WRITTEN' }
$after = if (Test-Path $Save) { (Get-FileHash $Save -Algorithm SHA256).Hash } else { 'none' }
Write-Output ("save hash: " + $(if ($before -eq $after) { "UNCHANGED $after" } else { "CHANGED!! before $before after $after" }))
Write-Output "exit code: $($p.ExitCode)"
# 0 = ran; 2 = hung and was stopped; 3 = refused to start (above); 4 = the save file changed (never acceptable).
if ($before -ne $after) { exit 4 }
exit $fail
