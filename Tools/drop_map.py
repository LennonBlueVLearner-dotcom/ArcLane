"""Editor fixture only. Run through DropTest.ps1 inside a fresh scratch project."""
import unreal as ue
from pathlib import Path

project = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
assert (project / ".arcdrop").is_file()
actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
assert levels.new_level("/Game/Probe")
character = ue.EditorAssetLibrary.load_blueprint_class("/Game/ArcLaneExamples/BP_ArcSightCharacter")
blade = ue.EditorAssetLibrary.load_blueprint_class("/Game/ArcLaneExamples/BP_ArcBlade")
assert character and blade
pawn = actors.spawn_actor_from_class(character, ue.Vector(0,0,88))
weapon = actors.spawn_actor_from_class(blade, ue.Vector(-80,0,88))
assert pawn and weapon
pawn.set_editor_property("auto_possess_player", ue.AutoReceiveInput.PLAYER0)
pawn.get_component_by_class(ue.CharacterMovementComponent).set_editor_property("gravity_scale", 0)
capsule = pawn.get_component_by_class(ue.CapsuleComponent)
assert capsule and levels.save_current_level()
ue.log("ARCDROP_CAPSULE " + capsule.get_path_name())
ue.log("ARCDROP_READY " + weapon.get_path_name())
