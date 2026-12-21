"""Round 6, the map: runs the round's two map imports in one editor session (the test queue takes one script a call).

  UnrealEditor-Cmd Zombieshooter.uproject -run=pythonscript -script="<abs path>/Tools/Import/import_map_r6.py"
      import_tank_wreck.py (the knocked-out Tiger's pieces) and create_shell_hd.py (the gutted shells' sharper
      materials). Logs "[r6map]" lines.
"""
import os
import runpy
import traceback

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
for script in ("import_tank_wreck.py", "create_shell_hd.py"):
    unreal.log("[r6map] running " + script)
    try:
        runpy.run_path(os.path.join(HERE, script), run_name="__main__")
    except Exception:
        unreal.log_error("[r6map] " + script + " failed: " + traceback.format_exc())
