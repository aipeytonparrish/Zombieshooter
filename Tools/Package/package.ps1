# Makes the playable game (Development, Windows) in Builds\Kestrel. Steps: the list of content, then Unreal's own build, cook, stage, pak.
#   powershell -ExecutionPolicy Bypass -File Tools/Package/package.ps1 [-SkipList]
param([switch]$SkipList, [string]$Config = 'Development')
$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$UE = 'C:\Program Files\Epic Games\UE_5.8\Engine'
$Out = Join-Path $Root 'Builds\Kestrel'
if (Get-Process UnrealEditor, UnrealEditor-Cmd -ErrorAction SilentlyContinue) { Write-Output 'An Unreal process is running: close it first.'; exit 1 }
if (-not $SkipList) {
    & "$UE\Binaries\Win64\UnrealEditor-Cmd.exe" "$Root\Zombieshooter.uproject" -run=pythonscript "-script=$Root\Tools\Package\make_cook_list.py" -unattended -nullrhi -nosplash "-abslog=$Root\Saved\Logs\CookList.log" | Out-Null
    if (-not (Test-Path "$Root\Content\ZS\Data\DA_ZS_SealGame.uasset")) { Write-Output 'The content list was not made: see Saved\Logs\CookList.log'; exit 1 }
}
& "$UE\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$Root\Zombieshooter.uproject" -noP4 -platform=Win64 "-clientconfig=$Config" -build -cook -stage -pak -iostore -compressed -prereqs `
    -archive "-archivedirectory=$Out" -utf8output -unattended -nodebuginfo 2>&1 | Out-File "$Root\Saved\Logs\Package.txt" -Encoding utf8
Write-Output "RunUAT exit $LASTEXITCODE"
Select-String -Path "$Root\Saved\Logs\Package.txt" -Pattern 'BUILD SUCCESSFUL|BUILD FAILED|Error:|error C' | Select-Object -First 25 | ForEach-Object { $_.Line }
# The file to double-click carries the game's name (it only starts the real program further down).
$W = Join-Path $Out 'Windows'
if (Test-Path "$W\Zombieshooter.exe") { Move-Item -Force "$W\Zombieshooter.exe" "$W\Kestrel.exe" }
