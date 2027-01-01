# One SEAL raid test launch (?game=Seal): -Steps 'a|b|shot|quit', pictures to Saved\AB\seal\<Name>. Never touches the save.
param([string]$Name, [string]$Steps = 'shot', [double]$Every = 1, [double]$At = 8, [int]$Shot = 90, [string]$Extra = '-ZSAutoGod', [int]$ResX = 1920, [int]$ResY = 1080, [string]$Grep = 'LogZS', [string]$CVars = '')
$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$out = Join-Path $Root "Saved\AB\seal\$Name"
if (Test-Path $out) { Remove-Item -Recurse -Force $out }
& "$PSScriptRoot\raid_test.ps1" -Name "seal_$Name" -Shot $Shot -Map '/Game/ZS/Maps/L_Raid?game=Seal' -Out $out -ResX $ResX -ResY $ResY -Grep $Grep -CVars $CVars -Extra "$Extra -ZSAutoStepsAt=$At -ZSAutoStepsEvery=$Every `"-ZSAutoSteps=$Steps`""
# (The body watcher's verdict, Docs/BodyStandard.md: a FAIL is a fault to fix.)
Get-ChildItem "$Root\Saved\Logs\RaidTest_seal_$Name.log" -ErrorAction SilentlyContinue | Select-String -Pattern 'BODY CHECK .*\(end\)|BODY WRONG: the body' | ForEach-Object { ($_.Line -replace '^.*?(BODY )', '$1') } | Select-Object -Unique -First 12
