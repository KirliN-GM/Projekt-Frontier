import unreal
unreal.log("FRONTIER_ENGINE_PROBE " + unreal.SystemLibrary.get_engine_version())
for feature in ["BlueprintEditorLibrary", "MaterialEditingLibrary","LevelEditorSubsystem","EditorAssetLibrary","SubobjectDataSubsystem","KismetEditorUtilities","EditorLevelLibrary","AssetToolsHelpers","GameplayStatics","BlueprintFactory","BlueprintEditorSubsystem","EditorUtilityLibrary"]:
    unreal.log("FRONTIER_ENGINE_PROBE "+feature+" "+str(hasattr(unreal,feature)))
