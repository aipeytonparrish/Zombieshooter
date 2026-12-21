#!/bin/bash
# Rigs every Meshy soldier (see rig_meshy.py). Run from the project folder in Git Bash.
B="/c/Program Files/Blender Foundation/Blender 5.3/blender.exe"
M=SourceArt/ThirdParty/Meshy
run() { # name, height, pattern
  F=$(find $M -name "*$3*texture.fbx" | head -1)
  [ -z "$F" ] && { echo "missing $3"; return; }
  "$B" -b --factory-startup --python Tools/Blender/rig_meshy.py -- --in "$(cygpath -w "$PWD/$F")" --name $1 --height $2 --bake 1 --weights direct 2>&1 | grep -E "^RIG|Error|Traceback" | grep -v texture
}
run SK_ZS_US_T1 1.80 us_tier_1
run SK_ZS_US_T2 1.82 us_tier_2
run SK_ZS_US_T3 1.88 us_tier_3
run SK_ZS_US_T4 1.85 us_tier_4
run SK_ZS_DE_Heavy 1.95 german_heavy
