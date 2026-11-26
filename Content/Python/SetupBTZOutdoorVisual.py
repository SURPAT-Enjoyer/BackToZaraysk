"""Place BTZ outdoor atmosphere actor on Gym_Default."""
import unreal

GYM_MAP = "/Game/BackToZaraysk/Maps/Gym/Gym_Default"
ATMOSPHERE_CLASS = "/Script/BackToZaraysk.BTZOutdoorAtmosphere"
ATMOSPHERE_TAG = "BTZ_Outdoor_Atmosphere"


def ensure_atmosphere_actor() -> None:
    editor_actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not editor_actor_subsystem:
        unreal.log_error("EditorActorSubsystem unavailable")
        return

    atmosphere_class = unreal.load_class(None, ATMOSPHERE_CLASS)
    if not atmosphere_class:
        unreal.log_error(f"Failed to load class: {ATMOSPHERE_CLASS}")
        return

    for actor in editor_actor_subsystem.get_all_level_actors():
        if actor and actor.get_class() == atmosphere_class:
            unreal.log(f"Atmosphere actor already exists: {actor.get_name()}")
            actor.call_method("apply_btz_outdoor_visuals")
            return

    spawned = editor_actor_subsystem.spawn_actor_from_class(
        atmosphere_class,
        unreal.Vector(0.0, 0.0, 0.0),
        unreal.Rotator(0.0, 0.0, 0.0),
    )
    if not spawned:
        unreal.log_error("Failed to spawn BTZOutdoorAtmosphere")
        return

    spawned.set_actor_label("BTZ_Outdoor_Atmosphere")
    spawned.tags = [ATMOSPHERE_TAG]
    unreal.log(f"Spawned atmosphere actor: {spawned.get_name()}")


def main() -> None:
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not level_subsystem:
        unreal.log_error("LevelEditorSubsystem unavailable")
        return

    if not unreal.EditorAssetLibrary.does_asset_exist(GYM_MAP):
        unreal.log_warning(f"Gym map not found: {GYM_MAP}")
        return

    if not level_subsystem.load_level(GYM_MAP):
        unreal.log_error(f"Failed to load level: {GYM_MAP}")
        return

    ensure_atmosphere_actor()
    level_subsystem.save_current_level()
    unreal.log("BTZ outdoor atmosphere setup complete.")


if __name__ == "__main__":
    main()
