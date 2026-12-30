#!/bin/bash
# The SEAL raid's Meshy guns and sights -> Saved/Blender/Meshy/SM_ZS_<Name>/ (real lengths in cm). Run from the project root.
W=$(cygpath -w "$PWD" | tr '\\' /); G="$W/SourceArt/ThirdParty/SealAfghan/glb"; B="/c/Program Files/Blender Foundation/Blender 5.3/blender.exe"
one() { "$B" -b --factory-startup --python "$W/Tools/Blender/prep_meshy_gun.py" -- --in "$G/$1.glb" --name SM_ZS_$2 --length $3 --tris $4 --bake 1 $5 $6 $7 $8 > "Saved/Blender/Seal/gun_$2.log" 2>&1; grep -E "^GUN.*(done|box|extent|muzzle)|Error" "Saved/Blender/Seal/gun_$2.log" | tail -4 | sed "s/^/$2 /"; }
export -f one; export W G B
LIST="${@:-all}"
{ echo "gun_scar SFSCAR 89 150000"; echo "gun_dmr SFDMR 100 150000"; echo "gun_lmg SFLMG 103 150000"; echo "gun_pistol SFPistol 20 80000"; echo "gun_shotgun SFShot 100 150000"
  echo "gun_ak SFAK 88 120000"; echo "gun_pkm SFPKM 119 150000"; echo "gun_svd SFSVD 122 120000"; echo "gun_rpg SFRPG 98 100000"
  echo "optic_holo SFHolo 9.6 40000"; echo "optic_lpvo SFLPVO 27 50000"; echo "suppressor_01 SFSupp 17 20000"; echo "nvg_01 SFNVG 17 40000"; } | { [ "$LIST" = all ] && cat || grep -E "$(echo $LIST | tr ' ' '|')"; } | xargs -P 7 -I{} bash -c 'one {}'
