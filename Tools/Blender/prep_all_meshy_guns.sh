#!/bin/bash
# Prepares every Meshy gun, launcher, optic, drone and tank (see prep_meshy_gun.py). Run from the project folder in Git Bash.
B="/c/Program Files/Blender Foundation/Blender 5.3/blender.exe"
M=SourceArt/ThirdParty/Meshy
run() { # name, length cm, pattern, tris, extra args
  F=$(find $M -name "*$3*texture.fbx" | head -1)
  [ -z "$F" ] && { echo "missing $3"; return; }
  "$B" -b --factory-startup --python Tools/Blender/prep_meshy_gun.py -- --in "$(cygpath -w "$PWD/$F")" --name $1 --length $2 --tris $4 --bake 1 $5 2>&1 | grep -E "^GUN|Error|Traceback" | grep -v "^GUN.*baked"
}
run SM_ZS_Thompson 85 Allied_Futuristic_Thompson 100000
run SM_ZS_Garand 110 Allied_Futuristic_M1_Garand 100000
run SM_ZS_BAR 119 Allied_Futuristic_BAR 110000 "--muzzle -"
run SM_ZS_USRocket 150 American_Dieselpunk_Rocket_Launcher 120000
run SM_ZS_G41 113 Red_Glow_Gewehr_41 100000
run SM_ZS_G41B 113 _Futuristic_Gewehr_41 100000
run SM_ZS_MP40 83 Red_Glow_MP40 100000
run SM_ZS_MG42 122 Red_Glow_MG42 110000
run SM_ZS_DERocket 160 German_Dieselpunk_Rocket_Launcher 110000 "--muzzle +"
run SM_ZS_US2x 14 american_2x_optic 60000
run SM_ZS_US4x 24 american_4x_optic 60000
run SM_ZS_DE2x 14 german_2x_optic 60000
run SM_ZS_DE4x 24 german_4x_optic 60000
run SM_ZS_USDrone 120 american_flying_drone 150000
run SM_ZS_DEDrone 120 german_flying_drone 150000
run SM_ZS_Sherman 620 american_sherman 300000
run SM_ZS_Tiger 640 german_tiger 300000
