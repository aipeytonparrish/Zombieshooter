"""Add (or refresh) the nyc_cover.py pieces in the existing /Game/ZS/Maps/L_NYC and save it. Editor must be closed:
UnrealEditor-Cmd.exe Zombieshooter.uproject -run=pythonscript -script=<this file> -unattended -nullrhi
"""
import os
import sys
import unreal
sys.path.append(os.path.dirname(__file__))
import nyc_cover  # noqa: E402

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if not les.load_level("/Game/ZS/Maps/L_NYC"):
    raise RuntimeError("load L_NYC failed")
old = [a for a in eas.get_all_level_actors() if a.get_actor_label().startswith(nyc_cover.LABEL)]
for a in old:
    eas.destroy_actor(a)
n = nyc_cover.add_cover(eas, lambda s: unreal.log_warning("ZSCOVER " + s))
les.save_current_level()
unreal.log_warning("ZSCOVER done: removed %d, added %d" % (len(old), n))
