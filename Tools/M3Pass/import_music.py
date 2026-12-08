import os, unreal
HERE = os.path.dirname(os.path.abspath(__file__))
log = []
tasks = []
for name in ["MUS_Calm_Loop", "MUS_Chase_Loop"]:
    t = unreal.AssetImportTask()
    t.filename = os.path.join(HERE, name + ".wav"); t.destination_path = "/Game/GAME3020/Audio"
    t.automated = True; t.replace_existing = True; t.save = True
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for name in ["MUS_Calm_Loop", "MUS_Chase_Loop"]:
    a = unreal.load_asset("/Game/GAME3020/Audio/" + name)
    if a:
        a.set_editor_property("looping", True)
        unreal.EditorAssetLibrary.save_loaded_asset(a, False)
        log.append("%s imported, looping" % name)
    else:
        log.append("%s FAILED" % name)
open(os.path.join(HERE, "import_music.log"), "w").write("\n".join(log) + "\n")
unreal.SystemLibrary.quit_editor()
