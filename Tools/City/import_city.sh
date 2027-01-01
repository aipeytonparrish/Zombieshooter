#!/bin/sh
# Run import_city.py in the editor's commandlet: Tools/City/import_city.sh [names|materials|crowd ...]. Close the game first.
cd "$(dirname "$0")/../.."; W=$(cygpath -w "$PWD" | tr '\\' /)
"/c/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$W/Zombieshooter.uproject" -run=pythonscript -script="$W/Tools/City/import_city.py $*" -EnablePlugins=PythonScriptPlugin -unattended -nullrhi > Saved/Blender/City/import_out.txt 2>&1
tail -${N:-60} Saved/Blender/City/import_log.txt; grep -i "assert\|LINK FAILED\|Traceback\|LogPython: Error\|Failed to compile\|error X" Saved/Blender/City/import_out.txt | head -14 | cut -c1-250
