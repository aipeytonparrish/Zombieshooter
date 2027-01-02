#!/bin/sh
# Run import_lake.py in the editor's commandlet: Tools/World/import_lake.sh [ground|trees|houses|looks|hosp|materials]. Close the game first.
cd "$(dirname "$0")/../.."; W=$(cygpath -w "$PWD" | tr '\\' /)
"/c/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$W/Zombieshooter.uproject" -run=pythonscript -script="$W/Tools/World/import_lake.py $*" -EnablePlugins=PythonScriptPlugin -unattended -nullrhi > Saved/Blender/Lake/import_out.txt 2>&1
tail -${N:-60} Saved/Blender/Seal/import_log.txt | cut -c1-200; grep -i "assert\|LINK FAILED\|Traceback\|LogPython: Error\|Failed to compile\|error X" Saved/Blender/Lake/import_out.txt | head -14 | cut -c1-250
