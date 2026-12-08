import os, unreal
out = []
bp = unreal.load_asset("/Game/GAME3020/UI/WBP_HUD")
out.append("WBP_HUD loaded: %s" % (bp is not None))
if bp:
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    out.append("saved: %s" % unreal.EditorAssetLibrary.save_loaded_asset(bp, False))
for name in ["WKPolishSubsystem", "WKPolishManager", "WKBurst"]:
    out.append("%s class: %s" % (name, unreal.find_object(None, "/Script/WardensKeys." + name) is not None))
open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "check_hud.log"), "w").write("\n".join(out) + "\n")
unreal.SystemLibrary.quit_editor()
