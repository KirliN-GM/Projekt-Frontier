"""Read back the saved Arsenal level in a *fresh* UnrealEditor-Cmd process.

-run=pythonscript -script=<absolute path to VerifyMap.py> -unattended -nullrhi
This script never creates or saves a level. Any mismatch fails the commandlet.
"""
from collections import defaultdict
from itertools import product
import json
import math
from pathlib import Path

import unreal


LEVEL = "/Game/Maps/RedArsenal"
POSITION_CM = 0.02  # 32-bit instance matrices near the 620 m end of the map
SCALE_EPSILON = 0.00001
ROTATION_EPSILON = 0.00001
OFFSETS = tuple(sorted(product((-1, 0, 1), repeat=3), key=lambda v: sum(map(abs, v))))


def xyz(v):
    return v.x, v.y, v.z


def axes(p, multiplier=1):
    x, y, z = p
    return z * multiplier, x * multiplier, y * multiplier


def near(a, b, tol):
    return all(abs(left - right) <= tol for left, right in zip(a, b, strict=True))


def rotation_matches(q, box):
    # UE Rotator: yaw about Z, positive pitch raises forward, roll is zero.
    pitch = math.radians(box["pitch"]) / 2
    yaw = math.radians(box["yaw"]) / 2
    sp, cp = math.sin(pitch), math.cos(pitch)
    sy, cy = math.sin(yaw), math.cos(yaw)
    expected = sp * sy, -sp * cy, cp * sy, cp * cy
    actual = q.x, q.y, q.z, q.w
    return near(actual, expected, ROTATION_EPSILON) or near(
        actual, tuple(-v for v in expected), ROTATION_EPSILON
    )


def cell(p):
    return tuple(round(axis) for axis in p)


def consume(index, transform, mesh, solid, hidden):
    # Do not assume a stable component order, material grouping or instance ID.
    # A matched entry is removed, so a duplicate cannot mask a missing shape.
    position = xyz(transform.translation)
    scale = xyz(transform.scale3d)
    x, y, z = cell(position)
    for dx, dy, dz in OFFSETS:
        candidates = index.get((x + dx, y + dy, z + dz), ())
        for i, box in enumerate(candidates):
            if not near(position, axes(box["p"], 100), POSITION_CM):
                continue
            if not near(scale, axes(box["s"]), SCALE_EPSILON):
                continue
            if not rotation_matches(transform.rotation, box):
                continue
            expected_mesh = "Cylinder" if box.get("shape") == "cylinder" else "Cube"
            if mesh != expected_mesh or solid != box["solid"] or hidden != (box["kind"] == "hull"):
                raise RuntimeError(
                    f"Expected {box['kind']} {expected_mesh}, solid={box['solid']} at {position}, "
                    f"got {mesh}, solid={solid}, hidden={hidden}"
                )
            candidates.pop(i)
            return
    raise RuntimeError(
        f"Unexpected or duplicate {mesh} at {position}, scale={scale}, rotation={transform.rotation}"
    )


def collision(component):
    mode = component.get_collision_enabled()
    if mode == unreal.CollisionEnabled.NO_COLLISION:
        return False
    if mode not in (unreal.CollisionEnabled.QUERY_AND_PHYSICS, unreal.CollisionEnabled.QUERY_ONLY):
        raise RuntimeError(f"Unexpected collision mode {mode} on {component.get_path_name()}")
    for channel in (unreal.CollisionChannel.ECC_PAWN, unreal.CollisionChannel.ECC_VISIBILITY):
        response = component.get_collision_response_to_channel(channel)
        if response.name not in ("BLOCK", "ECR_BLOCK"):
            raise RuntimeError(f"{component.get_path_name()} fails to block {channel}, got {response}")
    return True


def verify(world, data):
    priorities = {a.get_actor_label(): a.get_component_by_class(unreal.DirectionalLightComponent).get_editor_property('forward_shading_priority')
                  for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.DirectionalLight)}
    if priorities != {'Arsenal_Key': 1, 'Arsenal_Fill': 0}:
        raise RuntimeError(f"Unexpected directional light priorities: {priorities}")
    if data["map"] != 16 or not data["boxes"]:
        raise RuntimeError("Arsenal.json must contain a non-empty map 16")
    index = defaultdict(list)
    for box in data["boxes"]:
        index[cell(axes(box["p"], 100))].append(box)
    starts = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.PlayerStart)
    if len(starts) != 1:
        raise RuntimeError(f"Expected one PlayerStart, found {len(starts)}")
    x, y, z = axes(data["spawn"], 100)
    start = xyz(starts[0].get_actor_location())
    if not near(start, (x, y, z + 100), POSITION_CM):
        raise RuntimeError(f"Unexpected PlayerStart at {start}, expected {(x, y, z + 100)}")

    surfaces = set()
    instances = components = solids = 0
    for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
        for component in actor.get_components_by_class(unreal.InstancedStaticMeshComponent):
            count = component.get_instance_count()
            mesh = component.get_editor_property("static_mesh")
            if mesh is None or count <= 0:
                raise RuntimeError(f"Empty component {component.get_path_name()}")
            name = mesh.get_name()
            if mesh.get_path_name() != f"/Engine/BasicShapes/{name}.{name}":
                raise RuntimeError(f"Unexpected primitive {mesh.get_path_name()}")
            solid = collision(component)
            hidden = component.get_editor_property("hidden_in_game")
            if not hidden:
                material = component.get_material(0)
                if not isinstance(material, unreal.MaterialInstanceConstant):
                    raise RuntimeError(f"Missing surface on {component.get_path_name()}")
                parent = material.get_editor_property("parent")
                if not parent or not parent.get_editor_property("used_with_instanced_static_meshes"):
                    raise RuntimeError(f"Material falls back to grey on instances: {material.get_name()}")
                expected = "M_Signal" if material.get_name().startswith("MI_Light_") else "M_Workshop"
                if parent.get_name() != expected:
                    raise RuntimeError(f"Expected {expected} for {material.get_name()}")
                surfaces.add(material.get_name())
            for i in range(count):
                transform = component.get_instance_transform(i, True)
                if transform is None:
                    raise RuntimeError(f"Unreadable transform {component.get_path_name()}[{i}]")
                consume(index, transform, name, solid, hidden)
            instances += count
            solids += count if solid else 0
            components += 1
    if instances != len(data["boxes"]):
        missing = next(box for values in index.values() for box in values)
        raise RuntimeError(f"Got {instances} of {len(data['boxes'])} instances, missing {missing}")
    return {"map": LEVEL, "components": components, "instances": instances,
            "solids": solids, "surfaces": len(surfaces), "playerStartCm": start}


def main():
    project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
    data = json.loads((project / "Content/FrontierData/Arsenal.json").read_text(encoding="utf-8"))
    filename = project / "Content/Maps/RedArsenal.umap"
    if not filename.is_file():
        raise FileNotFoundError(filename)
    world = unreal.EditorLoadingAndSavingUtils.load_map(filename.as_posix())
    if world is None or world.get_path_name() != LEVEL + ".RedArsenal":
        raise RuntimeError(f"Unable to load saved level {LEVEL}, got {world}")
    result = verify(world, data)
    unreal.log("FRONTIER_MAP_VERIFIED " + json.dumps(result, sort_keys=True))


if __name__ == "__main__":
    main()
