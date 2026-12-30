#!/bin/bash
# Every motion clip in clips.txt onto the game's skeleton, six at a time (names as arguments: only those).
cd "$(dirname "$0")/../.."; W=$(cygpath -w "$PWD" | tr '\\' /); export W; export B="/c/Program Files/Blender Foundation/Blender 5.3/blender.exe"
one() { set -- $1; n=$1; k=$2; shift 2
"$B" -b --factory-startup --python "$W/Tools/Seal/retarget.py" -- --in "$W/SourceArt/ThirdParty/SealAfghan/motion/clips/${n}_bare.glb" --name A_ZS_Seal_$n --sheet $k --shots 10 "$@" > Saved/Blender/Seal/rt_$n.log 2>&1; grep -q "Traceback" Saved/Blender/Seal/rt_$n.log && echo "$n FAILED" || echo "$n ok"; }
export -f one
tr -d '\r' < Tools/Seal/clips.txt | while read -r l; do n=${l%% *}; [ $# -gt 0 ] && [[ " $* " != *" $n "* ]] && continue; echo "$l"; done | xargs -P 6 -d '\n' -I{} bash -c 'one "$1"' _ {}
