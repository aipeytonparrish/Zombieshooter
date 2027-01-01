#!/bin/sh
# Run import_kit.py in the editor's commandlet: Tools/Seal/import_kit.sh [material] [camo] [name ...]. Close the game first.
cd "$(dirname "$0")/../.."; W=$(cygpath -w "$PWD" | tr '\\' /)
"/c/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$W/Zombieshooter.uproject" -run=pythonscript -script="$W/Tools/Seal/import_kit.py $*" -EnablePlugins=SkeletalMeshModelingTools,PythonScriptPlugin -unattended -nullrhi > Saved/Blender/Seal/import_kit_out.txt 2>&1
tail -${LINES_:-4} Saved/Blender/Seal/import_log.txt; grep -i "assert\|LINK FAILED\|Traceback\|LogPython: Error\|Failed to compile\|error X" Saved/Blender/Seal/import_kit_out.txt | head -8 | cut -c1-250
