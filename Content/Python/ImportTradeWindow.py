import os
import unreal

png_path = os.path.join(unreal.Paths.project_content_dir(), "UI", "trade_window.png")
if not os.path.isfile(png_path):
    unreal.log_error(f"trade_window.png not found: {png_path}")
else:
    task = unreal.AssetImportTask()
    task.filename = png_path
    task.destination_path = "/Game/UI"
    task.destination_name = "trade_window"
    task.replace_existing = True
    task.automated = True
    task.save = True

    texture_factory = unreal.TextureFactory()
    texture_factory.suppress_import_dialogs = True
    task.factory = texture_factory

    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    unreal.EditorAssetLibrary.save_directory("/Game/UI")
    unreal.log("Imported /Game/UI/trade_window")
