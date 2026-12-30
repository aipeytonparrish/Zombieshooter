# Frame rate at 2560x1440, uncapped, no pictures: the test player (who cannot be hurt) plays the raid; a report every 8 s of the run.
#   Tools\Test\perf.ps1 -Name perf1 [-Steps '...'] [-CVars 'zs.Raid.AISight=0']
param([string]$Name = 'perf', [string]$Steps = '', [double]$Every = 8, [string]$Extra = '-ZSAutoGod -ZSRaidNoIntro', [string]$CVars = '', [int]$Shot = 600)
$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
if (!$Steps) { $Steps = 'ZSRaid+bot+2|ZSRaid+fps|ZSRaid+quitwhenover|' + (((1..40) | ForEach-Object { 'ZSRaid+fps' }) -join '|') + '|quit' }
$null = & "$PSScriptRoot\seal.ps1" -Name $Name -ResX 2560 -ResY 1440 -At 9 -Every $Every -Steps $Steps -Extra "$Extra -ZSAutoExec=t.MaxFPS+0 -ZSAutoExecAt=1" -CVars $CVars -Shot $Shot
Select-String -Path "$Root\Saved\Logs\RaidTest_seal_$Name.log" -Pattern 'since the last|hitch|Seal stage|Seal: (WON|LOST)' | ForEach-Object { $l = $_.Line -replace '^.*LogZS: ', '' -replace 'Raid frame rate \(since the last report\): ', ''; $l.Substring(0, [Math]::Min(190, $l.Length)) }
