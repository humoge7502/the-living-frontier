"""Generate /Game/Materials/* + /Game/Maps/LandingBasin.

Run via: UnrealEditor-Cmd <uproject> -run=pythonscript -script=<this file> -unattended -nullrhi -NoSound
"""
import math
import os
import shutil

import unreal

MAT_DIR = "/Game/Materials"
LEVEL_PATH = "/Game/Maps/LandingBasin"

# ---------------------------------------------------------------- pond geometry
# Single source of truth for the pond. Elevation/scale below are the authored
# values; XY is resolved at build time from the spawned LF_Pond actor so that
# moving the pond (or this constant) can never leave the terrain wet band, the
# shore-boulder ring, the pond flora ring or the bio-glow light behind.
POND_XY = (4500.0, 7800.0)
POND_Z = -14.0
# SM_WaterPlane wobbles: R = 28 m * (1 + 0.12 sin(3a+0.4) + 0.07 cos(5a-0.9)),
# so the outline reaches ~33.3 m at some bearings. Anything placed near the pond
# must clear POND_SHORE_GUARD_CM outside that.
POND_R_MAX_CM = 3330.0
POND_SHORE_GUARD_CM = 900.0
POND_SHORE_RING_CM = 2480.0
POND_BIOGLOW_Z = 240.0

# Resolved from the spawned LF_Pond actor (set by spawn_water_plane).
_POND_ORIGIN = [None, None]

# Diagnostics for the strict link() helper.
_LINK_STATS = {"ok": 0, "direct": 0, "optional_fallback": 0, "failed": 0}
_LINK_FAILURES = []


def _backup_paths():
    content = unreal.Paths.project_content_dir()
    saved = unreal.Paths.project_saved_dir()
    return (os.path.join(content, "Maps", "LandingBasin.umap"),
            os.path.join(saved, "LandingBasin_map.bak"))


def _backup_map():
    map_disk, backup = _backup_paths()
    if os.path.exists(map_disk):
        shutil.copyfile(map_disk, backup)


def _restore_map():
    map_disk, backup = _backup_paths()
    if os.path.exists(backup):
        shutil.copyfile(backup, map_disk)
        return True
    return False


def log(msg):
    unreal.log(f"[LFEnv] {msg}")


def make_material(name, color, roughness=0.9, emissive=None):
    full = f"{MAT_DIR}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(full):
        unreal.log_warning(f"LF_MAT reuse {full}")
        return unreal.load_asset(full)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    mat = tools.create_asset(name, MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    try_set(mat, "used_with_instanced_static_meshes", True)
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
    try:
        obj.set_editor_property(name, value)
        return True
    except Exception as exc:  # noqa: BLE001
        log(f"WARN {name}={value!r} rejected: {exc}")
        return False


def opt(src, src_out, dst, dst_in):
    """Link a pin pair that is genuinely optional (alternate engine pin spelling).

    Nothing else may fall back: a normal link() must use the exact pin names.
    """
    if link(src, src_out, dst, dst_in, optional=True):
        return True
    return False


def _try_connect(src, src_out, dst, dst_in):
    """Connect one exact pin pair. Returns True on success, None on exception."""
    try:
        if unreal.MaterialEditingLibrary.connect_material_expressions(src, src_out, dst, dst_in):
            return True
    except Exception:  # noqa: BLE001
        return None
    return False


def link(src, src_out, dst, dst_in, optional=False):
    """Connect an EXACT (out, in) pin pair.

    A mismatch is a bug: silently trying other pin names hid mis-wired materials,
    because connect_material_expressions() returns False for an unknown pin and the
    old 4-way fallback then connected a different pin without saying so.

    `optional=True` is the only escape hatch (see opt()) and it logs every hit so the
    fallback count stays visible in the build log.
    """
    if _try_connect(src, src_out, dst, dst_in):
        _LINK_STATS["ok"] += 1
        _LINK_STATS["direct"] += 1
        return True
    if optional:
        for out_name, in_name in (("", dst_in), (src_out, ""), ("", "")):
            if (out_name, in_name) == (src_out, dst_in):
                continue
            if _try_connect(src, out_name, dst, in_name):
                _LINK_STATS["optional_fallback"] += 1
                log(f"OPTIONAL link fallback {src.get_name()}.{src_out!r} -> "
                    f"{dst.get_name()}.{dst_in!r} used ({out_name!r} -> {in_name!r})")
                return True
    _LINK_STATS["failed"] += 1
    _LINK_FAILURES.append(f"{src.get_name()}.{src_out} -> {dst.get_name()}.{dst_in}")
    log(f"ERROR material link failed {src.get_name()}.{src_out!r} -> "
        f"{dst.get_name()}.{dst_in!r} (exact pin connect rejected)")
    return False


def _recreate_asset(full_path):
    if unreal.EditorAssetLibrary.does_asset_exist(full_path):
        unreal.EditorAssetLibrary.delete_asset(full_path)


def make_terrain_material():
    """M_Terrain: 4-layer splat material (Regolith + Rock[R] + Moss[G] + DampSoil[B]) * Macro[A].

    Each layer uses dual-scale detail + macro blending (0.11x) to eliminate tiling,
    full normal-map blending, and per-layer roughness (damp soil = 0.52 wet sheen,
    moss = 0.80, rock = 0.84, dry regolith = 0.91).
    """
    full = f"{MAT_DIR}/M_Terrain"
    _recreate_asset(full)
    tex_bc = unreal.EditorAssetLibrary.load_asset("/Game/Art/Textures/T_Regolith_BC")
    tex_n = unreal.EditorAssetLibrary.load_asset("/Game/Art/Textures/T_Regolith_N")
    tex_rock_bc = unreal.EditorAssetLibrary.load_asset("/Game/Art/Textures/T_Rock_BC")
    tex_rock_n = unreal.EditorAssetLibrary.load_asset("/Game/Art/Textures/T_Rock_N")
    tex_moss_bc = unreal.EditorAssetLibrary.load_asset("/Game/Art/Textures/T_Moss_BC")
    tex_moss_n = unreal.EditorAssetLibrary.load_asset("/Game/Art/Textures/T_Moss_N")
    tex_damp_bc = unreal.EditorAssetLibrary.load_asset("/Game/Art/Textures/T_DampSoil_BC")
    tex_damp_n = unreal.EditorAssetLibrary.load_asset("/Game/Art/Textures/T_DampSoil_N")
    # Packed mask maps (R=AO, G=roughness, B=height) derived from the same height fields as the normals.
    tex_reg_m = unreal.EditorAssetLibrary.load_asset("/Game/Art/Textures/T_Regolith_M")
    tex_rock_m = unreal.EditorAssetLibrary.load_asset("/Game/Art/Textures/T_Rock_M")
    tex_moss_m = unreal.EditorAssetLibrary.load_asset("/Game/Art/Textures/T_Moss_M")
    tex_damp_m = unreal.EditorAssetLibrary.load_asset("/Game/Art/Textures/T_DampSoil_M")
    if tex_bc is None:
        log("WARN T_Regolith_BC missing; M_Terrain falls back to flat colour")
        return make_material("M_Terrain", (0.22, 0.20, 0.14), 0.92)

    tools = unreal.AssetToolsHelpers.get_asset_tools()
    mat = tools.create_asset("M_Terrain", MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    try_set(mat, "used_with_instanced_static_meshes", True)
    mel = unreal.MaterialEditingLibrary

    # World-aligned UVs (1 tiling unit = 10 m) instead of mesh UVs: eliminates the
    # stretched / seam-lined planar projection on the 960 m heightfield.
    wp = mel.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1750, 60)
    wp_mask = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -1560, 60)
    try_set(wp_mask, "r", True)
    try_set(wp_mask, "g", True)
    try_set(wp_mask, "b", False)
    try_set(wp_mask, "a", False)
    link(wp, "", wp_mask, "")
    wp_scale = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -1560, 200)
    wp_scale.set_editor_property("r", 0.0014)  # ~7.1 m detail tile (was 2.5 m: visible 2.5 m repeat)
    tc = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -1380, 90)
    link(wp_mask, "", tc, "A")
    link(wp_scale, "", tc, "B")

    mac_scale = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -1400, 290)
    mac_scale.set_editor_property("r", 0.075)  # ~95 m macro tile breaks the detail repeat
    mac_uv = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -1200, 190)
    link(tc, "", mac_uv, "A")
    link(mac_scale, "", mac_uv, "B")
    mac_alpha = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -800, 240)
    mac_alpha.set_editor_property("r", 0.55)

    # Subtle cool-violet macro hue variation (breaks large uniform ochre expanses).
    # Cycle 10: stronger cool-violet desaturation on large flat expanses (target cool -8,
    # sat 0.14 violet-grey aerial ground; cycle 9 regolith measured warm +20..+25, sat 0.27-0.31).
    cool_tint = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -960, 1600)
    cool_tint.constant = unreal.LinearColor(0.80, 0.80, 0.94, 1.0)

    # Apply the cool-tint modulation ONCE to the final blended rgb.
    hue_blend = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -800, 1520)
    hue_blend.set_editor_property("r", 0.40)

    def tex_pair(tex_base, tex_norm, y_offset, tex_mask=None):
        ts_base = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -960, y_offset)
        ts_base.set_editor_property("texture", tex_base)
        try_set(ts_base, "sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
        link(tc, "", ts_base, "UVs")
        ts_macro = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -960, y_offset + 220)
        ts_macro.set_editor_property("texture", tex_base)
        try_set(ts_macro, "sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
        link(mac_uv, "", ts_macro, "UVs")
        blend = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -700, y_offset + 120)
        link(ts_base, "RGB", blend, "A")
        link(ts_macro, "RGB", blend, "B")
        link(mac_alpha, "", blend, "Alpha")
        # AO + roughness + height from the packed mask (R=AO, G=roughness, B=height).
        # Mask channels are blended scalar-wise (single-channel pins on the TextureSamples,
        # then LinearInterpolate) because ComponentMask Input pins are unreliable from Python.
        chans = {}
        if tex_mask is not None:
            tm = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -960, y_offset + 880)
            tm.set_editor_property("texture", tex_mask)
            try_set(tm, "sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
            link(tc, "", tm, "UVs")
            tm_macro = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -960, y_offset + 1100)
            tm_macro.set_editor_property("texture", tex_mask)
            try_set(tm_macro, "sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
            link(mac_uv, "", tm_macro, "UVs")
            for ch, yc in (("R", 0), ("G", 60), ("B", 120)):
                mix_ch = mel.create_material_expression(
                    mat, unreal.MaterialExpressionLinearInterpolate, -700, y_offset + 1000 + yc)
                link(tm, ch, mix_ch, "A")
                link(tm_macro, ch, mix_ch, "B")
                link(mac_alpha, "", mix_ch, "Alpha")
                chans[ch] = mix_ch
        out_n = None
        if tex_norm is not None:
            ts_n = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -960, y_offset + 440)
            ts_n.set_editor_property("texture", tex_norm)
            try_set(ts_n, "sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
            link(tc, "", ts_n, "UVs")
            # Second lower-frequency sample blended 50/50 at the texture-sample output.
            tc2 = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -1120, y_offset + 640)
            tc2_scale = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -1300, y_offset + 640)
            tc2_scale.set_editor_property("r", 0.12)
            link(tc, "", tc2, "A")
            link(tc2_scale, "", tc2, "B")
            ts_n2 = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -960, y_offset + 660)
            ts_n2.set_editor_property("texture", tex_norm)
            try_set(ts_n2, "sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
            link(tc2, "", ts_n2, "UVs")
            n_mix = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -760, y_offset + 560)
            n_half = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -900, y_offset + 600)
            n_half.set_editor_property("r", 0.30)
            link(ts_n, "RGB", n_mix, "A")
            link(ts_n2, "RGB", n_mix, "B")
            link(n_half, "", n_mix, "Alpha")
            out_n = n_mix
        return blend, out_n, chans

    reg_rgb, reg_n, reg_m = tex_pair(tex_bc, tex_n, -400, tex_reg_m)
    rock_rgb, rock_n, rock_m = tex_pair(tex_rock_bc, tex_rock_n, 400, tex_rock_m) if tex_rock_bc else (reg_rgb, reg_n, reg_m)
    moss_rgb, moss_n, moss_m = tex_pair(tex_moss_bc, tex_moss_n, 1200, tex_moss_m) if tex_moss_bc else (reg_rgb, reg_n, reg_m)
    damp_rgb, damp_n, damp_m = tex_pair(tex_damp_bc, tex_damp_n, 2000, tex_damp_m) if tex_damp_bc else (reg_rgb, reg_n, reg_m)

    # Height-based rock blending: modulate the rock splat with the rock layer's own height (B)
    # so strata ledges poke through regolith instead of fading linearly (vc.R + height).
    vc = mel.create_material_expression(mat, unreal.MaterialExpressionVertexColor, -700, -100)
    rock_h_mask = vc
    if rock_m:
        # rock_m["B"] is the blended rock-layer height (0..1). Bias the rock splat upward
        # so strata crests poke through regolith instead of a linear vertex-only fade.
        rh_mul2 = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -420, 90)
        rh_c = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -560, 220)
        rh_c.set_editor_property("r", 0.35)
        link(rock_m["B"], "", rh_mul2, "A")
        link(rh_c, "", rh_mul2, "B")
        rh_add = mel.create_material_expression(mat, unreal.MaterialExpressionAdd, -300, 60)
        link(vc, "R", rh_add, "A")
        link(rh_mul2, "", rh_add, "B")
        rh_sat = mel.create_material_expression(mat, unreal.MaterialExpressionSaturate, -160, 60)
        link(rh_add, "", rh_sat, "")
        rock_h_mask = rh_sat

    # Layer 1: Regolith -> Rock via vc.R (+ rock height mask)
    l1_rgb = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -420, 0)
    link(reg_rgb, "", l1_rgb, "A")
    link(rock_rgb, "", l1_rgb, "B")
    if rock_m is not None:
        link(rock_h_mask, "", l1_rgb, "Alpha")
    else:
        link(vc, "R", l1_rgb, "Alpha")

    # Layer 2: -> Moss via vc.G (sharpened alpha to avoid muddy green-brown transitions)
    g_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -560, -260)
    g_add = mel.create_material_expression(mat, unreal.MaterialExpressionAdd, -440, -260)
    g_mask = mel.create_material_expression(mat, unreal.MaterialExpressionSaturate, -320, -260)
    g_scale = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -700, -220)
    g_scale.set_editor_property("r", 1.35)
    g_bias = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -700, -320)
    g_bias.set_editor_property("r", -0.18)
    link(vc, "G", g_mul, "A")
    link(g_scale, "", g_mul, "B")
    link(g_mul, "", g_add, "A")
    link(g_bias, "", g_add, "B")
    link(g_add, "", g_mask, "")
    l2_rgb = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -240, 0)
    link(l1_rgb, "", l2_rgb, "A")
    link(moss_rgb, "", l2_rgb, "B")
    link(g_mask, "", l2_rgb, "Alpha")

    # Layer 3: -> DampSoil via vc.B (+ damp height bias, connected after normal chain below)
    l3_rgb = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -60, 0)
    link(l2_rgb, "", l3_rgb, "A")
    link(damp_rgb, "", l3_rgb, "B")
    link(vc, "B", l3_rgb, "Alpha")
    damp_mask = vc
    if damp_m:
        dh = damp_m["B"]
        dh_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -420, -600)
        link(dh, "", dh_mul, "A")
        dh_c = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -560, -520)
        dh_c.set_editor_property("r", 0.40)
        link(dh_c, "", dh_mul, "B")
        dh_add = mel.create_material_expression(mat, unreal.MaterialExpressionAdd, -300, -640)
        link(vc, "B", dh_add, "A")
        link(dh_mul, "", dh_add, "B")
        dh_sat = mel.create_material_expression(mat, unreal.MaterialExpressionSaturate, -180, -640)
        link(dh_add, "", dh_sat, "")
        damp_mask = dh_sat
        mel.connect_material_expressions(damp_mask, "", l3_rgb, "Alpha")

    # Pond-rim wetness: a radial world-space wet band around the pond centre.
    # Darkens terrain albedo and drops roughness toward 0.35 near the water's edge,
    # tapering out over ~14 m (squared-distance compare in cm^2, all XY, Z ignored).
    # The centre is NOT a literal: spawn_water_plane() has already spawned LF_Pond and
    # recorded its actor location in _POND_ORIGIN, so moving the pond moves the wet band.
    pond_cx, pond_cy = _pond_origin()
    log(f"Terrain wet mask centre derived from LF_Pond: ({pond_cx:.1f}, {pond_cy:.1f})")
    wet_cx = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -1700, -900)
    wet_cx.set_editor_property("r", pond_cx)
    wet_cy = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -1700, -840)
    wet_cy.set_editor_property("r", pond_cy)
    wp_full = mel.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -1900, -1000)
    wx = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -1700, -1000)
    try_set(wx, "r", True)
    try_set(wx, "g", False)
    try_set(wx, "b", False)
    try_set(wx, "a", False)
    link(wp_full, "", wx, "")
    wy = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -1700, -860)
    try_set(wy, "r", False)
    try_set(wy, "g", True)
    try_set(wy, "b", False)
    try_set(wy, "a", False)
    link(wp_full, "", wy, "")
    dx = mel.create_material_expression(mat, unreal.MaterialExpressionSubtract, -1340, -980)
    link(wx, "", dx, "A")
    link(wet_cx, "", dx, "B")
    dy = mel.create_material_expression(mat, unreal.MaterialExpressionSubtract, -1340, -880)
    link(wy, "", dy, "A")
    link(wet_cy, "", dy, "B")
    dx2 = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -1180, -980)
    link(dx, "", dx2, "A")
    link(dx, "", dx2, "B")
    dy2 = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -1180, -880)
    link(dy, "", dy2, "A")
    link(dy, "", dy2, "B")
    dist2 = mel.create_material_expression(mat, unreal.MaterialExpressionAdd, -1020, -930)
    link(dx2, "", dist2, "A")
    link(dy2, "", dist2, "B")
    # Squared cm^2: 28 m = 2800 cm -> 7,840,000; 42 m = 4200 cm -> 17,640,000.
    # NOTE: do NOT feed a cm^2 value into a LinearInterpolate Alpha pin: UE's lerp is
    # A + (B-A)*Alpha with NO implicit saturate, so Alpha=1e7 produced 1e14 -> Saturate 1
    # -> wet mask 0 everywhere (the band never rendered). Normalise in scalar maths first:
    #   t = saturate((dist2 - 7,840,000) / 9,800,000);  wet = 1 - t
    wet_cm2_lo = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -1340, -780)
    wet_cm2_lo.set_editor_property("r", 7840000.0)
    wet_span_inv = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -1340, -720)
    wet_span_inv.set_editor_property("r", 1.0 / 9800000.0)  # 1 / (42 m^2 - 28 m^2) in cm^2
    wet_sub = mel.create_material_expression(mat, unreal.MaterialExpressionSubtract, -1180, -780)
    link(dist2, "", wet_sub, "A")
    link(wet_cm2_lo, "", wet_sub, "B")
    wet_norm = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -1020, -780)
    link(wet_sub, "", wet_norm, "A")
    link(wet_span_inv, "", wet_norm, "B")
    wet_sat = mel.create_material_expression(mat, unreal.MaterialExpressionSaturate, -860, -800)
    link(wet_norm, "", wet_sat, "")
    wet_inv = mel.create_material_expression(mat, unreal.MaterialExpressionOneMinus, -700, -820)
    link(wet_sat, "", wet_inv, "")
    wet_mask = wet_inv  # 1 inside the 28 m edge -> 0 at 42 m radius

    # Macro tonal modulation via vc.A (0.76..1.00)
    final_rgb = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, 120, 0)
    link(l3_rgb, "", final_rgb, "A")
    link(vc, "A", final_rgb, "B")

    # Cool violet-slate shift blended into large flat regions (naturalistic sci-fi depth).
    cooled = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, 120, -220)
    link(final_rgb, "", cooled, "A")
    link(cool_tint, "", cooled, "B")
    final_hue = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, 290, -80)
    link(final_rgb, "", final_hue, "A")
    link(cooled, "", final_hue, "B")
    link(hue_blend, "", final_hue, "Alpha")
    # Wet-shore darkening: blend toward a darker, cooler damp tone near the pond.
    wet_dark = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, 90, -380)
    wet_dark.constant = unreal.LinearColor(0.52, 0.54, 0.52, 1.0)
    wet_dark_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, 250, -340)
    link(final_hue, "", wet_dark_mul, "A")
    link(wet_dark, "", wet_dark_mul, "B")
    wet_final = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, 420, -200)
    link(final_hue, "", wet_final, "A")
    link(wet_dark_mul, "", wet_final, "B")
    link(wet_mask, "", wet_final, "Alpha")
    mel.connect_material_property(wet_final, "", unreal.MaterialProperty.MP_BASE_COLOR)

    if reg_n is not None:
        l1_n = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -420, 420)
        link(reg_n, "", l1_n, "A")
        link(rock_n if rock_n else reg_n, "", l1_n, "B")
        if rock_m is not None:
            link(rock_h_mask, "", l1_n, "Alpha")
        else:
            link(vc, "R", l1_n, "Alpha")

        l2_n = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -240, 420)
        link(l1_n, "", l2_n, "A")
        link(moss_n if moss_n else reg_n, "", l2_n, "B")
        link(g_mask, "", l2_n, "Alpha")

        l3_n = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -60, 420)
        link(l2_n, "", l3_n, "A")
        link(damp_n if damp_n else reg_n, "", l3_n, "B")
        if damp_m is not None:
            link(damp_mask, "", l3_n, "Alpha")
        else:
            link(vc, "B", l3_n, "Alpha")
        mel.connect_material_property(l3_n, "", unreal.MaterialProperty.MP_NORMAL)

    # Height-blended moss transition: modulate the moss splat mask with a world-space noise
    # band so the flat floor reads as patchy gravel/moss instead of a uniform vertex gradient.
    # Also bias the mask by the moss layer's own height (B) so raised cushions break through.
    hb = mel.create_material_expression(mat, unreal.MaterialExpressionNoise, -900, -520)
    try_set(hb, "scale", 0.004)
    try_set(hb, "quality", 1)
    try_set(hb, "levels", 3)
    try_set(hb, "output_min", 0.72)
    try_set(hb, "output_max", 1.28)
    hb_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -640, -420)
    link(g_mask, "", hb_mul, "A")
    link(hb, "", hb_mul, "B")
    hb_sat0 = mel.create_material_expression(mat, unreal.MaterialExpressionSaturate, -530, -420)
    link(hb_mul, "", hb_sat0, "")
    hb_clamp = hb_sat0
    if moss_m:
        mh = moss_m["B"]
        mh_sc = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -900, -250)
        mh_sc.set_editor_property("r", 0.55)
        mh_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -740, -300)
        link(mh, "", mh_mul, "A")
        link(mh_sc, "", mh_mul, "B")
        mh_add = mel.create_material_expression(mat, unreal.MaterialExpressionAdd, -640, -280)
        link(hb_sat0, "", mh_add, "A")
        link(mh_mul, "", mh_add, "B")
        mh_sat = mel.create_material_expression(mat, unreal.MaterialExpressionSaturate, -520, -290)
        link(mh_add, "", mh_sat, "")
        hb_clamp = mh_sat
    mel.connect_material_expressions(hb_clamp, "", l2_rgb, "Alpha")
    if reg_n is not None:
        mel.connect_material_expressions(hb_clamp, "", l2_n, "Alpha")

    # World-align moss/damp mask to the (correct) layer order: moss last, projected
    # via the cold hue tint. (g_mask is still used for the normal blend below.)

    # Per-layer physically plausible roughness (Regolith 0.91, Rock 0.84, Moss 0.80, DampSoil 0.52)
    r_reg = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -600, 760)
    r_reg.set_editor_property("r", 0.91)
    r_rock = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -600, 820)
    r_rock.set_editor_property("r", 0.84)
    r_moss = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -600, 880)
    r_moss.set_editor_property("r", 0.80)
    r_damp = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -600, 940)
    r_damp.set_editor_property("r", 0.52)

    rl1 = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -420, 800)
    link(r_reg, "", rl1, "A")
    link(r_rock, "", rl1, "B")
    link(vc, "R", rl1, "Alpha")

    rl2 = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -240, 800)
    link(rl1, "", rl2, "A")
    link(r_moss, "", rl2, "B")
    link(hb_clamp, "", rl2, "Alpha")

    rl3 = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -60, 800)
    link(rl2, "", rl3, "A")
    link(r_damp, "", rl3, "B")
    link(vc, "B", rl3, "Alpha")
    mel.connect_material_property(rl3, "", unreal.MaterialProperty.MP_ROUGHNESS)

    spec = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -240, 960)
    spec.set_editor_property("r", 0.34)
    mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)

    # Roughness variation: world-space macro noise modulates the layer roughness so
    # dry patches read chalky and damp patches catch grazing sky light instead of a
    # uniform matte sheen. Packed mask G (roughness, micro-derived) is multiplied in for
    # per-pixel PBR breakup across all four layers.
    rn = mel.create_material_expression(mat, unreal.MaterialExpressionNoise, -420, 1080)
    try_set(rn, "scale", 0.0022)
    try_set(rn, "quality", 1)
    try_set(rn, "levels", 2)
    try_set(rn, "output_min", 0.80)
    try_set(rn, "output_max", 1.14)
    rn_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -80, 960)
    link(rl3, "", rn_mul, "A")
    link(rn, "", rn_mul, "B")
    rough_final = rn_mul
    if reg_m:
        # Per-layer packed mask roughness (G, 0..1) as a 0.88..1.12 multiplier on the scalar
        # layer roughness chain, giving per-pixel PBR breakup across all four layers.
        r_lo = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -600, 1180)
        r_lo.set_editor_property("r", 0.94)
        r_hi = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -600, 1240)
        r_hi.set_editor_property("r", 1.12)

        def layer_rough(ch, y):
            """Map one layer's mask-G (0..1) onto the 0.94..1.12 roughness multiplier band."""
            node = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -420, y)
            link(r_lo, "", node, "A")
            link(r_hi, "", node, "B")
            link(ch, "", node, "Alpha")
            return node

        rr1 = layer_rough(reg_m["G"], 1100)
        rr2 = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -280, 1100)
        link(rr1, "", rr2, "A")
        # Each layer's mask-G is remapped into the same multiplier band before blending;
        # feeding the raw 0..1 mask value straight in as side B halved the rock/moss/damp
        # roughness multiplier (unit mismatch between the band and the mask).
        link(layer_rough(rock_m["G"] if rock_m else reg_m["G"], 1420), "", rr2, "B")
        link(rock_h_mask, "" if rock_m else "", rr2, "Alpha")
        rr3 = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -140, 1100)
        link(rr2, "", rr3, "A")
        link(layer_rough(moss_m["G"] if moss_m else reg_m["G"], 1560), "", rr3, "B")
        link(hb_clamp, "", rr3, "Alpha")
        rr4 = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -10, 1100)
        link(rr3, "", rr4, "A")
        link(layer_rough(damp_m["G"] if damp_m else reg_m["G"], 1700), "", rr4, "B")
        link(damp_mask, "" if damp_m else "", rr4, "Alpha")
        rough_px = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -240, 1060)
        link(rn_mul, "", rough_px, "A")
        link(rr4, "", rough_px, "B")
        rough_final = rough_px
    # Wet-shore roughness drop near the pond: roughness lerps down to ~0.35 at the water edge.
    wet_r_lo = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, 90, -520)
    wet_r_lo.set_editor_property("r", 0.35)
    wet_r_final = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, 260, -520)
    link(rough_final, "", wet_r_final, "A")
    link(wet_r_lo, "", wet_r_final, "B")
    link(wet_mask, "", wet_r_final, "Alpha")
    rough_final = wet_r_final
    mel.connect_material_property(rough_final, "", unreal.MaterialProperty.MP_ROUGHNESS)

    # Micro detail normal: a second world-aligned regolith normal at ~3.4x frequency
    # blended into the normal chain for near-camera soil grain that breaks the tile repeat.
    if reg_n is not None:
        det_scale = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -1300, 1200)
        det_scale.set_editor_property("r", 0.0048)
        det_uv = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -1120, 1180)
        link(wp_mask, "", det_uv, "A")
        link(det_scale, "", det_uv, "B")
        det_n = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -940, 1180)
        det_n.set_editor_property("texture", tex_n)
        try_set(det_n, "sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        link(det_uv, "", det_n, "UVs")
        det_mix = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -60, 640)
        link(l3_n, "", det_mix, "A")
        link(det_n, "RGB", det_mix, "B")
        det_alpha = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -260, 700)
        det_alpha.set_editor_property("r", 0.30)
        link(det_alpha, "", det_mix, "Alpha")
        mel.connect_material_property(det_mix, "", unreal.MaterialProperty.MP_NORMAL)

    # Layer-blended ambient occlusion from packed mask R (AO) across the four terrain layers.
    # The engine AO post-process darkens geometry creases; this adds texture-scale crevice AO.
    if reg_m:
        a_reg = reg_m["R"]
        a_rock = rock_m["R"] if rock_m else a_reg
        a_moss = moss_m["R"] if moss_m else a_reg
        a_damp = damp_m["R"] if damp_m else a_reg
        ao1 = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -360, 1280)
        link(a_reg, "", ao1, "A")
        link(a_rock, "", ao1, "B")
        if rock_m:
            link(rock_h_mask, "", ao1, "Alpha")
        else:
            link(vc, "R", ao1, "Alpha")
        ao2 = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -200, 1280)
        link(ao1, "", ao2, "A")
        link(a_moss, "", ao2, "B")
        link(hb_clamp, "", ao2, "Alpha")
        ao3 = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -60, 1280)
        link(ao2, "", ao3, "A")
        link(a_damp, "", ao3, "B")
        if damp_m:
            link(damp_mask, "", ao3, "Alpha")
        else:
            link(vc, "B", ao3, "Alpha")
        # Scale: keep AO subtle (0.62..1.0) so crevices read without crushing the matte soil.
        ao_min = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -360, 1380)
        ao_min.set_editor_property("r", 0.60)
        ao_lerp = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, 60, 1300)
        link(ao_min, "", ao_lerp, "A")
        ao_one = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -360, 1460)
        ao_one.set_editor_property("r", 1.0)
        link(ao_one, "", ao_lerp, "B")
        link(ao3, "", ao_lerp, "Alpha")
        mel.connect_material_property(ao_lerp, "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)

    ok = mel.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    log(f"M_Terrain 4-layer material built (recompile={ok})")
    return mat


def _attach_foliage_wind(mat, mel, amp=5.5, speed=1.4):
    """Attach subtle world-space sine wind sway to foliage WPO."""
    try:
        time_n = mel.create_material_expression(mat, unreal.MaterialExpressionTime, -900, 620)
        spd = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -900, 700)
        spd.set_editor_property("r", speed)
        t_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -720, 640)
        link(time_n, "", t_mul, "A")
        link(spd, "", t_mul, "B")

        sin_n = mel.create_material_expression(mat, unreal.MaterialExpressionSine, -540, 640)
        link(t_mul, "", sin_n, "")

        tc = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -900, 800)
        mask_v = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -720, 800)
        try_set(mask_v, "r", False)
        try_set(mask_v, "g", True)
        try_set(mask_v, "b", False)
        try_set(mask_v, "a", False)
        link(tc, "", mask_v, "")

        amp_vec = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -540, 780)
        amp_vec.constant = unreal.LinearColor(amp, amp * 0.45, amp * 0.15, 1.0)

        w1 = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -340, 680)
        link(sin_n, "", w1, "A")
        link(mask_v, "", w1, "B")

        w2 = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -160, 720)
        link(w1, "", w2, "A")
        link(amp_vec, "", w2, "B")
        mel.connect_material_property(w2, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    except Exception as exc:  # noqa: BLE001
        log(f"WARN foliage wind skipped: {exc}")


def _attach_breathing_wpo(mat, mel, amp=0.7, speed=1.35):
    """Presentation-only subtle vertical breathing WPO for character/creature suits.

    World-space sine on Z only (amplitude ~amp cm, always >= 0 so vertices never sink
    below the floor) so idle characters and creatures feel alive without touching
    silhouette, collision, networking or gameplay logic.
    """
    try:
        time_n = mel.create_material_expression(mat, unreal.MaterialExpressionTime, -900, 620)
        spd = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -900, 700)
        spd.set_editor_property("r", speed)
        t_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -720, 640)
        link(time_n, "", t_mul, "A")
        link(spd, "", t_mul, "B")
        sin_n = mel.create_material_expression(mat, unreal.MaterialExpressionSine, -540, 640)
        link(t_mul, "", sin_n, "")
        half = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -720, 760)
        half.set_editor_property("r", 0.5)
        center = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -720, 820)
        center.set_editor_property("r", 0.5)
        sw = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -560, 760)
        link(sin_n, "", sw, "A")
        link(half, "", sw, "B")
        breath = mel.create_material_expression(mat, unreal.MaterialExpressionAdd, -400, 760)
        link(sw, "", breath, "A")
        link(center, "", breath, "B")
        amp_c = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -560, 900)
        amp_c.set_editor_property("r", amp)
        z_amp = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -400, 800)
        link(breath, "", z_amp, "A")
        link(amp_c, "", z_amp, "B")
        z = z_amp
        # Height falloff: weight the lift by the vertex's height above the actor pivot
        # (WorldPosition.Z - ObjectPositionWS.Z) so feet/paws stay planted instead of the
        # whole mesh hovering up to `amp` cm. Mask = saturate(localZ / 90 cm).
        try:
            wp_b = mel.create_material_expression(mat, unreal.MaterialExpressionWorldPosition, -900, 480)
            op_b = mel.create_material_expression(mat, unreal.MaterialExpressionObjectPositionWS, -900, 560)
            dz = mel.create_material_expression(mat, unreal.MaterialExpressionSubtract, -740, 520)
            link(wp_b, "", dz, "A")
            link(op_b, "", dz, "B")
            dz_mask = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -600, 520)
            try_set(dz_mask, "r", False)
            try_set(dz_mask, "g", False)
            try_set(dz_mask, "b", True)
            try_set(dz_mask, "a", False)
            link(dz, "", dz_mask, "")
            dz_inv = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -600, 600)
            dz_inv.set_editor_property("r", 1.0 / 90.0)
            dz_norm = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -460, 520)
            link(dz_mask, "", dz_norm, "A")
            link(dz_inv, "", dz_norm, "B")
            h_mask = mel.create_material_expression(mat, unreal.MaterialExpressionSaturate, -320, 520)
            link(dz_norm, "", h_mask, "")
            z_masked = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -160, 700)
            link(z_amp, "", z_masked, "A")
            link(h_mask, "", z_masked, "B")
            z = z_masked
        except Exception as dz_exc:  # noqa: BLE001
            log(f"WARN breathing WPO height mask skipped: {dz_exc}")
        z_vec = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -240, 720)
        z_vec.constant = unreal.LinearColor(0.0, 0.0, 1.0, 1.0)
        z_off = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -60, 760)
        link(z_vec, "", z_off, "A")
        link(z, "", z_off, "B")
        mel.connect_material_property(z_off, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    except Exception as exc:  # noqa: BLE001
        log(f"WARN breathing WPO skipped: {exc}")


def make_textured_material(name, tex_bc, tex_n=None, roughness=0.85, specular=0.35,
                           emissive_gain=None, masked=False, tint=None, wind_amp=0.0,
                           crystal=False, metallic=None, mask_emissive=False,
                           mask_metal=False, breath_amp=0.0, height_bc=None, foliage_var=False):
    _recreate_asset(f"{MAT_DIR}/{name}")
    bc = unreal.EditorAssetLibrary.load_asset(f"/Game/Art/Textures/{tex_bc}")
    if bc is None:
        log(f"WARN {name}: base texture {tex_bc} missing; skipped")
        return None
    nrm = unreal.EditorAssetLibrary.load_asset(f"/Game/Art/Textures/{tex_n}") if tex_n else None
    msk = None
    if tex_n:
        msk = unreal.EditorAssetLibrary.load_asset(f"/Game/Art/Textures/{tex_n.rsplit('_', 1)[0]}_M")

    tools = unreal.AssetToolsHelpers.get_asset_tools()
    mat = tools.create_asset(name, MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    try_set(mat, "used_with_instanced_static_meshes", True)
    mel = unreal.MaterialEditingLibrary

    ts = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -620, -180)
    ts.set_editor_property("texture", bc)
    try_set(ts, "sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)

    base_node, base_pin = ts, "RGB"
    if tint is not None:
        tconst = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -620, -60)
        tconst.constant = unreal.LinearColor(tint[0], tint[1], tint[2], 1.0)
        mul_tint = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -400, -140)
        link(ts, "RGB", mul_tint, "A")
        link(tconst, "", mul_tint, "B")
        base_node, base_pin = mul_tint, ""
    mel.connect_material_property(base_node, base_pin, unreal.MaterialProperty.MP_BASE_COLOR)

    rough = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -620, 80)
    rough.set_editor_property("r", roughness)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    spec = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -620, 150)
    spec.set_editor_property("r", specular)
    mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)

    if nrm is not None:
        tn = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -620, 280)
        tn.set_editor_property("texture", nrm)
        try_set(tn, "sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        mel.connect_material_property(tn, "RGB", unreal.MaterialProperty.MP_NORMAL)

    # Packed mask map (R=AO, G=roughness, B=height [terrain layers] or authored metalness
    # [non-terrain PBR sets when mask_metal=True]). Roughness is a CENTRED multiplier
    # lerp(0.72, 1.28, mask_G) around 0.5, so crevices (G>0.5) read rougher and crests read
    # smoother without pushing every surface to 1.0. The previous `rough * (G + 0.55)`
    # clamped stone/bark (0.82) and suit/chitin to matte 1.0 and removed all sheen.
    if msk is not None:
        tm = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -620, 1000)
        tm.set_editor_property("texture", msk)
        try_set(tm, "sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
        rg_lo = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -620, 1150)
        rg_lo.set_editor_property("r", 0.72)
        rg_hi = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -620, 1210)
        rg_hi.set_editor_property("r", 1.28)
        rg_scale = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -440, 1120)
        link(rg_lo, "", rg_scale, "A")
        link(rg_hi, "", rg_scale, "B")
        link(tm, "G", rg_scale, "Alpha")
        rg_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -260, 1080)
        link(rough, "", rg_mul, "A")
        link(rg_scale, "", rg_mul, "B")
        rg_min = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -440, 1200)
        rg_min.set_editor_property("r", 0.05)
        rg_max = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -440, 1260)
        rg_max.set_editor_property("r", 1.0)
        rg_cl = mel.create_material_expression(mat, unreal.MaterialExpressionClamp, -90, 1100)
        link(rg_mul, "", rg_cl, "")
        link(rg_min, "", rg_cl, "Min")
        link(rg_max, "", rg_cl, "Max")
        mel.connect_material_property(rg_cl, "Input", unreal.MaterialProperty.MP_ROUGHNESS)
        # Ambient occlusion: lerp(0.55, 1.0, mask_R) from the TextureSample R pin.
        ao_lo = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -620, 1400)
        ao_lo.set_editor_property("r", 0.55)
        ao_hi = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -620, 1460)
        ao_hi.set_editor_property("r", 1.0)
        ao_l = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -380, 1360)
        link(ao_lo, "", ao_l, "A")
        link(ao_hi, "", ao_l, "B")
        link(tm, "R", ao_l, "Alpha")
        mel.connect_material_property(ao_l, "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
        if mask_metal:
            # Authored metalness lives in mask B for the non-terrain PBR sets (Metal / Suit /
            # Chitin / Crystal / Bark). B is metalness 0..1, so B is connected directly and
            # height-based base colour modulation is skipped for these sets.
            mel.connect_material_property(tm, "B", unreal.MaterialProperty.MP_METALLIC)
        elif height_bc is not None:
            # Explicit height-based base colour modulation (used by M_WetRock_Tex where
            # T_Rock_M B is height 0..1 but the surface is still dielectric).
            h_lo = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -620, 1630)
            h_lo.set_editor_property("r", 0.78)
            h_hi = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -620, 1690)
            h_hi.set_editor_property("r", 1.12)
            h_mul = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -380, 1600)
            link(h_lo, "", h_mul, "A")
            link(h_hi, "", h_mul, "B")
            link(tm, "B", h_mul, "Alpha")
            bc_h = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -60, -220)
            link(base_node, base_pin, bc_h, "A")
            link(h_mul, "", bc_h, "B")
            mel.connect_material_property(bc_h, "", unreal.MaterialProperty.MP_BASE_COLOR)
        else:
            # Height-based base colour modulation: crevices (low mask B) read darker, ridges lighter.
            h_lo = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -620, 1630)
            h_lo.set_editor_property("r", 0.78)
            h_hi = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -620, 1690)
            h_hi.set_editor_property("r", 1.12)
            h_mul = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -380, 1600)
            link(h_lo, "", h_mul, "A")
            link(h_hi, "", h_mul, "B")
            link(tm, "B", h_mul, "Alpha")
            bc_h = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -60, -220)
            link(base_node, base_pin, bc_h, "A")
            link(h_mul, "", bc_h, "B")
            mel.connect_material_property(bc_h, "", unreal.MaterialProperty.MP_BASE_COLOR)

        # Legacy metallic response (mask not authored with metalness): crests (low G = smooth)
        # read more metallic, crevices (high G = rough/occluded) read less.
        if (not mask_metal) and metallic is not None and metallic > 0.0:
            m_lo = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -620, 1780)
            m_lo.set_editor_property("r", max(0.0, metallic * 0.55))
            m_hi = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -620, 1840)
            m_hi.set_editor_property("r", min(1.0, metallic * 1.20))
            m_inv = mel.create_material_expression(mat, unreal.MaterialExpressionOneMinus, -620, 1900)
            link(tm, "G", m_inv, "")
            m_lerp = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -380, 1840)
            link(m_lo, "", m_lerp, "A")
            link(m_hi, "", m_lerp, "B")
            link(m_inv, "", m_lerp, "Alpha")
            m_cl = mel.create_material_expression(mat, unreal.MaterialExpressionClamp, -160, 1840)
            link(m_lerp, "", m_cl, "")
            m_one = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -380, 1960)
            m_one.set_editor_property("r", 1.0)
            m_z = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -380, 2020)
            m_z.set_editor_property("r", 0.0)
            link(m_z, "", m_cl, "Min")
            link(m_one, "", m_cl, "Max")
            mel.connect_material_property(m_cl, "Input", unreal.MaterialProperty.MP_METALLIC)

    if metallic is not None and metallic > 0.0 and msk is None:
        m_const = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -620, 1780)
        m_const.set_editor_property("r", metallic)
        mel.connect_material_property(m_const, "", unreal.MaterialProperty.MP_METALLIC)

    if masked:
        try_set(mat, "blend_mode", unreal.BlendMode.BLEND_MASKED)
        try_set(mat, "two_sided", True)
        try_set(mat, "shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
        try_set(mat, "opacity_mask_clip_value", 0.35)
        if foliage_var:
            # Per-instance hue/brightness variation for HISM foliage (vision-review defect:
            # every card of every tree read the same green). PerInstanceRandom drives a
            # 0.78..1.18 brightness multiplier and a slight warm/cool tint shift on base colour.
            pir = mel.create_material_expression(mat, unreal.MaterialExpressionPerInstanceRandom, -620, 960)
            vr_lo = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -620, 1080)
            vr_lo.set_editor_property("r", 0.78)
            vr_hi = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -620, 1140)
            vr_hi.set_editor_property("r", 1.18)
            vr_scale = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -420, 1060)
            link(vr_lo, "", vr_scale, "A")
            link(vr_hi, "", vr_scale, "B")
            link(pir, "", vr_scale, "Alpha")
            vr_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -200, -60)
            link(base_node, base_pin, vr_mul, "A")
            link(vr_scale, "", vr_mul, "B")
            # Hue nudge: lerp base colour toward a warmer/darker olive by per-instance random
            warm = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -620, 1220)
            warm.constant = unreal.LinearColor(1.16, 0.94, 0.76, 1.0)
            hue_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -420, 1200)
            link(vr_mul, "", hue_mul, "A")
            link(warm, "", hue_mul, "B")
            hue_alpha = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -620, 1340)
            hue_alpha.set_editor_property("r", 0.45)
            hue_lerp = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -200, 1220)
            link(vr_mul, "", hue_lerp, "A")
            link(hue_mul, "", hue_lerp, "B")
            link(pir, "", hue_lerp, "Alpha")
            mel.connect_material_property(hue_lerp, "", unreal.MaterialProperty.MP_BASE_COLOR)
            base_node = hue_lerp
        else:
            mel.connect_material_property(base_node, base_pin, unreal.MaterialProperty.MP_BASE_COLOR)
        mel.connect_material_property(ts, "A", unreal.MaterialProperty.MP_OPACITY_MASK)
        mel.connect_material_property(base_node, base_pin, unreal.MaterialProperty.MP_SUBSURFACE_COLOR)

    if wind_amp > 0.0:
        _attach_foliage_wind(mat, mel, amp=wind_amp)

    if breath_amp > 0.0:
        _attach_breathing_wpo(mat, mel, amp=breath_amp)

    if emissive_gain is not None:
        gain = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -620, 440)
        gain.set_editor_property("r", emissive_gain)
        mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -360, 440)
        link(base_node, base_pin, mul, "A")
        link(gain, "", mul, "B")
        if crystal:
            # Translucent internal glow + Fresnel rim highlight for geological crystal.
            fres_c = mel.create_material_expression(mat, unreal.MaterialExpressionFresnel, -620, 540)
            try_set(fres_c, "exponent", 4.2)
            try_set(fres_c, "base_reflect_fraction", 0.04)
            rim_gain = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -620, 640)
            rim_gain.constant = unreal.LinearColor(0.68, 0.44, 0.20, 1.0)
            rim = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -420, 560)
            link(fres_c, "", rim, "A")
            link(rim_gain, "", rim, "B")
            em_add = mel.create_material_expression(mat, unreal.MaterialExpressionAdd, -200, 480)
            link(mul, "", em_add, "A")
            link(rim, "", em_add, "B")
            mel.connect_material_property(em_add, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        else:
            mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

        if crystal:
            pass

    mel.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    log(f"{name} built (normal={bool(nrm)}, masked={masked}, wind={wind_amp})")
    return mat


def override_mesh_materials(mesh_path, name_map, mesh_fallback="", fallback_indices=()):
    mesh = unreal.EditorAssetLibrary.load_asset(mesh_path)
    if mesh is None:
        log(f"WARN material override skipped, mesh missing: {mesh_path}")
        return 0
    mats = list(mesh.get_editor_property("static_materials"))
    changed = 0
    for i, sm in enumerate(mats):
        cur = sm.get_editor_property("material_interface")
        cur_name = cur.get_name() if cur else ""
        target = name_map.get(cur_name)
        if not target:
            # Freshly (re)imported slots can have an EMPTY material_interface (the importer's
            # generated material instance was deleted by a later import pass), yet the static
            # mesh still carries the authored slot name. Match on the slot name as a fallback;
            # without this SM_Explorer / SM_Workbench / SM_VendorTerminal / SM_HabitatPod /
            # SM_AetherBeacon rendered with the engine default grey material.
            try:
                slot_name = sm.get_editor_property("material_slot_name")
                slot_name = str(slot_name)
            except Exception:  # noqa: BLE001
                slot_name = ""
            if slot_name:
                target = name_map.get(slot_name)
        if not target and i in fallback_indices and mesh_fallback:
            # Imported material slots whose generated name did not match (e.g. the FBX's
            # merged slot or a renamed slot): map by explicit slot index.
            target = mesh_fallback
        if not target:
            continue
        mat = unreal.EditorAssetLibrary.load_asset(f"{MAT_DIR}/{target}")
        if mat is None:
            log(f"WARN {mesh_path} slot {i}: {target} missing")
            continue
        sm.set_editor_property("material_interface", mat)
        changed += 1
    if changed:
        try:
            mesh.set_editor_property("static_materials", mats)
        except Exception:  # noqa: BLE001
            for i, sm in enumerate(mats):
                mat = sm.get_editor_property("material_interface")
                if mat is not None:
                    mesh.set_material(i, mat)
        unreal.EditorAssetLibrary.save_loaded_asset(mesh)
    log(f"material overrides on {mesh_path}: {changed} slot(s)")
    return changed


def apply_mesh_material_overrides():
    override_mesh_materials("/Game/Art/Meshes/SM_AlienTree",
                            {"M_Tree_Bark": "M_Bark_Tex", "M_Tree_Canopy": "M_Leaf_Tex"})
    override_mesh_materials("/Game/Art/Meshes/SM_SpireTree",
                            {"M_Spire_Bark": "M_Bark_Tex", "M_Spire_Frond": "M_Frond_Tex"})
    override_mesh_materials("/Game/Art/Meshes/SM_AlienTreeB",
                            {"M_TreeB_Bark": "M_Bark_Tex", "M_TreeB_Canopy": "M_Leaf_Tex"},
                            mesh_fallback="M_Leaf_Tex", fallback_indices=(1,))
    override_mesh_materials("/Game/Art/Meshes/SM_FernTree",
                            {"M_FernTree_Bark": "M_Bark_Tex", "M_FernTree_Frond": "M_Frond_Tex"},
                            mesh_fallback="M_Frond_Tex", fallback_indices=(1,))
    override_mesh_materials("/Game/Art/Meshes/SM_FallenBranch",
                            {"M_Branch_Bark": "M_Bark_Tex", "M_Branch_Moss": "M_Moss_Tex",
                             "M_Branch_Fungi": "M_BioFlora_Cap_Tex"},
                            mesh_fallback="M_Bark_Tex", fallback_indices=(0,))
    override_mesh_materials("/Game/Art/Meshes/SM_FerriteCluster",
                            {"M_Ferrite_Crystal": "M_Crystal_Tex", "M_Ferrite_Rock": "M_Stone_Tex"})
    override_mesh_materials("/Game/Art/Meshes/SM_Rock",
                            {"M_Rock_Stone": "M_Stone_Tex"})
    override_mesh_materials("/Game/Art/Meshes/SM_RockOutcrop",
                            {"M_Rock_Stone": "M_Stone_Tex"})
    override_mesh_materials("/Game/Art/Meshes/SM_Shrub",
                            {"M_Shrub_Frond": "M_Frond_Tex", "M_Shrub_Base": "M_Bark_Tex"})
    override_mesh_materials("/Game/Art/Meshes/SM_GrassTuft",
                            {"M_Grass_Card": "M_Grass_Tex"})
    override_mesh_materials("/Game/Art/Meshes/SM_BioFlora",
                            {"M_BioFlora_Stalk": "M_Bark_Tex", "M_BioFlora_Cap": "M_BioFlora_Cap_Tex"})
    override_mesh_materials("/Game/Art/Meshes/SM_DistantMountains",
                            {"M_DistantRock": "M_DistantRock_Tex"})
    override_mesh_materials("/Game/Art/Meshes/SM_Explorer",
                            {"M_Explorer_Suit": "M_Suit_Tex", "M_Explorer_Under": "M_Suit_Dark_Tex",
                             "M_Explorer_Visor": "M_Trim_Amber_Soft_Tex"})
    override_mesh_materials("/Game/Art/Meshes/SM_Workbench",
                            {"M_Bench_Body": "M_Metal_Tex", "M_Bench_Trim": "M_Trim_Amber_Tex"})
    override_mesh_materials("/Game/Art/Meshes/SM_VendorTerminal",
                            {"M_Vendor_Body": "M_Metal_Tex", "M_Vendor_Screen": "M_Trim_Cyan_Tex",
                             "M_Vendor_Trim": "M_Trim_Amber_Tex"})
    override_mesh_materials("/Game/Art/Meshes/SM_HabitatPod",
                            {"M_Hab_Hull": "M_Metal_Tex", "M_Hab_Trim": "M_Trim_Dark_Tex",
                             "M_Hab_Window": "M_Trim_Amber_Soft_Tex", "M_Hab_Status": "M_Trim_Cyan_Tex"})
    override_mesh_materials("/Game/Art/Meshes/SM_AetherBeacon",
                            {"M_Beacon_Hull": "M_Metal_Tex", "M_Beacon_Trim": "M_Trim_Dark_Tex",
                             "M_Beacon_Core": "M_Trim_Cyan_Tex"})
    override_mesh_materials("/Game/Art/Meshes/SM_Grazer",
                            {"M_Grazer_Chitin": "M_Chitin_Tex", "M_Grazer_Belly": "M_Suit_Dark_Tex",
                             "M_Grazer_Glow": "M_Trim_Gland_Tex"})
    override_mesh_materials("/Game/Art/Meshes/SM_Predator",
                            {"M_Predator_Plate": "M_Chitin_Tex", "M_Predator_Hide": "M_Chitin_Tex",
                             "M_Predator_Eye": "M_Trim_Eye_Tex"})
    override_mesh_materials("/Game/Art/Meshes/SM_RuinPillar",
                            {"M_Ruin_Stone": "M_Stone_Tex"})
    override_mesh_materials("/Game/Art/Meshes/SM_Monolith",
                            {"M_Monolith": "M_Obsidian_Tex"})
    override_mesh_materials("/Game/Art/Meshes/SM_HeroCrystalSpire",
                            {"M_Spire_Basalt": "M_Trim_Basalt_Tex", "M_Spire_Crystal": "M_Crystal_Tex",
                             "M_Spire_Core": "M_Trim_Cyan_Tex"})
    override_mesh_materials("/Game/Art/Meshes/SM_AlienRuinArch",
                            {"M_Ruin_Stone": "M_Stone_Tex", "M_Ruin_Trim": "M_Trim_Dark_Tex",
                             "M_Ruin_Rune": "M_Trim_Rune_Tex"})
    override_mesh_materials("/Game/Art/Meshes/SM_FallenLog",
                            {"M_FallenLog_Bark": "M_Bark_Tex", "M_FallenLog_Moss": "M_Moss_Tex",
                             "M_FallenLog_Fungi": "M_BioFlora_Cap_Tex"})
    override_mesh_materials("/Game/Art/Meshes/SM_HangingVineArch",
                            {"M_Arch_Bark": "M_Bark_Tex", "M_Arch_Moss": "M_Moss_Tex",
                             "M_Arch_Vines": "M_Frond_Tex"})
    override_mesh_materials("/Game/Art/Meshes/SM_CliffWall",
                            {"M_Cliff_Stone": "M_Stone_Tex"})
    override_mesh_materials("/Game/Art/Meshes/SM_ShoreRocks",
                            {"M_Shore_Rock": "M_WetRock_Tex", "M_Shore_Moss": "M_Moss_Tex"})


def make_water_material():
    """M_Water_Tex: animated dual-panned alien lake surface with Fresnel reflectivity."""
    _recreate_asset(f"{MAT_DIR}/M_Water_Tex")
    ntex = unreal.EditorAssetLibrary.load_asset("/Game/Art/Textures/T_Water_N")
    if ntex is None:
        log("WARN T_Water_N missing; water material skipped")
        return None
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    mat = tools.create_asset("M_Water_Tex", MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    try_set(mat, "used_with_instanced_static_meshes", True)
    mel = unreal.MaterialEditingLibrary

    base = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -620, -180)
    base.constant = unreal.LinearColor(0.012, 0.068, 0.088, 1.0)
    mel.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -620, 40)
    rough.set_editor_property("r", 0.04)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    spec = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -620, 100)
    spec.set_editor_property("r", 0.72)
    mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)

    # Dual crossed panners for lively organic water ripples
    pan1 = mel.create_material_expression(mat, unreal.MaterialExpressionPanner, -920, 180)
    try_set(pan1, "speed_x", 0.035)
    try_set(pan1, "speed_y", 0.022)
    tn1 = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -660, 180)
    tn1.set_editor_property("texture", ntex)
    try_set(tn1, "sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    link(pan1, "", tn1, "UVs")

    pan2 = mel.create_material_expression(mat, unreal.MaterialExpressionPanner, -920, 380)
    try_set(pan2, "speed_x", -0.028)
    try_set(pan2, "speed_y", 0.031)
    tn2 = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -660, 380)
    tn2.set_editor_property("texture", ntex)
    try_set(tn2, "sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    link(pan2, "", tn2, "UVs")

    n_mix = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -380, 260)
    n_half = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -560, 300)
    n_half.set_editor_property("r", 0.5)
    link(tn1, "RGB", n_mix, "A")
    link(tn2, "RGB", n_mix, "B")
    link(n_half, "", n_mix, "Alpha")
    mel.connect_material_property(n_mix, "", unreal.MaterialProperty.MP_NORMAL)

    fres = mel.create_material_expression(mat, unreal.MaterialExpressionFresnel, -620, 560)
    try_set(fres, "exponent", 2.4)
    try_set(fres, "base_reflect_fraction", 0.38)

    # Shore fade: SM_WaterPlane vertex colour R (1 at centre -> 0 at rim) multiplied by
    # a SceneDepth - PixelDepth shallow-edge fade so the pond outline dissolves into the
    # shoreline over ~70 cm of water depth, instead of a flat Fresnel-only disc.
    vc_w = mel.create_material_expression(mat, unreal.MaterialExpressionVertexColor, -1040, 700)
    scene_depth = mel.create_material_expression(mat, unreal.MaterialExpressionSceneDepth, -1240, 500)
    w_depth = mel.create_material_expression(mat, unreal.MaterialExpressionPixelDepth, -1240, 600)
    depth_delta = mel.create_material_expression(mat, unreal.MaterialExpressionSubtract, -1060, 540)
    link(scene_depth, "", depth_delta, "A")
    link(w_depth, "", depth_delta, "B")
    # NOTE: scale depth_delta (cm) by 1/70 BEFORE Saturate. UE LinearInterpolate does not
    # clamp Alpha (A + (B-A)*Alpha), and feeding a raw cm depth into it produced values in
    # the hundreds -> Saturate 1 -> the whole pond was opaque with no shallow-edge fade.
    depth_lo = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -1060, 640)
    depth_lo.set_editor_property("r", 0.0)
    depth_inv_cm = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -1060, 700)
    depth_inv_cm.set_editor_property("r", 1.0 / 70.0)
    depth_norm = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -960, 580)
    link(depth_delta, "", depth_norm, "A")
    link(depth_inv_cm, "", depth_norm, "B")
    depth_fade = mel.create_material_expression(mat, unreal.MaterialExpressionAdd, -880, 580)
    link(depth_norm, "", depth_fade, "A")
    link(depth_lo, "", depth_fade, "B")
    depth_sat = mel.create_material_expression(mat, unreal.MaterialExpressionSaturate, -760, 580)
    link(depth_fade, "", depth_sat, "")
    scene_fade = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -560, 540)
    link(depth_sat, "", scene_fade, "A")
    link(vc_w, "R", scene_fade, "B")
    scene_sat = mel.create_material_expression(mat, unreal.MaterialExpressionSaturate, -420, 540)
    link(scene_fade, "", scene_sat, "")

    op_min = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -1040, 780)
    op_min.set_editor_property("r", 0.16)
    op_max = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -1040, 840)
    op_max.set_editor_property("r", 0.94)
    op_base = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -820, 760)
    link(op_min, "", op_base, "A")
    link(op_max, "", op_base, "B")
    link(scene_sat, "", op_base, "Alpha")
    fres_scale = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -1040, 900)
    fres_scale.set_editor_property("r", 0.52)
    fres_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -820, 600)
    link(fres, "", fres_mul, "A")
    link(fres_scale, "", fres_mul, "B")
    op_add = mel.create_material_expression(mat, unreal.MaterialExpressionAdd, -600, 660)
    link(op_base, "", op_add, "A")
    link(fres_mul, "", op_add, "B")
    op_sat = mel.create_material_expression(mat, unreal.MaterialExpressionSaturate, -420, 660)
    link(op_add, "", op_sat, "")
    mel.connect_material_property(op_sat, "", unreal.MaterialProperty.MP_OPACITY)

    # Depth-based base colour: deep teal in the centre, lighter green-teal shallows near shore.
    deep_col = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -820, -60)
    deep_col.constant = unreal.LinearColor(0.008, 0.042, 0.062, 1.0)
    shallow_col = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -820, 60)
    shallow_col.constant = unreal.LinearColor(0.072, 0.205, 0.170, 1.0)
    col_mix = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -560, -40)
    link(shallow_col, "", col_mix, "A")
    link(deep_col, "", col_mix, "B")
    link(scene_sat, "", col_mix, "Alpha")

    # Subtle animated caustic / ripple-sparkle: dual time-varying panned normal-dependent noise
    # sampled at two scales, summed and scaled softly into the base colour (never bright cards).
    sparkle_tc = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -1040, 1020)
    sp_t = mel.create_material_expression(mat, unreal.MaterialExpressionTime, -1040, 1100)
    sp_sin = mel.create_material_expression(mat, unreal.MaterialExpressionSine, -860, 1100)
    sp_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -700, 1080)
    link(sp_t, "", sp_mul, "A")
    sp_freq = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -860, 1180)
    sp_freq.set_editor_property("r", 0.9)
    link(sp_freq, "", sp_mul, "B")
    link(sp_mul, "", sp_sin, "")
    sp_off = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -540, 1140)
    link(sp_sin, "", sp_off, "A")
    sp_amp = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -700, 1220)
    sp_amp.set_editor_property("r", 0.08)
    link(sp_amp, "", sp_off, "B")
    sp_uv = mel.create_material_expression(mat, unreal.MaterialExpressionAdd, -380, 1040)
    link(sparkle_tc, "", sp_uv, "A")
    link(sp_off, "", sp_uv, "B")
    caustic_tex = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -180, 1020)
    caustic_tex.set_editor_property("texture", ntex)
    try_set(caustic_tex, "sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    link(sp_uv, "", caustic_tex, "UVs")
    # Sparkle strength: high-pass on the panned normal's R channel around 0.5 -> positive glints.
    spark_raw = mel.create_material_expression(mat, unreal.MaterialExpressionSubtract, 20, 1100)
    sp_half = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -180, 1180)
    sp_half.set_editor_property("r", 0.5)
    link(caustic_tex, "R", spark_raw, "A")
    link(sp_half, "", spark_raw, "B")
    spill_gain = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, 20, 1000)
    spill_gain.set_editor_property("r", 0.20)
    spill_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, 180, 1060)
    link(spark_raw, "", spill_mul, "A")
    link(spill_gain, "", spill_mul, "B")
    sp_col = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, 20, 960)
    sp_col.constant = unreal.LinearColor(0.10, 0.34, 0.30, 1.0)
    sparkle_rgb = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, 340, 1020)
    link(spill_mul, "", sparkle_rgb, "A")
    link(sp_col, "", sparkle_rgb, "B")
    base_add = mel.create_material_expression(mat, unreal.MaterialExpressionAdd, -120, -20)
    link(col_mix, "", base_add, "A")
    link(sparkle_rgb, "", base_add, "B")
    mel.connect_material_property(base_add, "", unreal.MaterialProperty.MP_BASE_COLOR)
    # ---- end water caustic block ----

    # NOTE: refraction was trialled (MP_REFRACTION 1.18 + RM_PIXEL_NORMAL_OFFSET) and
    # REVERTED: LF_PERF went 7.82 -> 8.45 ms avg with 465 draw calls, over the
    # 8.3 ms / 440-draw-call gate. Shore fade + Fresnel + caustic sparkle stay.

    try_set(mat, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    try_set(mat, "two_sided", True)
    try_set(mat, "used_with_instanced_static_meshes", True)
    mel.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    log("M_Water_Tex animated water material built (shore fade + Fresnel + depth colour + caustic sparkle)")
    return mat


def _pond_origin():
    """Pond XY in world cm: the spawned LF_Pond actor if present, else POND_XY."""
    if _POND_ORIGIN[0] is not None:
        return float(_POND_ORIGIN[0]), float(_POND_ORIGIN[1])
    return float(POND_XY[0]), float(POND_XY[1])


def spawn_water_plane():
    """Place the 28 m natural-shoreline pond at POND_XY inside the recessed basin hollow."""
    mesh = unreal.EditorAssetLibrary.load_asset("/Game/Art/Meshes/SM_WaterPlane")
    mat = unreal.EditorAssetLibrary.load_asset(f"{MAT_DIR}/M_Water_Tex")
    if mesh is None or mat is None:
        log("WARN water plane skipped (mesh or material missing)")
        return None
    actor = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.StaticMeshActor, unreal.Vector(POND_XY[0], POND_XY[1], POND_Z),
        unreal.Rotator(0, 0, 0))
    if actor is None:
        return None
    actor.set_actor_label("LF_Pond")
    smc = actor.static_mesh_component
    smc.set_mobility(unreal.ComponentMobility.STATIC)
    smc.set_static_mesh(mesh)
    smc.set_material(0, mat)
    try_set(smc, "cast_shadow", False)
    smc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    # Capture the actor's ACTUAL world transform: every pond-derived placement and the
    # terrain wet mask read this back through _pond_origin().
    loc = actor.get_actor_location()
    _POND_ORIGIN[0] = loc.x
    _POND_ORIGIN[1] = loc.y
    log(f"Pond placed at ({loc.x:.0f}, {loc.y:.0f}, {loc.z:.0f}) in recessed basin hollow")
    return actor


def make_dust_material():
    """M_Dust_Tex: delicate low-opacity unlit dust mote (never bright floating cards)."""
    _recreate_asset(f"{MAT_DIR}/M_Dust_Tex")
    tex = unreal.EditorAssetLibrary.load_asset("/Game/Art/Textures/T_Dust")
    if tex is None:
        return None
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    mat = tools.create_asset("M_Dust_Tex", MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    try_set(mat, "used_with_instanced_static_meshes", True)
    mel = unreal.MaterialEditingLibrary
    ts = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -600, 0)
    ts.set_editor_property("texture", tex)
    try_set(ts, "sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)

    dim = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -600, 180)
    dim.set_editor_property("r", 0.42)
    em_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -340, 0)
    link(ts, "RGB", em_mul, "A")
    link(dim, "", em_mul, "B")
    mel.connect_material_property(em_mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    # Time-varying soft fade: each mote pulses gently so the field breathes instead of
    # sitting as static cards (cost: one sine + multiply on a 90-instance ISM).
    op_scale = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -600, 280)
    op_scale.set_editor_property("r", 0.34)
    op_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -340, 220)
    link(ts, "A", op_mul, "A")
    link(op_scale, "", op_mul, "B")
    pulse_t = mel.create_material_expression(mat, unreal.MaterialExpressionTime, -600, 360)
    pulse_f = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -600, 420)
    pulse_f.set_editor_property("r", 0.55)
    pulse_m = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -440, 380)
    link(pulse_t, "", pulse_m, "A")
    link(pulse_f, "", pulse_m, "B")
    pulse_s = mel.create_material_expression(mat, unreal.MaterialExpressionSine, -300, 380)
    link(pulse_m, "", pulse_s, "")
    pulse_hi = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 460)
    # 0.42*sin + 0.58 keeps the pulse in [0.16, 1.0]; a raw 0.84*sin + 0.16 swings to
    # negative opacity (motes vanish for half the period).
    pulse_hi.set_editor_property("r", 0.42)
    pulse_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -140, 380)
    link(pulse_s, "", pulse_mul, "A")
    link(pulse_hi, "", pulse_mul, "B")
    pulse_add = mel.create_material_expression(mat, unreal.MaterialExpressionAdd, 20, 380)
    link(pulse_mul, "", pulse_add, "A")
    pulse_one = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, 20, 460)
    pulse_one.set_editor_property("r", 0.58)
    link(pulse_one, "", pulse_add, "B")
    op_final = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, 180, 240)
    link(op_mul, "", op_final, "A")
    link(pulse_add, "", op_final, "B")
    # Weather-VFX depth: fade motes out as they pass very close to the lens (a card
    # crossing the camera popped as a bright bloom) using PixelDepth over a 60..260 cm
    # ramp. normalised BEFORE the multiply so it can never overshoot.
    pdep = mel.create_material_expression(mat, unreal.MaterialExpressionPixelDepth, 180, 620)
    pd_lo = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, 180, 700)
    pd_lo.set_editor_property("r", 60.0)
    pd_span = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, 180, 760)
    pd_span.set_editor_property("r", 1.0 / 200.0)
    pd_sub = mel.create_material_expression(mat, unreal.MaterialExpressionSubtract, 320, 640)
    link(pdep, "", pd_sub, "A")
    link(pd_lo, "", pd_sub, "B")
    pd_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, 460, 660)
    link(pd_sub, "", pd_mul, "A")
    link(pd_span, "", pd_mul, "B")
    pd_sat = mel.create_material_expression(mat, unreal.MaterialExpressionSaturate, 600, 660)
    link(pd_mul, "", pd_sat, "")
    op_depth = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, 740, 380)
    link(op_final, "", op_depth, "A")
    link(pd_sat, "", op_depth, "B")
    mel.connect_material_property(op_depth, "", unreal.MaterialProperty.MP_OPACITY)

    try_set(mat, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    try_set(mat, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    try_set(mat, "two_sided", True)
    mel.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    log("M_Dust_Tex soft mote material built")
    return mat


def make_rain_material():
    """M_Rain_Tex: unlit translucent rain-streak card (T_Rain streak alpha, cool pale emissive).

    Adds a vertical brightness taper along the streak UV (V axis) so raindrops read as
    motion-blurred streaks with a brighter leading tip, plus a subtle sparkle flicker.
    """
    _recreate_asset(f"{MAT_DIR}/M_Rain_Tex")
    tex = unreal.EditorAssetLibrary.load_asset("/Game/Art/Textures/T_Rain")
    if tex is None:
        log("WARN T_Rain missing; rain material skipped")
        return None
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    mat = tools.create_asset("M_Rain_Tex", MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    try_set(mat, "used_with_instanced_static_meshes", True)
    mel = unreal.MaterialEditingLibrary
    ts = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -600, 0)
    ts.set_editor_property("texture", tex)
    try_set(ts, "sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    dim = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -600, 180)
    dim.set_editor_property("r", 0.68)
    em_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -340, 0)
    link(ts, "RGB", em_mul, "A")
    link(dim, "", em_mul, "B")
    mel.connect_material_property(em_mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    op_scale = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -600, 280)
    op_scale.set_editor_property("r", 0.62)
    op_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -340, 220)
    link(ts, "A", op_mul, "A")
    link(op_scale, "", op_mul, "B")

    # Leading-tip highlight: sample the streak's own V coordinate and bias brightness toward
    # the bottom of the card (v near 1) so drops read directionally as they fall.
    tc_r = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -600, 360)
    v_mask = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -440, 360)
    try_set(v_mask, "r", False)
    try_set(v_mask, "g", True)
    try_set(v_mask, "b", False)
    try_set(v_mask, "a", False)
    link(tc_r, "", v_mask, "")
    tip_gain = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -440, 460)
    tip_gain.set_editor_property("r", 0.40)
    tip_mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -280, 380)
    link(v_mask, "", tip_mul, "A")
    link(tip_gain, "", tip_mul, "B")
    tip_base = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -280, 460)
    tip_base.set_editor_property("r", 0.60)
    tip_add = mel.create_material_expression(mat, unreal.MaterialExpressionAdd, -120, 380)
    link(tip_mul, "", tip_add, "A")
    link(tip_base, "", tip_add, "B")
    op_final = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, 40, 240)
    link(op_mul, "", op_final, "A")
    link(tip_add, "", op_final, "B")
    mel.connect_material_property(op_final, "", unreal.MaterialProperty.MP_OPACITY)
    try_set(mat, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    try_set(mat, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    try_set(mat, "two_sided", True)
    mel.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    log("M_Rain_Tex rain streak material built (unlit, translucent, two-sided, tip-weighted)")
    return mat


def make_stars_material():
    _recreate_asset(f"{MAT_DIR}/M_Stars_Tex")
    tex = unreal.EditorAssetLibrary.load_asset("/Game/Art/Textures/T_Stars")
    if tex is None:
        return None
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    mat = tools.create_asset("M_Stars_Tex", MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    mel = unreal.MaterialEditingLibrary
    ts = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -500, 0)
    ts.set_editor_property("texture", tex)
    try_set(ts, "sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    floor = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -500, 180)
    floor.constant = unreal.LinearColor(0.008, 0.014, 0.032, 1.0)
    add = mel.create_material_expression(mat, unreal.MaterialExpressionAdd, -260, 0)
    link(ts, "RGB", add, "A")
    link(floor, "", add, "B")
    mel.connect_material_property(add, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    try_set(mat, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    try_set(mat, "two_sided", True)
    try_set(mat, "is_sky", True)
    try_set(mat, "used_with_instanced_static_meshes", True)
    mel.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    log("M_Stars_Tex sky material built")
    return mat


def spawn_star_dome():
    """Place pinpoint star dome at radius 2200 m (outside distant mountains & fog cutoff)."""
    mesh = unreal.EditorAssetLibrary.load_asset("/Game/Art/Meshes/SM_StarDome")
    mat = unreal.EditorAssetLibrary.load_asset(f"{MAT_DIR}/M_Stars_Tex")
    if mesh is None or mat is None:
        return None
    actor = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.StaticMeshActor, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
    if actor is None:
        return None
    actor.set_actor_label("LF_StarDome")
    try_set(actor, "tags", ["LF_Stars"])
    actor.set_actor_scale3d(unreal.Vector(2200.0, 2200.0, 2200.0))
    smc = actor.static_mesh_component
    smc.set_mobility(unreal.ComponentMobility.MOVABLE)
    smc.set_static_mesh(mesh)
    smc.set_material(0, mat)
    try_set(smc, "cast_shadow", False)
    smc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    log("Star dome placed (radius 2200 m)")
    return actor


def spawn_terrain():
    mesh = unreal.EditorAssetLibrary.load_asset("/Game/Art/Meshes/SM_BasinTerrain")
    if mesh is None:
        return None
    actor = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.StaticMeshActor, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
    if actor is None:
        return None
    actor.set_actor_label("LF_Terrain")
    smc = actor.static_mesh_component
    smc.set_mobility(unreal.ComponentMobility.STATIC)
    smc.set_static_mesh(mesh)
    mat = unreal.EditorAssetLibrary.load_asset(f"{MAT_DIR}/M_Terrain")
    if mat:
        smc.set_material(0, mat)
    log("Terrain actor placed (SM_BasinTerrain, M_Terrain)")
    return actor


def spawn_distant_mountains():
    mesh = unreal.EditorAssetLibrary.load_asset("/Game/Art/Meshes/SM_DistantMountains")
    mat = unreal.EditorAssetLibrary.load_asset(f"{MAT_DIR}/M_DistantRock_Tex")
    if mesh is None:
        return None
    actor = unreal.EditorLevelLibrary.spawn_actor_from_class(
        unreal.StaticMeshActor, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
    if actor is None:
        return None
    actor.set_actor_label("LF_DistantMountains")
    smc = actor.static_mesh_component
    smc.set_mobility(unreal.ComponentMobility.STATIC)
    smc.set_static_mesh(mesh)
    if mat:
        smc.set_material(0, mat)
    smc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    log("Distant mountains placed (SM_DistantMountains)")
    return actor


def spawn_hero_landmarks():
    """Place monumental crystal spires, alien ruins, rim cliff walls, pond canopy arch, and shore rocks."""
    placements = [
        ("LF_HeroCrystalSpire_NW", "/Game/Art/Meshes/SM_HeroCrystalSpire",
         unreal.Vector(-18500.0, 14500.0, 1180.0), unreal.Rotator(0.0, -32.0, 0.0), (1.35, 1.35, 1.35), True),
        ("LF_HeroCrystalSpire_SE", "/Game/Art/Meshes/SM_HeroCrystalSpire",
         unreal.Vector(21000.0, 16500.0, 1450.0), unreal.Rotator(0.0, 148.0, 0.0), (0.92, 0.92, 0.92), True),
        ("LF_AlienRuinArch_East", "/Game/Art/Meshes/SM_AlienRuinArch",
         unreal.Vector(15200.0, -11800.0, 620.0), unreal.Rotator(0.0, -138.0, 0.0), (1.15, 1.15, 1.15), True),
        ("LF_HangingVineArch_Pond", "/Game/Art/Meshes/SM_HangingVineArch",
         unreal.Vector(4150.0, 6150.0, -10.0), unreal.Rotator(0.0, 18.0, 0.0), (1.25, 1.25, 1.20), False),
        ("LF_FallenLog_PondW", "/Game/Art/Meshes/SM_FallenLog",
         unreal.Vector(2950.0, 7420.0, -8.0), unreal.Rotator(2.0, 28.0, -1.5), (1.15, 1.15, 1.15), False),
        ("LF_FallenLog_PondNE", "/Game/Art/Meshes/SM_FallenLog",
         unreal.Vector(5750.0, 9050.0, -6.0), unreal.Rotator(-1.5, 134.0, 2.0), (1.05, 1.05, 1.05), False),
        ("LF_FallenLog_GroveS", "/Game/Art/Meshes/SM_FallenLog",
         unreal.Vector(-4600.0, -5200.0, -4.0), unreal.Rotator(0.0, -52.0, 0.0), (1.20, 1.20, 1.20), False),
    ]

    # 8 monumental stratified cliff buttresses ringing the outer basin rim.
    cliff_angles_deg = [18, 62, 112, 158, 204, 248, 294, 338]
    for idx, deg in enumerate(cliff_angles_deg):
        rad = math.radians(deg)
        dist = 27800.0 + (idx % 3) * 1400.0
        cx = math.cos(rad) * dist
        cy = math.sin(rad) * dist
        cz = 950.0 + (idx % 2) * 380.0
        sx = 1.65 + (idx % 3) * 0.25
        sz = 1.45 + ((idx + 1) % 3) * 0.30
        placements.append((
            f"LF_RimCliff_{idx:02d}",
            "/Game/Art/Meshes/SM_CliffWall",
            unreal.Vector(cx, cy, cz),
            unreal.Rotator(0.0, deg + 90.0, 0.0),
            (sx, sx * 0.9, sz),
            True,
        ))

    # 10 wet moss-capped boulder shelves organically ringing LF_Pond.
    pond_cx, pond_cy = _pond_origin()
    for idx in range(10):
        ang = math.radians(idx * 36.0 + 14.0)
        pr = POND_SHORE_RING_CM + (idx % 3) * 180.0
        sx = pond_cx + math.cos(ang) * pr
        sy = pond_cy + math.sin(ang) * pr
        sc = 0.85 + (idx % 4) * 0.18
        placements.append((
            f"LF_PondShore_{idx:02d}",
            "/Game/Art/Meshes/SM_ShoreRocks",
            unreal.Vector(sx, sy, -38.0),
            unreal.Rotator(0.0, idx * 36.0 + 98.0, 0.0),
            (sc, sc * 0.95, sc * 0.85),
            False,
        ))

    count = 0
    for label, mesh_path, loc, rot, scale, block_coll in placements:
        mesh = unreal.EditorAssetLibrary.load_asset(mesh_path)
        if mesh is None:
            continue
        actor = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.StaticMeshActor, loc, rot)
        if actor is None:
            continue
        actor.set_actor_label(label)
        actor.set_actor_scale3d(unreal.Vector(scale[0], scale[1], scale[2]))
        smc = actor.static_mesh_component
        smc.set_mobility(unreal.ComponentMobility.STATIC)
        smc.set_static_mesh(mesh)
        if not block_coll:
            smc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        count += 1
    # 3 new species from blender-assets (SM_AlienTreeB, SM_FernTree, SM_FallenBranch) are not in
    # LFBlockoutGenerator's HISM list, so anchor them at authored grove positions in the level:
    # near the pond/mossy grove, the north grove and the east grove, clear of spawn/pond clearances.
    # NOTE: pond clearance is measured against the *wobbly* SM_WaterPlane outline
    # (R = 28 m * (1 + 0.12 sin(3a+0.4) + 0.07 cos(5a-0.9))), not a 26 m circle â€” the
    # outline reaches ~33 m at some bearings. Coordinates below were verified to sit at
    # least 900 cm outside the actual water edge and on flat Z=0 playable floor.
    new_species = [
        ("LF_AlienTreeB_PondE", "/Game/Art/Meshes/SM_AlienTreeB",
         unreal.Vector(6836.0, 10496.0, 0.0), 72.0, 1.45),
        ("LF_AlienTreeB_PondW", "/Game/Art/Meshes/SM_AlienTreeB",
         unreal.Vector(1562.0, 10559.0, 0.0), 215.0, 1.35),
        ("LF_AlienTreeB_NorthGrove", "/Game/Art/Meshes/SM_AlienTreeB",
         unreal.Vector(-1100.0, 15400.0, 0.0), 140.0, 1.40),
        ("LF_AlienTreeB_EastGrove", "/Game/Art/Meshes/SM_AlienTreeB",
         unreal.Vector(11800.0, -1900.0, 0.0), 300.0, 1.30),
        ("LF_FernTree_PondNE", "/Game/Art/Meshes/SM_FernTree",
         unreal.Vector(8580.0, 8742.0, 0.0), 35.0, 1.35),
        ("LF_FernTree_PondSW", "/Game/Art/Meshes/SM_FernTree",
         unreal.Vector(1700.0, 6600.0, 0.0), 190.0, 1.40),
        ("LF_FernTree_BasinSW", "/Game/Art/Meshes/SM_FernTree",
         unreal.Vector(-6200.0, 7700.0, 0.0), 80.0, 1.35),
        ("LF_FernTree_BasinEast", "/Game/Art/Meshes/SM_FernTree",
         unreal.Vector(9600.0, -5600.0, 0.0), 250.0, 1.25),
        ("LF_FallenBranch_PondN", "/Game/Art/Meshes/SM_FallenBranch",
         unreal.Vector(5200.0, 11100.0, 0.0), 44.0, 1.15),
        ("LF_FallenBranch_GroveE", "/Game/Art/Meshes/SM_FallenBranch",
         unreal.Vector(9100.0, -2600.0, 0.0), 165.0, 1.20),
        ("LF_FallenBranch_GroveNW", "/Game/Art/Meshes/SM_FallenBranch",
         unreal.Vector(-7600.0, 8600.0, 0.0), 310.0, 1.25),
        # Extra pond-approach cluster so the new species read clearly from the player path.
        ("LF_AlienTreeB_PondApproach", "/Game/Art/Meshes/SM_AlienTreeB",
         unreal.Vector(6351.0, 4510.0, 0.0), 20.0, 1.30),
        ("LF_FernTree_PondApproach", "/Game/Art/Meshes/SM_FernTree",
         unreal.Vector(1994.0, 4898.0, 0.0), 120.0, 1.30),
        ("LF_FallenBranch_PondApproach", "/Game/Art/Meshes/SM_FallenBranch",
         unreal.Vector(4703.0, 3937.0, 0.0), 250.0, 1.30),
        # Cycle 5 ecological richness: extra inner-basin clusters, all >= 900 cm outside the
        # real wobbly water outline and >= 1000 cm from the spawn pad.
        ("LF_AlienTreeB_WestGrove", "/Game/Art/Meshes/SM_AlienTreeB",
         unreal.Vector(-3900.0, 7200.0, 0.0), 255.0, 1.25),
        ("LF_AlienTreeB_SouthEast", "/Game/Art/Meshes/SM_AlienTreeB",
         unreal.Vector(3900.0, -4600.0, 0.0), 95.0, 1.32),
        ("LF_FernTree_PondEast", "/Game/Art/Meshes/SM_FernTree",
         unreal.Vector(7018.0, 5642.0, 0.0), 300.0, 1.35),
        ("LF_FernTree_NorthWest", "/Game/Art/Meshes/SM_FernTree",
         unreal.Vector(-2800.0, 9300.0, 0.0), 310.0, 1.30),
        ("LF_FallenBranch_PondNorth", "/Game/Art/Meshes/SM_FallenBranch",
         unreal.Vector(697.0, 8786.0, 0.0), 15.0, 1.15),
        ("LF_FallenBranch_SouthEast", "/Game/Art/Meshes/SM_FallenBranch",
         unreal.Vector(5200.0, 4200.0, 0.0), 205.0, 1.18),
        ("LF_FallenBranch_SouthWest", "/Game/Art/Meshes/SM_FallenBranch",
         unreal.Vector(-5200.0, -3100.0, 0.0), 60.0, 1.10),
    ]
    for label, mesh_path, loc, yaw, scale in new_species:
        mesh = unreal.EditorAssetLibrary.load_asset(mesh_path)
        if mesh is None:
            continue
        # Sample terrain height from the heightfield mesh bounds via a line trace is not available
        # here; the playable basin floor (r <= 205 m) sits at Z=0 except the pond hollow, and the
        # placements above avoid the pond recess.
        actor = unreal.EditorLevelLibrary.spawn_actor_from_class(
            unreal.StaticMeshActor, loc, unreal.Rotator(0.0, yaw, 0.0))
        if actor is None:
            continue
        actor.set_actor_label(label)
        actor.set_actor_scale3d(unreal.Vector(scale, scale, scale))
        smc = actor.static_mesh_component
        smc.set_mobility(unreal.ComponentMobility.STATIC)
        smc.set_static_mesh(mesh)
        count += 1

    log(f"Hero landmarks, rim cliffs & pond ecosystem placed ({count} actors)")


def spawn_landmark_lights():
    """Place subtle volumetric fill point lights at crystal spires, alien ruins, and pond."""
    pond_cx, pond_cy = _pond_origin()
    lights = [
        ("LF_Light_CrystalSpireNW", unreal.Vector(-18200.0, 14650.0, 2150.0),
         unreal.Color(r=110, g=210, b=255, a=255), 32000.0, 4800.0, 4.2),
        ("LF_Light_CrystalSpireSE", unreal.Vector(20900.0, 16450.0, 2100.0),
         unreal.Color(r=150, g=130, b=255, a=255), 24000.0, 3800.0, 3.6),
        ("LF_Light_AlienRuinArch", unreal.Vector(15200.0, -11800.0, 960.0),
         unreal.Color(r=72, g=224, b=242, a=255), 11000.0, 1900.0, 2.4),
        ("LF_Light_PondBioGlow", unreal.Vector(pond_cx, pond_cy, POND_BIOGLOW_Z),
         unreal.Color(r=64, g=225, b=210, a=255), 8500.0, 2500.0, 1.8),
    ]
    placed = 0
    for label, loc, col, intensity, radius, vol_scatter in lights:
        actor = spawn(unreal.PointLight, loc, label=label)
        if actor is None:
            continue
        lc = component_of(actor, unreal.PointLightComponent) or getattr(actor, "light_component", None)
        if lc:
            lc.set_mobility(unreal.ComponentMobility.STATIONARY)
            try_set(lc, "intensity", intensity)
            try_set(lc, "light_color", col)
            try_set(lc, "attenuation_radius", radius)
            try_set(lc, "volumetric_scattering_intensity", vol_scatter)
            try_set(lc, "cast_shadows", False)
        placed += 1
    log(f"Volumetric landmark lights placed ({placed} lights)")


def component_of(actor, cls):
    try:
        return actor.get_component_by_class(cls)
    except Exception:  # noqa: BLE001
        return None


def build_environment():
    sa = spawn(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0), label="LF_SkyAtmosphere")
    if sa:
        sac = component_of(sa, unreal.SkyAtmosphereComponent)
        if sac:
            try_set(sac, "ground_albedo", unreal.Color(r=118, g=110, b=132, a=255))
            # Slightly stronger mie scattering for cool violet-grey aerial haze toward the rim.
            try_set(sac, "mie_scattering_scale", 0.0065)
            try_set(sac, "mie_anisotropy", 0.76)
            try_set(sac, "rayleigh_scattering_scale", 0.034)
            try_set(sac, "aerial_pespective_view_distance_scale", 1.35)
            try_set(sac, "height_fog_contribution", 1.0)

    sun = spawn(unreal.DirectionalLight, unreal.Vector(0, 0, 800),
                unreal.Rotator(pitch=-42.0, yaw=35.0, roll=0.0), "LF_Sun")
    if sun:
        lc = sun.light_component
        lc.set_mobility(unreal.ComponentMobility.MOVABLE)
        lc.set_intensity(11.0)
        try_set(lc, "atmosphere_sun_light", True)
        try_set(lc, "atmosphere_sun_light_index", 0)
        try_set(lc, "light_source_angle", 1.8)
        try_set(lc, "dynamic_shadow_distance_movable_light", 65000.0)
        try_set(lc, "volumetric_scattering_intensity", 1.45)
        try_set(lc, "use_temperature", False)
        try_set(lc, "light_color", unreal.Color(r=255, g=242, b=224, a=255))
        try_set(lc, "shadow_amount", 0.92)

    sky = spawn(unreal.SkyLight, unreal.Vector(0, 0, 500), label="LF_SkyLight")
    if sky:
        slc = sky.light_component
        slc.set_mobility(unreal.ComponentMobility.MOVABLE)
        slc.set_intensity(0.70)
        try_set(slc, "real_time_capture", True)
        try_set(slc, "cast_shadows", True)
        try_set(slc, "sky_distance_threshold", 300000.0)
        try_set(slc, "lower_hemisphere_is_black", True)

    cloud_cls = getattr(unreal, "VolumetricCloud", None)
    if cloud_cls is not None:
        cloud = spawn(cloud_cls, unreal.Vector(0, 0, 0), label="LF_VolumetricCloud")
        cc = component_of(cloud, unreal.VolumetricCloudComponent) if cloud and hasattr(unreal, "VolumetricCloudComponent") else None
        cloud_mat = None
        for p in ("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst",
                  "/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst"):
            cloud_mat = unreal.load_asset(p)
            if cloud_mat is not None:
                break
        if cc:
            if cloud_mat is not None:
                try_set(cc, "material", cloud_mat)
            try_set(cc, "layer_bottom_altitude", 0.8)
            try_set(cc, "layer_height", 4.5)
            try_set(cc, "tracing_max_distance", 220.0)

    fog = spawn(unreal.ExponentialHeightFog, unreal.Vector(0, 0, 0), label="LF_Fog")
    if fog:
        fc = component_of(fog, unreal.ExponentialHeightFogComponent) or getattr(fog, "component", None)
        if fc:
            try_set(fc, "fog_density", 0.013)
            try_set(fc, "fog_height_falloff", 0.16)
            try_set(fc, "fog_max_opacity", 0.68)
            try_set(fc, "start_distance", 550.0)
            # Reach 1.9 km so distant mountains pick up atmospheric depth while stars at 2.2 km stay crisp.
            try_set(fc, "fog_cutoff_distance", 190000.0)
            try_set(fc, "enable_volumetric_fog", True)
            try_set(fc, "volumetric_fog_scattering_distribution", 0.42)
            try_set(fc, "volumetric_fog_distance", 22000.0)
            try_set(fc, "volumetric_fog_extinction_scale", 0.48)
            try_set(fc, "volumetric_fog_albedo", unreal.Color(r=208, g=202, b=226, a=255))
            try_set(fc, "directional_inscattering_exponent", 6.0)
            try_set(fc, "directional_inscattering_start_distance", 4500.0)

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

        ov("auto_exposure_bias", -0.12)
        ov("bloom_intensity", 0.34)
        ov("bloom_threshold", 1.20)
        ov("ambient_occlusion_intensity", 0.95)
        ov("ambient_occlusion_radius", 260.0)
        ov("vignette_intensity", 0.28)
        ov("film_slope", 0.88)
        ov("film_toe", 0.46)
        ov("film_shoulder", 0.28)
        ov("color_saturation", unreal.Vector4(0.95, 0.95, 0.95, 1.0))
        ov("color_contrast", unreal.Vector4(1.12, 1.12, 1.12, 1.0))
        # Split-tone: subtle cool shadow gain, warm amber-gold highlight gain
        # (matches the reference palette without crushing night shadows).
        ov("color_gain_shadows", unreal.Vector4(0.99, 1.00, 1.02, 1.0))
        ov("color_gain_highlights", unreal.Vector4(1.03, 1.00, 0.96, 1.0))
        try_set(pp, "settings", s)


def main():
    _recreate_asset(f"{MAT_DIR}/M_Crystal")
    make_material("M_Ground", (0.16, 0.22, 0.10), 0.95)
    make_material("M_Rock", (0.32, 0.33, 0.35), 0.9)
    make_material("M_Trunk", (0.30, 0.19, 0.10), 0.9)
    make_material("M_Canopy", (0.10, 0.30, 0.12), 0.9)
    make_material("M_Crystal", (0.03, 0.38, 0.48), 0.35, emissive=(0.03, 0.42, 0.55))
    make_material("M_Grazer", (0.45, 0.38, 0.25), 0.95)
    make_material("M_Predator", (0.42, 0.12, 0.08), 0.85)

    # Forest canopy trees and saplings: lower roughness on bark for slight damp sheen, richer foliage tint.
    make_textured_material("M_Bark_Tex", "T_Bark_BC", "T_Bark_N", roughness=0.82, specular=0.30,
                           tint=(0.80, 0.78, 0.74))
    # Damp moss cap material for the mossy slots of SM_ShoreRocks / SM_HangingVineArch /
    # SM_FallenLog / SM_FallenBranch (those slots used to point at bare FBX placeholder
    # material instances, so the moss caps rendered as untextured grey).
    make_textured_material("M_Moss_Tex", "T_Moss_BC", "T_Moss_N", roughness=0.74, specular=0.30,
                           tint=(0.62, 0.78, 0.52))
    make_textured_material("M_Stone_Tex", "T_Rock_BC", "T_Rock_N", roughness=0.82, specular=0.34, tint=(0.92, 0.90, 0.94))
    make_textured_material("M_DistantRock_Tex", "T_Rock_BC", "T_Rock_N", roughness=0.92, specular=0.26,
                           tint=(0.62, 0.64, 0.78))
    # Cycle 10: warmer gold crystal body + stronger amber Fresnel rim / internal glow so the
    # faceted clusters read warm-gold (#C7925E..#F3DBA4 target) instead of neutral grey-pink.
    make_textured_material("M_Crystal_Tex", "T_Crystal_BC", "T_Crystal_N", roughness=0.24,
                           specular=0.48, emissive_gain=0.24, tint=(1.0, 0.68, 0.28), crystal=True,
                           mask_metal=True)
    # Cycle 10: deeper-green foliage tints (higher G:R ratio) for the dark saturated alien
    # canopy target (#14190B..#5C7141); previously the leaf/frond tints rendered khaki-olive.
    make_textured_material("M_Leaf_Tex", "T_Leaf_CL", None, roughness=0.50, specular=0.32,
                           masked=True, tint=(0.38, 0.72, 0.44), wind_amp=5.0, foliage_var=True)
    make_textured_material("M_Frond_Tex", "T_Frond_CL", None, roughness=0.48, specular=0.30,
                           masked=True, tint=(0.36, 0.68, 0.42), wind_amp=6.5, foliage_var=True)
    make_textured_material("M_Grass_Tex", "T_Grass_CL", None, roughness=0.50, specular=0.28,
                           masked=True, tint=(0.38, 0.68, 0.42), wind_amp=7.5, foliage_var=True)
    make_textured_material("M_BioFlora_Cap_Tex", "T_Crystal_BC", None, roughness=0.30, specular=0.50,
                           emissive_gain=0.55, tint=(0.16, 0.78, 0.70))
    make_textured_material("M_Suit_Tex", "T_Suit_BC", "T_Suit_N", roughness=0.48, specular=0.50,
                           metallic=0.28, mask_metal=True, breath_amp=0.75)
    make_textured_material("M_Suit_Dark_Tex", "T_Suit_BC", "T_Suit_N", roughness=0.66,
                           specular=0.36, tint=(0.30, 0.31, 0.34), metallic=0.42, mask_metal=True,
                           breath_amp=0.55)
    make_textured_material("M_Metal_Tex", "T_Metal_BC", "T_Metal_N", roughness=0.40, specular=0.60,
                           metallic=0.72, mask_metal=True)
    make_textured_material("M_Chitin_Tex", "T_Chitin_BC", "T_Chitin_N", roughness=0.54, specular=0.46,
                           metallic=0.30, mask_metal=True, breath_amp=0.65)
    make_textured_material("M_Obsidian_Tex", "T_Rock_BC", "T_Rock_N", roughness=0.20,
                           specular=0.62, tint=(0.24, 0.26, 0.32), metallic=0.30)
    # Wet shoreline/pond-rim rock variant (lower roughness ~0.35, darker wet albedo, stronger
    # specular) wired to SM_ShoreRocks rock slots and pond-rim props.
    make_textured_material("M_WetRock_Tex", "T_Rock_BC", "T_Rock_N", roughness=0.35, specular=0.62,
                           tint=(0.56, 0.58, 0.62), height_bc=True)
    # Trim / accent materials that light up the meshes' existing trim and status slots:
    # amber visor & workbench/vendor trim, cyan habitat status & beacon core, creature glands/eyes.
    make_textured_material("M_Trim_Amber_Tex", "T_Metal_BC", "T_Metal_N", roughness=0.30, specular=0.55,
                           tint=(1.0, 0.62, 0.18), emissive_gain=1.05, metallic=0.40, mask_metal=True)
    make_textured_material("M_Trim_Amber_Soft_Tex", "T_Suit_BC", "T_Suit_N", roughness=0.24, specular=0.55,
                           tint=(1.0, 0.56, 0.12), emissive_gain=0.85, metallic=0.10, mask_metal=True)
    make_textured_material("M_Trim_Cyan_Tex", "T_Crystal_BC", "T_Crystal_N", roughness=0.18, specular=0.55,
                           tint=(0.24, 0.86, 1.0), emissive_gain=1.40, crystal=True, mask_metal=True)
    make_textured_material("M_Trim_Gland_Tex", "T_Crystal_BC", None, roughness=0.22, specular=0.55,
                           tint=(0.18, 0.95, 0.86), emissive_gain=1.20)
    make_textured_material("M_Trim_Eye_Tex", "T_Crystal_BC", None, roughness=0.14, specular=0.55,
                           tint=(1.0, 0.28, 0.18), emissive_gain=1.45)
    make_textured_material("M_Trim_Rune_Tex", "T_Crystal_BC", None, roughness=0.20, specular=0.55,
                           tint=(0.20, 0.82, 0.94), emissive_gain=0.95)
    make_textured_material("M_Trim_Dark_Tex", "T_Metal_BC", "T_Metal_N", roughness=0.50, specular=0.45,
                           tint=(0.52, 0.55, 0.60), metallic=0.55, mask_metal=True)
    make_textured_material("M_Trim_Basalt_Tex", "T_Rock_BC", "T_Rock_N", roughness=0.86, specular=0.32,
                           tint=(0.50, 0.52, 0.58))
    apply_mesh_material_overrides()

    if unreal.EditorAssetLibrary.does_asset_exist(LEVEL_PATH):
        unreal.EditorAssetLibrary.delete_asset(LEVEL_PATH)
    ok = unreal.EditorLevelLibrary.new_level(LEVEL_PATH)
    unreal.log_warning(f"LF_LEVEL new_level={ok} path={LEVEL_PATH}")

    build_environment()
    make_dust_material()
    # make_water_material + spawn_water_plane run BEFORE the terrain so the terrain
    # wet mask (make_terrain_material) can read the spawned LF_Pond world origin.
    make_water_material()
    spawn_water_plane()
    make_terrain_material()
    spawn_terrain()
    spawn_distant_mountains()
    spawn_hero_landmarks()
    # NOTE: a non-instanced pond-rim understory scatter (grass/shrub/bioflora
    # StaticMeshActors) was trialled and REVERTED: even 10 actors added ~48 draw
    # calls (413 -> 461, gate 440) and ~23k prims. Clutter belongs in the
    # InstancedStaticMesh path (LFBlockoutGenerator), not one actor per tuft.
    spawn_landmark_lights()
    make_stars_material()
    spawn_star_dome()
    make_rain_material()

    spawn("/Script/LFWorld.LFBlockoutGenerator", unreal.Vector(0, 0, 0), label="LF_BlockoutGenerator")
    spawn("/Script/LFWorld.LFDayCycle", unreal.Vector(0, 0, 0), label="LF_DayCycle")
    spawn("/Script/LFWorld.LFWindDust", unreal.Vector(0, 0, 0), label="LF_WindDust")
    rain_actor = spawn("/Script/LFWorld.LFRainFX", unreal.Vector(0, 0, 0), label="LF_Rain")
    if rain_actor:
        try:
            rain_actor.set_editor_property("tags", ["LF_Rain"])
        except Exception as exc:  # noqa: BLE001
            log(f"WARN rain tag: {exc}")
    spawn(unreal.PlayerStart, unreal.Vector(0, 0, 250),
          unreal.Rotator(pitch=0.0, yaw=35.0, roll=0.0), "LF_PlayerStart")

    log(f"link() stats: ok={_LINK_STATS['ok']} optional_fallbacks={_LINK_STATS['optional_fallback']} "
        f"failed={_LINK_STATS['failed']}")
    if _LINK_STATS["failed"]:
        log("WARN LINK_FAILURES: " + "; ".join(_LINK_FAILURES[:40]))
    saved = unreal.EditorLevelLibrary.save_current_level()
    unreal.log_warning(f"LF_LEVEL_OK saved={saved} path={LEVEL_PATH}")


def _run():
    _backup_map()
    try:
        main()
    except Exception as exc:  # noqa: BLE001
        log(f"ERROR map build failed: {exc}")
        if _restore_map():
            log("Restored LandingBasin.umap from the safety backup")
        raise


_run()

