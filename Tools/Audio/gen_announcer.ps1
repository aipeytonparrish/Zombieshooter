# Generates the arcade announcer's raw voice lines with the Windows speech synthesizer (no downloads, our own audio).
# Usage: powershell -NoProfile -File gen_announcer.ps1 <outDir>
# Then: python -I process_announcer.py <outDir> <finalDir>   (deepens + punches up the voice)
param([string]$OutDir)
Add-Type -AssemblyName System.Speech
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$lines = [ordered]@{
  'DoubleKill'    = 'Double kill!'
  'TripleKill'    = 'Triple kill!'
  'QuadKill'      = 'Quad kill!'
  'Rampage'       = 'Rampage!'
  'Massacre'      = 'Massacre!'
  'Carnage'       = 'Carnage!'
  'Excommunicated'= 'Ex communicated!'
  'OnFire'        = 'On fire!'
  'Unstoppable'   = 'Unstoppable!'
  'Untouchable'   = 'Untouchable!'
  'Legendary'     = 'Legendary!'
  'Headshot'      = 'Head shot!'
  'HereTheyCome'  = 'Here they come!'
  'RoundSurvived' = 'Round survived.'
  'BossIncoming'  = 'Boss incoming!'
  'Horde'         = 'Horde incoming!'
  'Exotic'        = 'Exotic drop!'
  'MaxAmmo'       = 'Max ammo!'
}
$fmt = New-Object System.Speech.AudioFormat.SpeechAudioFormatInfo(44100, [System.Speech.AudioFormat.AudioBitsPerSample]::Sixteen, [System.Speech.AudioFormat.AudioChannel]::Mono)
foreach ($k in $lines.Keys) {
  $s = New-Object System.Speech.Synthesis.SpeechSynthesizer
  $s.SelectVoice('Microsoft David Desktop')
  $s.Rate = -2
  $s.Volume = 100
  $path = Join-Path $OutDir "$k.wav"
  $s.SetOutputToWaveFile($path, $fmt)
  $ssml = "<speak version='1.0' xmlns='http://www.w3.org/2001/10/synthesis' xml:lang='en-US'><prosody pitch='low' rate='slow'><emphasis level='strong'>$($lines[$k])</emphasis></prosody></speak>"
  $s.SpeakSsml($ssml)
  $s.Dispose()
  Write-Output "$k -> $path"
}
