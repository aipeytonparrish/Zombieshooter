"""Round 4: the Reich's men (tiers 1-3) into the game: Tools/Import/import_meshy.py for just them.
Make them first with Tools/Blender/reich_men.py (Saved/Blender/Meshy/SK_ZS_DE_T1..T3/), then:
  UnrealEditor-Cmd.exe Zombieshooter.uproject -run=pythonscript -script="<abs path>/import_reich_men.py" -unattended -nullrhi
They land in /Game/ZS_Imported/Meshy/SK_ZS_DE_T<n>/ (SK_ + MI_ + textures, red glow), on the mannequin skeleton with its
physics asset; ZSCharacterCatalog::Bodies() rows 13-15 wear them (until then those rows wear the US models, graded in code).
"""
import os
import runpy
import sys

sys.argv = ["import_meshy.py", "SK_ZS_DE_T1", "SK_ZS_DE_T2", "SK_ZS_DE_T3"]
runpy.run_path(os.path.join(os.path.dirname(os.path.abspath(__file__)), "import_meshy.py"), run_name="__main__")
