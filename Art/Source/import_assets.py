"""Import the generated FBX + texture set into the Unreal project.

Run headless:
    UnrealEditor-Cmd.exe "<repo>/Game/LivingFrontier.uproject" -run=pythonscript \
        -script="<repo>/Art/Source/import_assets.py" -unattended -nop4 -nosplash -nullrhi

This is the second half of the art pipeline: Art/Source/generate_assets.py authors the
meshes in Blender, Art/Source/generate_textures.py synthesises the tiling surface textures,
and this script imports them as engine content. Re-running is safe: existing assets are
replaced so the pipeline stays reproducible from source.
"""

import os
import unreal

# Repo-relative source folder, resolved from this script's own location.
SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
FBX_DIR = os.path.join(SCRIPT_DIR, "fbx")
TEX_DIR = os.path.join(SCRIPT_DIR, "textures")
DEST_PATH = "/Game/Art/Meshes"
TEX_DEST = "/Game/Art/Textures"

ASSETS = [
    "SM_Explorer",
    "SM_Grazer",
    "SM_Predator",
    "SM_FerriteCluster",
    "SM_Rock",
    "SM_RockOutcrop",
    "SM_CliffWall",
    "SM_ShoreRocks",
    "SM_AlienTree",
    "SM_SpireTree",
    "SM_Shrub",
    "SM_GrassTuft",
    "SM_BioFlora",
    "SM_FallenLog",
    "SM_HangingVineArch",
    "SM_Workbench",
    "SM_VendorTerminal",
    "SM_HabitatPod",
    "SM_AetherBeacon",
    "SM_HeroCrystalSpire",
    "SM_AlienRuinArch",
    "SM_BasinTerrain",
    "SM_DistantMountains",
    "SM_StarDome",
    "SM_RuinPillar",
    "SM_Monolith",
    "SM_DustMote",
    "SM_WaterPlane",
    "SM_RainStreak",
    "SM_AlienTreeB",
    "SM_FernTree",
    "SM_FallenBranch",
]

# (asset name, is normal map)
TEXTURES = [
    ("T_Regolith_BC", False),
    ("T_Regolith_N", True),
    ("T_Regolith_M", False),
    ("T_Rock_BC", False),
    ("T_Rock_N", True),
    ("T_Rock_M", False),
    ("T_Moss_BC", False),
    ("T_Moss_N", True),
    ("T_Moss_M", False),
    ("T_DampSoil_BC", False),
    ("T_DampSoil_N", True),
    ("T_DampSoil_M", False),
    ("T_Bark_BC", False),
    ("T_Bark_N", True),
    ("T_Bark_M", False),
    ("T_Crystal_BC", False),
    ("T_Crystal_N", True),
    ("T_Crystal_M", False),
    ("T_Leaf_CL", False),
    ("T_Frond_CL", False),
    ("T_Grass_CL", False),
    ("T_Water_N", True),
    ("T_Stars", False),
    ("T_Suit_BC", False),
    ("T_Suit_N", True),
    ("T_Suit_M", False),
    ("T_Metal_BC", False),
    ("T_Metal_N", True),
    ("T_Metal_M", False),
    ("T_Chitin_BC", False),
    ("T_Chitin_N", True),
    ("T_Chitin_M", False),
    ("T_Dust", False),
    ("T_Rain", False),
]

# The terrain is a heightfield driven by complex collision; every other mesh keeps the
# simple box collider (KI-024: FBX convex collision comes out 100x oversized).
COMPLEX_COLLISION_ASSETS = {"SM_BasinTerrain"}

# Meshes that must have NO collision at all (KI-052): sky/particle/distant-mountain/ground-cover meshes.
NO_COLLISION_ASSETS = {"SM_StarDome", "SM_DustMote", "SM_DistantMountains", "SM_GrassTuft", "SM_BioFlora", "SM_WaterPlane", "SM_RainStreak", "SM_HangingVineArch", "SM_ShoreRocks"}

# Normal-map compression for the newer normal/alpha maps that need explicit tuning.
NORMAL_TEXTURES = {n for n, is_normal in TEXTURES if is_normal}


def log(msg):
    unreal.log(f"[LFImport] {msg}")


def set_if_present(obj, attr, value):
    """Assign an optional engine property only when this engine version has it.

    Import-data field names drift between Unreal releases (5.7 already dropped
    `generate_lightmap_uvs`), and an unguarded AttributeError aborts the whole
    commandlet before a single asset is imported. Optional tuning must never be fatal.
    """
    if hasattr(obj, attr):
        try:
            setattr(obj, attr, value)
            return True
        except Exception as exc:  # noqa: BLE001 - engine type mismatch, not a logic bug
            log(f"WARN could not set {attr}={value}: {exc}")
    return False


def try_editor_set(obj, name, value):
    """Set an editor property on a UObject, logging rather than failing the import."""
    try:
        obj.set_editor_property(name, value)
        return True
    except Exception as exc:  # noqa: BLE001 - optional tuning
        log(f"WARN could not set editor property {name}={value!r}: {exc}")
        return False


def import_one(name):
    src = os.path.join(FBX_DIR, name + ".fbx")
    if not os.path.exists(src):
        log(f"ERROR missing source {src}")
        return None

    task = unreal.AssetImportTask()
    task.filename = src
    task.destination_path = DEST_PATH
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = True

    options = unreal.FbxImportUI()
    options.import_mesh = True
    options.import_textures = False
    options.import_materials = True
    options.import_as_skeletal = False          # static meshes; creatures are posed, not skinned yet
    task.options = options

    # Every field below is optional tuning; a renamed one must degrade to the engine
    # default rather than kill the import.
    data = options.static_mesh_import_data
    set_if_present(data, "combine_meshes", True)
    set_if_present(data, "generate_lightmap_uvs", name not in COMPLEX_COLLISION_ASSETS)
    set_if_present(data, "auto_generate_collision", name not in COMPLEX_COLLISION_ASSETS)
    set_if_present(data, "vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
    # Blender exports metres; the FBX already carries a 100x scale, so no extra conversion.
    set_if_present(data, "import_uniform_scale", 1.0)

    try:
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    except Exception as exc:  # noqa: BLE001 - surface the engine's message verbatim
        log(f"ERROR importing {name}: {exc}")
        return None

    imported = task.imported_object_paths
    if not imported:
        log(f"ERROR {name} produced no object")
        return None
    log(f"IMPORTED {name} -> {imported[0]}")
    return imported[0]


def import_texture(name, is_normal):
    src = os.path.join(TEX_DIR, name + ".png")
    if not os.path.exists(src):
        log(f"ERROR missing texture source {src}")
        return None

    task = unreal.AssetImportTask()
    task.filename = src
    task.destination_path = TEX_DEST
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = True

    try:
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    except Exception as exc:  # noqa: BLE001
        log(f"ERROR importing texture {name}: {exc}")
        return None

    tex = unreal.EditorAssetLibrary.load_asset(f"{TEX_DEST}/{name}")
    if tex is None:
        log(f"ERROR texture {name} did not load after import")
        return None
    if is_normal:
        try_editor_set(tex, "compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        try_editor_set(tex, "srgb", False)
        try_editor_set(tex, "lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP)
    elif name.endswith("_M"):
        # Packed PBR mask map (R=AO, G=roughness, B=height): linear data, masks compression.
        try_editor_set(tex, "compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        try_editor_set(tex, "srgb", False)
        try_editor_set(tex, "lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
    else:
        try_editor_set(tex, "compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
        try_editor_set(tex, "srgb", True)
        try_editor_set(tex, "lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
    unreal.EditorAssetLibrary.save_loaded_asset(tex)
    log(f"IMPORTED texture {name} (normal={is_normal})")
    return tex


def configure_terrain_collision(mesh, name):
    """Terrain: complex-as-simple triangle collision with CPU access (cooked builds need it)."""
    lib = unreal.EditorStaticMeshLibrary
    lib.remove_collisions(mesh)
    try:
        mesh.set_editor_property("allow_cpu_access", True)
    except Exception as exc:  # noqa: BLE001
        log(f"WARN {name} allow_cpu_access: {exc}")
    ok = False
    try:
        body = mesh.get_editor_property("body_setup")
        if body is not None:
            body.set_editor_property("collision_trace_flag",
                                     unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
            ok = True
    except Exception as exc:  # noqa: BLE001
        log(f"WARN {name} body_setup trace flag: {exc}")
    if not ok:
        # Fallback path on engine versions that expose the helper on the library.
        try:
            lib.set_collision_complexity(mesh, unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
            ok = True
        except Exception as exc:  # noqa: BLE001
            log(f"WARN {name} set_collision_complexity: {exc}")
    log(f"collision set to COMPLEX_AS_SIMPLE for {name} (ok={ok}, "
        f"simple={lib.get_simple_collision_count(mesh)})")


def main():
    if not os.path.isdir(FBX_DIR):
        log(f"ERROR no FBX folder at {FBX_DIR}")
        return 1

    if not unreal.EditorAssetLibrary.does_directory_exist(DEST_PATH):
        unreal.EditorAssetLibrary.make_directory(DEST_PATH)
    if os.path.isdir(TEX_DIR) and not unreal.EditorAssetLibrary.does_directory_exist(TEX_DEST):
        unreal.EditorAssetLibrary.make_directory(TEX_DEST)

    ok, failed = [], []
    # Re-import from a clean destination. AssetImportTask's replace_existing path keeps the old
    # material slot references on an existing mesh instead of re-importing the FBX materials:
    # deleting only the generated M_* assets left every older mesh's slot as None (trees/rocks
    # rendered default grey) while the brand-new SM_VendorTerminal got its materials. Dropping
    # the whole mesh directory and letting the importer rebuild meshes + material instances
    # avoids that (the map is rebuilt right after and references the same asset paths).
    if unreal.EditorAssetLibrary.does_directory_exist(DEST_PATH):
        deleted = unreal.EditorAssetLibrary.delete_directory(DEST_PATH)
        log(f"cleared destination {DEST_PATH} (delete_directory={deleted})")
    unreal.EditorAssetLibrary.make_directory(DEST_PATH)
    for name in ASSETS:
        path = import_one(name)
        (ok if path else failed).append(name)

    # KI-024: the FBX auto-generated convex collision for these meshes comes out 100x too
    # large (render mesh correct, collision hull scaled by the FBX unit factor). A tree's
    # hull spanned ~+-10,000 cm, so trees/rocks became giant invisible blockers and the
    # engine's collision-adjust spawn sent joining clients to Z~96,900. Rebuild simple
    # collision as a box at the mesh's true render bounds. Keep in sync with
    # Art/Source/fix_collision.py.
    lib = unreal.EditorStaticMeshLibrary
    for name in ok:
        full = f"{DEST_PATH}/{name}.{name}"
        mesh = unreal.EditorAssetLibrary.load_asset(full)
        if mesh is None:
            log(f"WARN collision rebuild skipped, asset did not load: {full}")
            continue
        if name in COMPLEX_COLLISION_ASSETS:
            configure_terrain_collision(mesh, name)
            continue
        lib.remove_collisions(mesh)
        if name in NO_COLLISION_ASSETS:
            log(f"collision left EMPTY for {name} (sky/particle mesh, KI-052)")
            continue
        lib.add_simple_collisions(mesh, unreal.ScriptingCollisionShapeType.BOX)
        log(f"collision rebuilt as BOX for {name} (simple={lib.get_simple_collision_count(mesh)})")

    tex_ok = 0
    if os.path.isdir(TEX_DIR):
        for name, is_normal in TEXTURES:
            if import_texture(name, is_normal):
                tex_ok += 1

    # Persist so the assets survive the headless session.
    unreal.EditorAssetLibrary.save_directory(DEST_PATH, only_if_is_dirty=False, recursive=True)
    if os.path.isdir(TEX_DIR):
        unreal.EditorAssetLibrary.save_directory(TEX_DEST, only_if_is_dirty=False, recursive=True)

    log(f"SUMMARY: {len(ok)} meshes imported, {len(failed)} failed, {tex_ok}/{len(TEXTURES)} textures")
    if failed:
        log("FAILED: " + ", ".join(failed))
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
