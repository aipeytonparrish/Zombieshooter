#!/bin/bash
# The SEAL raid's Meshy guns and sights -> Saved/Blender/Meshy/SM_ZS_<Name>/ (real lengths in cm). Run from the project root.
W=$(cygpath -w "$PWD" | tr '\\' /); G="$W/SourceArt/ThirdParty/SealAfghan/glb"; B="/c/Program Files/Blender Foundation/Blender 5.3/blender.exe"
one() { "$B" -b --factory-startup --python "$W/Tools/Blender/prep_meshy_gun.py" -- --in "$G/$1.glb" --name SM_ZS_$2 --length $3 --tris $4 --bake 1 $5 $6 $7 $8 $9 > "Saved/Blender/Seal/gun_$2.log" 2>&1; grep -E "^GUN.*(done|box|extent|muzzle)|Error" "Saved/Blender/Seal/gun_$2.log" | tail -4 | sed "s/^/$2 /"; }
export -f one; export W G B
LIST="${@:-all}"
{ echo "gun_scar SFSCAR 89 150000"; echo "gun_dmr SFDMR 100 150000"; echo "gun_lmg SFLMG 103 150000"; echo "gun_pistol SFPistol 20 80000"; echo "gun_shotgun SFShot 100 150000"
  echo "gun_ak SFAK 88 120000"; echo "gun_pkm SFPKM 119 150000"; echo "gun_svd SFSVD 122 120000"; echo "gun_rpg SFRPG 98 100000"
  echo "r_m4 SFM4 84 150000"; echo "r_416 SF416 80 150000"; echo "r_mk48 SFMK48 101 150000"; echo "r_bolt SFBolt 112 150000"; echo "r_compact SFP27 18.7 80000"; echo "r_pdw SFPDW 60 120000"
  echo "r_smg SFSMG 78 140000"; echo "r_spr SFSPR 101 150000"; echo "r_ebr SFEBR 98 150000"; echo "r_ar10 SFAR10 94 150000"; echo "r_blk SFBLK 74 140000"; echo "r_long SFLong 100 150000"
  echo "r_auto SFAuto 101 150000"; echo "r_fifty SFFifty 145 160000"; echo "r_mg60 SFMG60 98 160000"; echo "r_aks SFAKS 73 130000"; echo "r_p45 SFP45 21.5 80000"; echo "r_p1911 SFP1911 22 80000"
  echo "a_opt_reflex SFReflex 3.9 40000 --axis x --muzzle +"; echo "a_opt_tube SFTube 13 40000 --muzzle -"; echo "a_opt_hybrid SFHybrid 17 40000 --muzzle +"; echo "a_opt_ten SFTen 36 50000 --muzzle -"; echo "a_opt_piggy SFPiggy 26 50000 --muzzle +"
  echo "a_muz_brake SFBrake 6.5 20000 --muzzle -"; echo "a_muz_prong SFProng 6 20000 --muzzle -"; echo "a_muz_short SFShort 12 20000 --muzzle +"; echo "a_ub_angled SFAngled 12.5 30000 --muzzle +"; echo "a_ub_stubby SFStubby 4.3 30000 --axis x --muzzle -"
  echo "a_ub_stop SFStop 5.5 30000 --muzzle -"; echo "a_ub_pod SFPod 3.6 30000 --axis y --muzzle -"; echo "a_las_mini SFMini 5 30000 --muzzle -"; echo "a_las_big SFBig 13.5 30000 --muzzle -"; echo "a_las_dual SFDual 11 30000 --muzzle -"
  echo "a_micro SFMicro 4.7 40000 --axis x --muzzle -"; echo "a_prism SFPrism 15 40000 --muzzle -"; echo "a_elcan SFElcan 15.5 40000 --muzzle +"; echo "a_laser SFLaser 11.5 40000 --muzzle -"; echo "a_light SFLight 12.5 30000 --muzzle -"; echo "a_vert SFVert 4.9 30000 --axis x --muzzle -"; echo "a_bipod SFBipod 7.5 40000 --axis y --muzzle -"; echo "a_can SFCan 16.5 20000 --muzzle +"
  echo "optic_holo SFHolo 9.6 40000"; echo "optic_lpvo SFLPVO 27 50000"; echo "suppressor_01 SFSupp 17 20000"; echo "nvg_01 SFNVG 17 40000"; } | { [ "$LIST" = all ] && cat || grep -E "$(echo $LIST | tr ' ' '|')"; } | xargs -P 7 -I{} bash -c 'one {}'
