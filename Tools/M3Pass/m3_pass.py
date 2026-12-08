"""Warden's Keys M3 pass: import audio, place ambient sound, patrol points and lights in MAP_Main.
Run with:  UnrealEditor.exe WardensKeys.uproject -ExecutePythonScript="<path>\\m3_pass.py"
Safe to re-run: actors in the M3_* outliner folders are removed and placed again.
"""
import os
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
MAP = "/Game/GAME3020/Map/MAP_Main"
AUDIO_DIR = "/Game/GAME3020/Audio"
WAVS = ["SFX_Footstep_01", "SFX_Footstep_02", "SFX_Footstep_03", "SFX_Footstep_04", "SFX_Ambient_Dungeon"]
M3_FOLDERS = ("M3_Lighting", "M3_Patrol", "M3_Audio")
log_lines = []


def log(msg):
    unreal.log("[M3Pass] " + msg)
    log_lines.append(msg)


def import_audio():
    tasks = []
    for name in WAVS:
        t = unreal.AssetImportTask()
        t.filename = os.path.join(HERE, name + ".wav")
        t.destination_path = AUDIO_DIR
        t.automated = True
        t.replace_existing = True
        t.save = True
        tasks.append(t)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    amb = unreal.load_asset(AUDIO_DIR + "/SFX_Ambient_Dungeon")
    amb.set_editor_property("looping", True)
    unreal.EditorAssetLibrary.save_loaded_asset(amb)
    log("Imported %d sounds into %s" % (len(WAVS), AUDIO_DIR))
    return amb


def cls_name(actor):
    return actor.get_class().get_name()


def point_light(actors, loc, color, intensity, radius, label):
    a = actors.spawn_actor_from_class(unreal.PointLight, loc)
    c = a.point_light_component
    c.set_intensity(intensity)
    c.set_light_color(color)
    c.set_attenuation_radius(radius)
    c.set_cast_shadows(False)
    a.set_actor_label(label)
    a.set_folder_path("M3_Lighting")
    return a


def main():
    amb_wave = import_audio()

    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(MAP)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    # Remove anything from a previous run
    for a in actors.get_all_level_actors():
        if str(a.get_folder_path()) in M3_FOLDERS:
            actors.destroy_actor(a)

    all_actors = actors.get_all_level_actors()
    up = unreal.Vector(0, 0, 150)

    # Lights at keys, traps and exit
    n = {"key": 0, "trap": 0, "exit": 0}
    for a in all_actors:
        name, loc = cls_name(a), a.get_actor_location()
        if name.startswith("BP_Key"):
            n["key"] += 1
            point_light(actors, loc + up, unreal.LinearColor(1.0, 0.75, 0.35, 1), 6.0, 450.0, "Light_Key_%02d" % n["key"])
        elif name.startswith("BP_AlarmTrap"):
            n["trap"] += 1
            point_light(actors, loc + unreal.Vector(0, 0, 80), unreal.LinearColor(1.0, 0.1, 0.05, 1), 3.0, 280.0, "Light_Trap_%02d" % n["trap"])
        elif name.startswith("BP_Exit"):
            n["exit"] += 1
            point_light(actors, loc + unreal.Vector(0, 0, 250), unreal.LinearColor(0.2, 1.0, 0.35, 1), 15.0, 700.0, "Light_Exit_%02d" % n["exit"])
    log("Lights placed: %d keys, %d traps, %d exit" % (n["key"], n["trap"], n["exit"]))

    # Dim the sun and sky (originals logged so they can be restored)
    for a in all_actors:
        if isinstance(a, (unreal.DirectionalLight, unreal.SkyLight)):
            c = a.light_component
            old = c.get_editor_property("intensity")
            c.set_intensity(old * 0.5)
            log("%s intensity %.3f -> %.3f" % (a.get_actor_label(), old, old * 0.5))

    # Post process: darker exposure, vignette, cooler colour
    ppv = actors.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, 0))
    ppv.set_actor_label("PPV_M3_Mood")
    ppv.set_folder_path("M3_Lighting")
    ppv.set_editor_property("unbound", True)
    s = ppv.get_editor_property("settings")
    for prop, val in [
        ("auto_exposure_bias", -1.0),
        ("auto_exposure_min_brightness", 1.0),
        ("vignette_intensity", 0.6),
        ("color_saturation", unreal.Vector4(0.85, 0.9, 1.0, 1.0)),
    ]:
        s.set_editor_property("override_" + prop, True)
        s.set_editor_property(prop, val)
    ppv.set_editor_property("settings", s)
    log("Post process volume added (exposure bias -1, vignette 0.6)")

    # Ambient loop, heard everywhere at the same volume
    amb = actors.spawn_actor_from_class(unreal.AmbientSound, unreal.Vector(0, 0, 200))
    amb.set_actor_label("Ambient_Dungeon")
    amb.set_folder_path("M3_Audio")
    ac = amb.audio_component
    ac.set_sound(amb_wave)
    ac.set_editor_property("volume_multiplier", 0.35)
    ac.set_editor_property("allow_spatialization", False)
    log("Ambient sound placed")

    # Four patrol points in a square around each Warden
    offsets = [(600, 600), (600, -600), (-600, -600), (-600, 600)]
    w = 0
    for a in all_actors:
        if cls_name(a).startswith("BP_Warden"):
            w += 1
            base = a.get_actor_location()
            for i, (x, y) in enumerate(offsets):
                tp = actors.spawn_actor_from_class(unreal.TargetPoint, base + unreal.Vector(x, y, 0))
                tp.set_actor_label("Warden%d_Patrol_%d" % (w, i + 1))
                tp.set_folder_path("M3_Patrol")
    log("Patrol points placed for %d Wardens" % w)

    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level()
    log("MAP_Main saved")


try:
    main()
    log("DONE")
except Exception as e:
    log("FAILED: %r" % e)
    raise
finally:
    with open(os.path.join(HERE, "m3_pass.log"), "w") as f:
        f.write("\n".join(log_lines) + "\n")
    if os.environ.get("M3PASS_NO_QUIT") != "1":
        unreal.SystemLibrary.quit_editor()
