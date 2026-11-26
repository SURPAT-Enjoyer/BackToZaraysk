"""Создаёт L_MainMenu и задаёт GameMode override для Gym_Default."""
import unreal

MENU_MAP = "/Game/BackToZaraysk/Maps/Menu/L_MainMenu"
GYM_MAP = "/Game/BackToZaraysk/Maps/Gym/Gym_Default"
GYM_GAME_MODE_ASSET = "/Game/BackToZaraysk/Core/GameModes/GM_PlayerGameMode"
GYM_GAME_MODE_CLASS = "/Game/BackToZaraysk/Core/GameModes/GM_PlayerGameMode.GM_PlayerGameMode_C"
NATIVE_GYM_GAME_MODE = "/Script/BackToZaraysk.BackToZarayskGameModeBase"


def wait_for_assets() -> None:
    asset_registry = unreal.AssetRegistryHelpers.get_asset_registry()
    asset_registry.wait_for_completion()


def resolve_gym_game_mode_class():
    wait_for_assets()
    if unreal.EditorAssetLibrary.does_asset_exist(GYM_GAME_MODE_ASSET):
        game_mode_class = unreal.load_class(None, GYM_GAME_MODE_CLASS)
        if game_mode_class:
            return game_mode_class
    return unreal.load_class(None, NATIVE_GYM_GAME_MODE)


def ensure_directory(path: str) -> None:
    if not unreal.EditorAssetLibrary.does_directory_exist(path):
        unreal.EditorAssetLibrary.make_directory(path)
        unreal.log(f"Created directory: {path}")


def create_main_menu_level() -> None:
    ensure_directory("/Game/BackToZaraysk/Maps/Menu")

    if unreal.EditorAssetLibrary.does_asset_exist(MENU_MAP):
        unreal.log(f"Main menu map already exists: {MENU_MAP}")
        return

    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not level_subsystem:
        unreal.log_error("LevelEditorSubsystem unavailable")
        return

    if not level_subsystem.new_level(MENU_MAP):
        unreal.log_error(f"Failed to create level: {MENU_MAP}")
        return

    editor_actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if editor_actor_subsystem:
        light_class = unreal.DirectionalLight.static_class()
        light = editor_actor_subsystem.spawn_actor_from_class(
            light_class,
            unreal.Vector(0.0, 0.0, 500.0),
            unreal.Rotator(-45.0, 45.0, 0.0),
        )
        if light:
            unreal.log("Spawned DirectionalLight on main menu map")

    level_subsystem.save_current_level()
    unreal.log(f"Created main menu map: {MENU_MAP}")


def set_gym_game_mode_override() -> None:
    if not unreal.EditorAssetLibrary.does_asset_exist(GYM_MAP):
        unreal.log_warning(f"Gym map not found, skip GameMode override: {GYM_MAP}")
        return

    game_mode_class = resolve_gym_game_mode_class()
    if not game_mode_class:
        unreal.log_warning("Failed to resolve gym GameMode class")
        return

    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not level_subsystem:
        unreal.log_error("LevelEditorSubsystem unavailable")
        return

    if not level_subsystem.load_level(GYM_MAP):
        unreal.log_error(f"Failed to load gym map: {GYM_MAP}")
        return

    world = level_subsystem.get_current_level().get_world() if level_subsystem.get_current_level() else None
    if not world:
        unreal.log_error("No world after loading gym map")
        return

    world_settings = world.get_world_settings()
    if world_settings and game_mode_class:
        world_settings.set_editor_property("default_game_mode", game_mode_class)
        unreal.log(f"Set Gym_Default GameMode override: {game_mode_class.get_name()}")

    level_subsystem.save_current_level()
    unreal.log("Saved Gym_Default with GameMode override")


def main() -> None:
    create_main_menu_level()
    set_gym_game_mode_override()
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    unreal.log("SetupMainMenu finished")


if __name__ == "__main__":
    main()
