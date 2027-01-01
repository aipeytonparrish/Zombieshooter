#!/bin/sh
# Run import_seal.py in the editor's commandlet: Tools/Seal/import.sh [names|looks|materials|valley|dust ...]. Close the game first.
cd "$(dirname "$0")/../.."; W=$(cygpath -w "$PWD" | tr '\\' /)
"/c/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$W/Zombieshooter.uproject" -run=pythonscript -script="$W/Tools/Seal/import_seal.py $*" -EnablePlugins=SkeletalMeshModelingTools,PythonScriptPlugin -unattended -nullrhi > Saved/Blender/Seal/import_out.txt 2>&1
tail -6 Saved/Blender/Seal/import_log.txt; grep -i "assert\|LINK FAILED\|Traceback\|LogPython: Error\|Failed to compile" Saved/Blender/Seal/import_out.txt | head -8 | cut -c1-250
