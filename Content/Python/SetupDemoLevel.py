"""Создаёт демо-уровень L_Demo с базовыми объектами для старта игры."""
import unreal

DEMO_MAP = "/Game/BackToZaraysk/Maps/Demo/L_Demo"
GYM_GAME_MODE_ASSET = "/Game/BackToZaraysk/Core/GameModes/GM_PlayerGameMode"
GYM_GAME_MODE_CLASS = "/Game/BackToZaraysk/Core/GameModes/GM_PlayerGameMode.GM_PlayerGameMode_C"
NATIVE_GYM_GAME_MODE = "/Script/BackToZaraysk.BackToZarayskGameModeBase"
ENGINE_CUBE_MESH = "/Engine/BasicShapes/Cube.Cube"
ENGINE_CUBE_MATERIAL = "/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"
ACTORS_TO_REMOVE = (
    "SM_SkySphere",
    "VolumetricCloud",
    "BTZ_Outdoor_Atmosphere",
    "Demo_SkyAtmosphere",
    "Demo_SkyLight",
    "Demo_Sun",
    "Demo_HeightFog",
    "Demo_Floor",
    "Demo_PlayerStart",
)


def wait_for_assets() -> None:
    asset_registry = unreal.AssetRegistryHelpers.get_asset_registry()
    asset_registry.wait_for_completion()


def resolve_game_mode_class():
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


def remove_existing_demo_actors(editor_actor_subsystem) -> None:
    for actor in editor_actor_subsystem.get_all_level_actors():
        if not actor:
            continue
        label = actor.get_actor_label()
        if label in ACTORS_TO_REMOVE:
            editor_actor_subsystem.destroy_actor(actor)


def configure_world_settings(world) -> None:
    world_settings = world.get_world_settings()
    if not world_settings:
        return

    world_settings.set_editor_property("global_gravity_z", -980.0)
    world_settings.set_editor_property("kill_z", -5000.0)
    unreal.log("Set demo world gravity to -980")


def spawn_floor(editor_actor_subsystem) -> None:
    cube_mesh = unreal.load_asset(ENGINE_CUBE_MESH)
    cube_material = unreal.load_asset(ENGINE_CUBE_MATERIAL)
    if not cube_mesh:
        unreal.log_warning("Engine cube mesh not found, skip floor")
        return

    floor = editor_actor_subsystem.spawn_actor_from_class(
        unreal.StaticMeshActor.static_class(),
        unreal.Vector(0.0, 0.0, -50.0),
        unreal.Rotator(0.0, 0.0, 0.0),
    )
    if not floor:
        unreal.log_warning("Failed to spawn demo floor")
        return

    floor.set_actor_label("Demo_Floor")
    static_mesh_component = floor.static_mesh_component
    if static_mesh_component:
        static_mesh_component.set_static_mesh(cube_mesh)
        static_mesh_component.set_world_scale3d(unreal.Vector(40.0, 40.0, 0.5))
        if cube_material:
            static_mesh_component.set_material(0, cube_material)
        static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.QUERY_AND_PHYSICS)
        static_mesh_component.set_collision_profile_name("BlockAll")


def spawn_player_start(editor_actor_subsystem) -> None:
    player_start = editor_actor_subsystem.spawn_actor_from_class(
        unreal.PlayerStart.static_class(),
        unreal.Vector(0.0, 0.0, 120.0),
        unreal.Rotator(0.0, 0.0, 0.0),
    )
    if player_start:
        player_start.set_actor_label("Demo_PlayerStart")


def spawn_lighting(editor_actor_subsystem) -> None:
    sun = editor_actor_subsystem.spawn_actor_from_class(
        unreal.DirectionalLight.static_class(),
        unreal.Vector(0.0, 0.0, 500.0),
        unreal.Rotator(-45.0, 45.0, 0.0),
    )
    if sun:
        sun.set_actor_label("Demo_Sun")
        light_component = sun.get_component_by_class(unreal.DirectionalLightComponent)
        if light_component:
            light_component.set_intensity(10.0)
            light_component.set_light_color(unreal.LinearColor(1.0, 0.96, 0.9, 1.0))
            light_component.set_atmosphere_sun_light(True)
            light_component.set_atmosphere_sun_light_index(0)

    sky_atmosphere = editor_actor_subsystem.spawn_actor_from_class(
        unreal.SkyAtmosphere.static_class(),
        unreal.Vector(0.0, 0.0, 0.0),
        unreal.Rotator(0.0, 0.0, 0.0),
    )
    if sky_atmosphere:
        sky_atmosphere.set_actor_label("Demo_SkyAtmosphere")

    sky_light = editor_actor_subsystem.spawn_actor_from_class(
        unreal.SkyLight.static_class(),
        unreal.Vector(0.0, 0.0, 0.0),
        unreal.Rotator(0.0, 0.0, 0.0),
    )
    if sky_light:
        sky_light.set_actor_label("Demo_SkyLight")
        sky_light_component = sky_light.get_component_by_class(unreal.SkyLightComponent)
        if sky_light_component:
            sky_light_component.set_intensity(1.0)
            sky_light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
            sky_light_component.recapture_sky()


def populate_demo_level() -> None:
    editor_actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not editor_actor_subsystem or not level_subsystem:
        unreal.log_error("Editor subsystems unavailable")
        return

    world = level_subsystem.get_current_level().get_world() if level_subsystem.get_current_level() else None
    if not world:
        unreal.log_error("No world for demo level")
        return

    remove_existing_demo_actors(editor_actor_subsystem)
    configure_world_settings(world)
    spawn_floor(editor_actor_subsystem)
    spawn_player_start(editor_actor_subsystem)
    spawn_lighting(editor_actor_subsystem)


def set_game_mode_override() -> None:
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not level_subsystem:
        unreal.log_error("LevelEditorSubsystem unavailable")
        return

    world = level_subsystem.get_current_level().get_world() if level_subsystem.get_current_level() else None
    if not world:
        unreal.log_error("No world for demo level")
        return

    game_mode_class = resolve_game_mode_class()
    world_settings = world.get_world_settings()
    if world_settings and game_mode_class:
        world_settings.set_editor_property("default_game_mode", game_mode_class)
        unreal.log(f"Set demo level GameMode override: {game_mode_class.get_name()}")


def create_demo_level() -> None:
    ensure_directory("/Game/BackToZaraysk/Maps/Demo")

    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not level_subsystem:
        unreal.log_error("LevelEditorSubsystem unavailable")
        return

    if unreal.EditorAssetLibrary.does_asset_exist(DEMO_MAP):
        unreal.log(f"Demo map already exists, refreshing content: {DEMO_MAP}")
        if not level_subsystem.load_level(DEMO_MAP):
            unreal.log_error(f"Failed to load demo map: {DEMO_MAP}")
            return
    else:
        if not level_subsystem.new_level(DEMO_MAP):
            unreal.log_error(f"Failed to create demo map: {DEMO_MAP}")
            return

    populate_demo_level()
    set_game_mode_override()
    level_subsystem.save_current_level()
    unreal.log(f"Demo level ready: {DEMO_MAP}")


def main() -> None:
    create_demo_level()
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    unreal.log("SetupDemoLevel finished")


if __name__ == "__main__":
    main()
