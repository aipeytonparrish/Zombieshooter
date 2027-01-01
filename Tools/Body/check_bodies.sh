#!/bin/sh
# Every body, its file and its asset, against Docs/BodyStandard.md (the game and the editor closed). Exit 1 when one is wrong.
cd "$(dirname "$0")/../.." || exit 2
P="$(pwd -W 2>/dev/null || pwd)"; mkdir -p Saved/BodyCheck; rm -f Saved/BodyCheck/assets.txt
E="/c/Program Files/Epic Games/UE_5.8/Engine/Binaries"; F=0
"$E/ThirdParty/Python3/Win64/python.exe" -I Tools/Body/fbx_root.py Saved/Blender/Meshy/SK_ZS_Op?/SK_ZS_Op?_*.fbx Saved/Blender/Meshy/SK_ZS_Seal_*/*.fbx Saved/Blender/Seal/gear/g_*.fbx || F=1
"$E/Win64/UnrealEditor-Cmd.exe" "$P/Zombieshooter.uproject" -run=pythonscript -script="$P/Tools/Body/audit_bodies.py" \
  -EnablePlugins=SkeletalMeshModelingTools,PythonScriptPlugin -unattended -nosplash -nullrhi -NoSound > Saved/BodyCheck/audit_log.txt 2>&1 < /dev/null
[ -f Saved/BodyCheck/assets.txt ] || { echo "BODY ASSETS did not run"; grep -a "Error" Saved/BodyCheck/audit_log.txt | tail -20; exit 2; }
cat Saved/BodyCheck/assets.txt; grep -q "ASSETS PASS" Saved/BodyCheck/assets.txt && [ $F = 0 ]
