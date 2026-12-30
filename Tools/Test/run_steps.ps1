# One test run from a steps file: -Name, -Steps (file), -Shot, -Map (War or FrontEnd), -Every, -At, -Extra.
param([string]$Name, [string]$Steps, [int]$Shot = 200, [string]$Map = 'War', [double]$Every = 0.25, [double]$At = 12, [string]$Extra = '', [string]$Grep = 'ZSGun|Raid fps|Front end', [switch]$Mortal, [int]$ResX = 1920, [int]$ResY = 1080)
$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
Set-Location $Root
$out = Join-Path $Root "Saved\AB\work\$Name"
if (Test-Path $out) { Remove-Item -Recurse -Force $out }
$s = (Get-Content $Steps -Raw).Trim()
$mapArg = if ($Map -eq 'FrontEnd') { '/Game/ZS/Maps/L_Raid?game=FrontEnd' } else { '/Game/ZS/Maps/L_Raid?game=War' }
$god = $(if ($Mortal) { '' } else { '-ZSAutoGod ' })
$war = if ($Map -eq 'War') { '-ZSWarSide=US -ZSWarMission=Contract -ZSWarTerritory=Alsace ' + $god }
	elseif ($Map -eq 'WarFinal') { '-ZSWarSide=US -ZSWarMission=Final -ZSWarTerritory=Berlin ' + $god }
	elseif ($Map -eq 'WarDefend') { '-ZSWarSide=US -ZSWarMission=Defend -ZSWarTerritory=Paris ' + $god } else { '' }
& "$Root\Tools\Test\raid_test.ps1" -Name $Name -Shot $Shot -Map $mapArg -Out $out -ResX $ResX -ResY $ResY -Grep $Grep -Extra "$war$Extra -ZSAutoStepsAt=$At -ZSAutoStepsEvery=$Every `"-ZSAutoSteps=$s`""
Write-Output "=== $Name done: $((Get-ChildItem $out -Filter *.png -ErrorAction SilentlyContinue).Count) pictures"
