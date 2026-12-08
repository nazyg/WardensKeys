import os, json, math, unreal
HERE = os.path.dirname(os.path.abspath(__file__))
out = {"actors": [], "cdo": {}, "paths": {}}

def gp(obj, names):
    r = {}
    for n in names:
        try:
            v = obj.get_editor_property(n)
            if isinstance(v, unreal.Vector): v = [v.x, v.y, v.z]
            elif isinstance(v, (unreal.Object,)): v = v.get_name()
            elif not isinstance(v, (int, float, bool, str)): v = str(v)
            r[n] = v
        except Exception:
            pass
    return r

def comps(actor):
    r = {}
    for c in actor.get_components_by_class(unreal.ActorComponent):
        d = gp(c, ["sight_radius", "peripheral_vision_angle", "sensing_interval", "hearing_threshold",
                   "los_hearing_threshold", "hearing_max_sound_age", "only_sense_players", "see_pawns", "hear_noises",
                   "sphere_radius", "box_extent", "max_walk_speed", "max_walk_speed_crouched", "max_acceleration",
                   "braking_deceleration_walking", "jump_z_velocity", "capsule_radius", "capsule_half_height",
                   "relative_location", "target_arm_length"])
        if d: r[c.get_name()] = d
    return r

BPVARS = ["ChaseSpeed", "PatrolSpeed", "CrouchDetectRange", "SprintSpeed", "MaxStamina", "Stamina", "StaminaDrain",
          "StaminaRegen", "RearmTime", "KeysRequired", "KeysCollected", "IsArmed", "IsUnlocked"]

unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level("/Game/GAME3020/Map/MAP_Main")
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
interesting = ("BP_Key", "BP_AlarmTrap", "BP_Exit", "BP_Warden", "PlayerStart", "TargetPoint", "BP_ThirdPersonCharacter", "NavMeshBoundsVolume", "RecastNavMesh")
for a in actors:
    cn = a.get_class().get_name()
    if not cn.startswith(interesting): continue
    l = a.get_actor_location()
    e = {"class": cn, "label": a.get_actor_label(), "loc": [round(l.x), round(l.y), round(l.z)],
         "yaw": round(a.get_actor_rotation().yaw), "vars": gp(a, BPVARS), "comps": comps(a)}
    if cn.startswith("NavMeshBoundsVolume"):
        o, ext = a.get_actor_bounds(False)
        e["bounds_extent"] = [ext.x, ext.y, ext.z]
    out["actors"].append(e)

for path in ["/Game/ThirdPerson/Blueprints/BP_ThirdPersonCharacter", "/Game/GAME3020/Blueprints/AI/BP_Warden",
             "/Game/ThirdPerson/Blueprints/BP_ThirdPersonGameMode", "/Game/GAME3020/Blueprints/Gameplay/BP_AlarmTrap"]:
    cls = unreal.EditorAssetLibrary.load_blueprint_class(path)
    cdo = unreal.get_default_object(cls)
    out["cdo"][path.split("/")[-1]] = gp(cdo, BPVARS)

# Nav path lengths between important points
pts = {}
for e in out["actors"]:
    if e["class"].startswith(("BP_Key", "BP_Exit", "BP_Warden", "PlayerStart", "BP_ThirdPersonCharacter")):
        pts[e["label"]] = unreal.Vector(*e["loc"])
names = list(pts)
for i, a in enumerate(names):
    for b in names[i + 1:]:
        try:
            p = unreal.NavigationSystemV1.find_path_to_location_synchronously(world, pts[a], pts[b])
            pp = p.get_editor_property("path_points") if p else []
            length = sum((pp[k + 1] - pp[k]).length() for k in range(len(pp) - 1)) if len(pp) > 1 else -1
            out["paths"][a + " -> " + b] = round(length)
        except Exception as ex:
            out["paths"][a + " -> " + b] = "err %s" % ex

with open(os.path.join(HERE, "tuning_dump.json"), "w") as f:
    json.dump(out, f, indent=1)
unreal.SystemLibrary.quit_editor()
