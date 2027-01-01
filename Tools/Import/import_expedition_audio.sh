#!/bin/sh
# Run import_expedition_audio.py in the editor's commandlet: Tools/Import/import_expedition_audio.sh [names that start with this]. Close the game first.
cd "$(dirname "$0")/../.."; W=$(cygpath -w "$PWD" | tr '\\' /); export ZS_ONLY=$1
"/c/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$W/Zombieshooter.uproject" -run=pythonscript -script="$W/Tools/Import/import_expedition_audio.py" -EnablePlugins=PythonScriptPlugin -unattended -nullrhi -nosplash -stdout 2>&1 | grep -a "expedition audio\|LogPython: Error\|Fatal error" | cut -c1-240 | head -30
