"""Undo the over-dark lighting from m3_pass.py: restore sun/sky, neutral exposure, softer vignette."""
import os, unreal
HERE = os.path.dirname(os.path.abspath(__file__))
log = []
unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level("/Game/GAME3020/Map/MAP_Main")
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
for a in actors:
    if isinstance(a, unreal.DirectionalLight):
        a.light_component.set_intensity(6.0); log.append("DirectionalLight -> 6.0")
    elif isinstance(a, unreal.SkyLight):
        a.light_component.set_intensity(1.0); log.append("SkyLight -> 1.0")
    elif isinstance(a, unreal.PostProcessVolume) and a.get_actor_label() == "PPV_M3_Mood":
        s = a.get_editor_property("settings")
        s.set_editor_property("override_auto_exposure_bias", True)
        s.set_editor_property("auto_exposure_bias", 0.0)
        s.set_editor_property("override_auto_exposure_min_brightness", False)
        s.set_editor_property("override_vignette_intensity", True)
        s.set_editor_property("vignette_intensity", 0.45)
        a.set_editor_property("settings", s)
        log.append("PPV_M3_Mood: exposure bias 0, min brightness override off, vignette 0.45")
unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level()
log.append("MAP_Main saved")
open(os.path.join(HERE, "fix_lighting.log"), "w").write("\n".join(log) + "\n")
unreal.SystemLibrary.quit_editor()
