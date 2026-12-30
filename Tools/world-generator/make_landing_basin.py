"""Generate /Game/Materials/* (Phase 1 blockout PBR-ish mats) + /Game/Maps/LandingBasin.

Run via: UnrealEditor-Cmd <uproject> -run=pythonscript -script=<this file> -unattended -nullrhi -NoSound
Idempotent-ish: existing assets are reused; level is recreated fresh.
World content itself is spawned at BeginPlay by ALFBlockoutGenerator (seeded, reproducible).

Environment pass (2026-12-30): the first map shipped only a DirectionalLight (3.0 intensity),
a non-capturing SkyLight and fog, so the sky rendered black and shadows crushed to zero.
This script now builds a physically lit environment:
  * SkyAtmosphere            - Rayleigh/Mie scattering sky (no black void above the horizon)
  * SkyLight                 - RealTimeCapture, so sky ambient fills shadowed sides
  * DirectionalLight         - atmosphere sun, soft source angle, longer shadow reach
  * ExponentialHeightFog     - volumetric fog, sky-atmosphere ambient contribution
  * PostProcessVolume        - fixed exposure bias, mild bloom/AO/grade for readability
"""
import unreal

MAT_DIR = "/Game/Materials"
LEVEL_PATH = "/Game/Maps/LandingBasin"


def log(msg):
    unreal.log(f"[LFEnv] {msg}")


def make_material(name, color, roughness=0.9, emissive=None):
    full = f"{MAT_DIR}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(full):
        unreal.log_warning(f"LF_MAT reuse {full}")
        return unreal.load_asset(full)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    mat = tools.create_asset(name, MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    mel = unreal.MaterialEditingLibrary
    c = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -400, -120)
    c.constant = unreal.LinearColor(color[0], color[1], color[2], 1.0)
    mel.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    r = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -400, 60)
    r.set_editor_property("r", roughness)
    mel.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    if emissive is not None:
        e = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -400, 220)
        e.constant = unreal.LinearColor(emissive[0], emissive[1], emissive[2], 1.0)
        mel.connect_material_property(e, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    unreal.log_warning(f"LF_MAT created {full}")
    return mat


def spawn(cls_path, location, rotation=None, label=None):
    cls = unreal.load_object(None, cls_path) if isinstance(cls_path, str) else cls_path
    actor = unreal.EditorLevelLibrary.spawn_actor_from_class(cls, location, rotation or unreal.Rotator(0, 0, 0))
    if label and actor:
        actor.set_actor_label(label)
    return actor


def try_set(obj, name, value):
    """Set an editor property only when this engine version exposes it."""
    try:
        obj.set_editor_property(name, value)
        return True
    except Exception as exc:  # noqa: BLE001 - optional tuning must never abort the map build
        log(f"WARN {name}={value!r} rejected: {exc}")
        return False


def link(src, src_out, dst, dst_in):
    """Connect two material expressions, tolerating pin-name drift between engine versions."""
    mel = unreal.MaterialEditingLibrary
    for out_name, in_name in ((src_out, dst_in), ("", dst_in), (src_out, "")):
        try:
            if mel.connect_material_expressions(src, out_name, dst, in_name):
                return True
        except Exception:  # noqa: BLE001
            continue
    log(f"WARN material link failed {src.get_name()}.{src_out} -> {dst.get_name()}.{dst_in}")
    return False


def make_terrain_material():
    """M_Terrain: tiled regolith (base colour + normal) tinted by the mesh's vertex colour.

    UVs come from the mesh itself (SM_BasinTerrain authors world-planar UVs in 8 m tile
    units), so the graph needs no world-position math: TextureSample(UV0) x VertexColor.
    """
    full = f"{MAT_DIR}/M_Terrain"
    if unreal.EditorAssetLibrary.does_asset_exist(full):
        unreal.EditorAssetLibrary.delete_asset(full)
    tex_bc = unreal.EditorAssetLibrary.load_asset("/Game/Art/Textures/T_Regolith_BC")
    tex_n = unreal.EditorAssetLibrary.load_asset("/Game/Art/Textures/T_Regolith_N")
    if tex_bc is None:
        log("WARN T_Regolith_BC missing; M_Terrain falls back to a flat colour")
        return make_material("M_Terrain", (0.22, 0.20, 0.14), 0.95)

    tools = unreal.AssetToolsHelpers.get_asset_tools()
    mat = tools.create_asset("M_Terrain", MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    mel = unreal.MaterialEditingLibrary

    ts_bc = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -800, -300)
    ts_bc.set_editor_property("texture", tex_bc)
    try_set(ts_bc, "sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)

    # Macro variation: the same regolith tile sampled at 0.115x UV scale (~70 m per tile) and
    # blended 45/55 into the detail sample breaks the 8 m tile repetition at distance (KI-043).
    tc = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -1250, 60)
    mac_scale = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -1250, 190)
    mac_scale.set_editor_property("r", 0.115)
    mac_uv = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -1050, 90)
    link(tc, "", mac_uv, "A")
    link(mac_scale, "", mac_uv, "B")
    ts_macro = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -800, 60)
    ts_macro.set_editor_property("texture", tex_bc)
    try_set(ts_macro, "sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    link(mac_uv, "", ts_macro, "UVs")
    blend = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -600, -160)
    mac_alpha = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -600, 140)
    mac_alpha.set_editor_property("r", 0.45)
    link(ts_bc, "RGB", blend, "A")
    link(ts_macro, "RGB", blend, "B")
    link(mac_alpha, "", blend, "Alpha")

    vc = mel.create_material_expression(mat, unreal.MaterialExpressionVertexColor, -800, 360)
    tint = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -400, -160)
    link(blend, "", tint, "A")
    link(vc, "RGB", tint, "B")
    mel.connect_material_property(tint, "", unreal.MaterialProperty.MP_BASE_COLOR)

    if tex_n is not None:
        ts_n = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -800, 220)
        ts_n.set_editor_property("texture", tex_n)
        try_set(ts_n, "sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        mel.connect_material_property(ts_n, "RGB", unreal.MaterialProperty.MP_NORMAL)

    rough = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -520, 400)
    rough.set_editor_property("r", 0.92)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    spec = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -520, 470)
    spec.set_editor_property("r", 0.30)
    mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)

    ok = mel.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    log(f"M_Terrain material built (recompile={ok}, normal={'yes' if tex_n else 'no'})")
    return mat


def spawn_terrain():
    """Place the authored SM_BasinTerrain heightfield at the origin with M_Terrain on slot 0."""
    mesh = unreal.EditorAssetLibrary.load_asset("/Game/Art/Meshes/SM_BasinTerrain")
    if mesh is None:
        log("WARN SM_BasinTerrain missing: no terrain placed (the flat ground slab still spawns)")
        return None
    actor = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, 0),
                                                             unreal.Rotator(0, 0, 0))
    if actor is None:
        log("WARN SM_BasinTerrain actor spawn failed")
        return None
    actor.set_actor_label("LF_Terrain")
    try:
        smc = actor.static_mesh_component
        smc.set_mobility(unreal.ComponentMobility.STATIC)
        smc.set_static_mesh(mesh)
        mat = unreal.EditorAssetLibrary.load_asset(f"{MAT_DIR}/M_Terrain")
        if mat:
            smc.set_material(0, mat)
    except Exception as exc:  # noqa: BLE001
        log(f"WARN terrain component setup: {exc}")
    log("Terrain actor placed at origin (SM_BasinTerrain, M_Terrain)")
    return actor


def component_of(actor, cls):
    try:
        return actor.get_component_by_class(cls)
    except Exception:  # noqa: BLE001
        return None


def build_environment():
    """Sky, physical sun, captured skylight, volumetric fog and a colour-grade volume."""
    # --- Sky atmosphere + sun -------------------------------------------------
    sa = spawn(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0), label="LF_SkyAtmosphere")
    log(f"SkyAtmosphere spawned={bool(sa)}")
    if sa:
        sac = component_of(sa, unreal.SkyAtmosphereComponent)
        # A slightly dusty, desert-world ground albedo (default is neutral 0.17 grey).
        if sac:
            try_set(sac, "ground_albedo", unreal.Color(r=128, g=116, b=96, a=255))

    sun = spawn(unreal.DirectionalLight, unreal.Vector(0, 0, 800),
                unreal.Rotator(pitch=-48.0, yaw=35.0, roll=0.0), "LF_Sun")
    if sun:
        lc = sun.light_component
        lc.set_mobility(unreal.ComponentMobility.MOVABLE)
        lc.set_intensity(9.5)
        try_set(lc, "atmosphere_sun_light", True)
        try_set(lc, "atmosphere_sun_light_index", 0)
        try_set(lc, "light_source_angle", 1.1)             # soft penumbra instead of razor edges
        try_set(lc, "dynamic_shadow_distance_movable_light", 60000.0)
        try_set(lc, "volumetric_scattering_intensity", 1.6)
        try_set(lc, "use_temperature", False)
        try_set(lc, "light_color", unreal.Color(r=255, g=244, b=230, a=255))
        log("Sun configured (movable, 8.0, atmosphere sun, soft source)")

    # --- Sky light: real-time capture so shadowed sides pick up sky ambience ---
    sky = spawn(unreal.SkyLight, unreal.Vector(0, 0, 500), label="LF_SkyLight")
    if sky:
        slc = sky.light_component
        slc.set_mobility(unreal.ComponentMobility.MOVABLE)
        slc.set_intensity(1.05)
        try_set(slc, "real_time_capture", True)
        try_set(slc, "cast_shadows", True)
        try_set(slc, "sky_distance_threshold", 300000.0)
        try_set(slc, "lower_hemisphere_is_black", True)
        log("SkyLight configured (movable, RealTimeCapture)")

    # --- Fog: volumetric, sky-atmosphere ambient contribution ------------------
    fog = spawn(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 0), label="LF_Fog")
    if fog:
        fc = component_of(fog, unreal.ExponentialHeightFogComponent)
        if fc is None:
            fc = getattr(fog, "component", None)
        if fc:
            try_set(fc, "fog_density", 0.030)
            try_set(fc, "fog_height_falloff", 0.22)
            try_set(fc, "fog_max_opacity", 0.90)
            try_set(fc, "start_distance", 600.0)
            try_set(fc, "enable_volumetric_fog", True)
            try_set(fc, "volumetric_fog_scattering_distribution", 0.35)
            try_set(fc, "volumetric_fog_distance", 12000.0)
            try_set(fc, "volumetric_fog_extinction_scale", 1.0)
            try_set(fc, "directional_inscattering_exponent", 6.0)
            try_set(fc, "directional_inscattering_start_distance", 6000.0)
            log("Fog configured (volumetric, 0.018, falloff 0.22)")
        else:
            log("WARN fog component not resolvable")

    # --- Post process: readable exposure + mild grade --------------------------
    pp = spawn(unreal.PostProcessVolume, unreal.Vector(0, 0, 0), label="LF_PostProcess")
    if pp:
        try_set(pp, "unbound", True)
        try_set(pp, "priority", 1.0)
        try_set(pp, "blend_weight", 1.0)
        s = pp.get_editor_property("settings")

        def ov(name, value):
            try:
                s.set_editor_property("override_" + name, True)
                s.set_editor_property(name, value)
            except Exception as exc:  # noqa: BLE001
                log(f"WARN pp {name}: {exc}")

        ov("auto_exposure_bias", 0.12)
        ov("bloom_intensity", 0.22)
        ov("ambient_occlusion_intensity", 0.65)
        ov("ambient_occlusion_radius", 220.0)
        ov("vignette_intensity", 0.28)
        ov("color_saturation", unreal.Vector4(1.06, 1.06, 1.06, 1.0))
        ov("color_contrast", unreal.Vector4(1.04, 1.04, 1.04, 1.0))
        try_set(pp, "settings", s)
        log("PostProcessVolume configured (unbound, exposure bias +0.35, bloom 0.45, AO 0.65)")


def main():
    # Emissive world materials are recreated each run so tuned emission values take effect
    # (make_material reuses an existing asset otherwise). KI-045: crystals blew out to white.
    crystal_path = f"{MAT_DIR}/M_Crystal"
    if unreal.EditorAssetLibrary.does_asset_exist(crystal_path):
        unreal.EditorAssetLibrary.delete_asset(crystal_path)
    make_material("M_Ground", (0.16, 0.22, 0.10), 0.95)
    make_material("M_Rock", (0.32, 0.33, 0.35), 0.9)
    make_material("M_Trunk", (0.30, 0.19, 0.10), 0.9)
    make_material("M_Canopy", (0.10, 0.30, 0.12), 0.9)
    make_material("M_Crystal", (0.03, 0.38, 0.48), 0.35, emissive=(0.03, 0.42, 0.55))
    make_material("M_Grazer", (0.45, 0.38, 0.25), 0.95)
    make_material("M_Predator", (0.42, 0.12, 0.08), 0.85)

    if unreal.EditorAssetLibrary.does_asset_exist(LEVEL_PATH):
        unreal.EditorAssetLibrary.delete_asset(LEVEL_PATH)
    ok = unreal.EditorLevelLibrary.new_level(LEVEL_PATH)
    unreal.log_warning(f"LF_LEVEL new_level={ok} path={LEVEL_PATH}")

    build_environment()
    make_terrain_material()
    spawn_terrain()

    spawn("/Script/LFWorld.LFBlockoutGenerator", unreal.Vector(0, 0, 0), label="LF_BlockoutGenerator")
    spawn("/Script/LFWorld.LFDayCycle", unreal.Vector(0, 0, 0), label="LF_DayCycle")
    spawn(unreal.PlayerStart, unreal.Vector(0, 0, 250),
          unreal.Rotator(pitch=0.0, yaw=35.0, roll=0.0), "LF_PlayerStart")

    saved = unreal.EditorLevelLibrary.save_current_level()
    unreal.log_warning(f"LF_LEVEL_OK saved={saved} path={LEVEL_PATH}")


main()
