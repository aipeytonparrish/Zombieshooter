#!/bin/sh
# Bring the recordings into the game (bake.py first). Close the game and the editor first.
cd "$(dirname "$0")/../.."; W=$(cygpath -w "$PWD" | tr '\\' /); rm -f Saved/voice_import.txt
"/c/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$W/Zombieshooter.uproject" -run=pythonscript -script="$W/Tools/Voice/import_voices.py" -EnablePlugins=PythonScriptPlugin -unattended -nullrhi > Saved/voice_import_out.txt 2>&1
cat Saved/voice_import.txt || echo "IMPORT FAILED, see Saved/voice_import_out.txt"; grep "VOICE not\|Traceback\|LogPython: Error" Saved/voice_import_out.txt | head -5
