"""Generate THE LIVING FRONTIER's original blockout-replacement meshes in Blender.

Run headless:
    "C:\\Program Files\\Blender Foundation\\Blender 5.3\\blender.exe" --background --python Art/Source/generate_assets.py

Every mesh here is authored from primitives by this script: no third-party assets, no
licence obligations, fully reproducible from source. Output is FBX (meters -> centimetres,
so 1 Blender unit becomes 100 Unreal units), written to Art/Source/fbx.

Design intent (Documentation/ART_BIBLE.md): a weathered, bioluminescent frontier.
Hard-surface explorer gear in pale ceramic + amber; creatures with chitin plating and
glow glands; ferrite as angular violet crystal; flora in teal and rust.
"""

import bmesh
import math
import os
import random
import sys

import bpy
from mathutils import Euler, Vector

OUT_DIR = os.environ.get("LF_ART_OUT") or os.path.join(
    os.path.dirname(os.path.abspath(__file__)), "fbx"
)

# Deterministic output: the whole pipeline must be reproducible byte-for-byte in shape.
SEED = 20261226


def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.system = "METRIC"
    bpy.context.scene.unit_settings.scale_length = 1.0


def make_material(name, color, roughness=0.65, metallic=0.0, emission=None, emission_strength=3.0):
    """Principled BSDF material. UE's FBX importer turns these into material instances."""
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    if bsdf is None:
        return mat
    bsdf.inputs["Base Color"].default_value = (color[0], color[1], color[2], 1.0)
    bsdf.inputs["Roughness"].default_value = roughness
    bsdf.inputs["Metallic"].default_value = metallic
    if emission is not None:
        # Blender 4.x+ renamed the emission socket; support both spellings.
        for socket in ("Emission Color", "Emission"):
            if socket in bsdf.inputs:
                bsdf.inputs[socket].default_value = (emission[0], emission[1], emission[2], 1.0)
                break
        if "Emission Strength" in bsdf.inputs:
            bsdf.inputs["Emission Strength"].default_value = emission_strength
    return mat


# --- primitive helpers -------------------------------------------------------
# These build into one shared bmesh rather than using bpy.ops, so the result is a
# single clean object with no leftover operator state.


def bm_box(bm, size, loc=(0, 0, 0), rot=(0, 0, 0), taper=None):
    """Axis-aligned box, optionally tapered along +Z (taper = top scale factor)."""
    sx, sy, sz = (size[0] / 2, size[1] / 2, size[2] / 2)
    verts = []
    for z in (-sz, sz):
        s = 1.0 if (z < 0 or taper is None) else taper
        for x, y in ((-sx * s, -sy * s), (sx * s, -sy * s), (sx * s, sy * s), (-sx * s, sy * s)):
            verts.append(bm.verts.new((x, y, z)))
    bm.verts.ensure_lookup_table()
    faces = [
        (0, 1, 2, 3),  # bottom
        (7, 6, 5, 4),  # top
        (0, 4, 5, 1),
        (1, 5, 6, 2),
        (2, 6, 7, 3),
        (3, 7, 4, 0),
    ]
    made = [bm.faces.new([verts[i] for i in f]) for f in faces]
    _place(verts, loc, rot)
    return made


def bm_cyl(bm, radius, depth, loc=(0, 0, 0), rot=(0, 0, 0), segments=12, radius_top=None):
    radius_top = radius if radius_top is None else radius_top
    verts_lo, verts_hi = [], []
    for i in range(segments):
        a = 2 * math.pi * i / segments
        verts_lo.append(bm.verts.new((math.cos(a) * radius, math.sin(a) * radius, -depth / 2)))
        verts_hi.append(bm.verts.new((math.cos(a) * radius_top, math.sin(a) * radius_top, depth / 2)))
    bm.verts.ensure_lookup_table()
    made = [bm.faces.new(list(reversed(verts_lo))), bm.faces.new(verts_hi)]
    for i in range(segments):
        j = (i + 1) % segments
        made.append(bm.faces.new([verts_lo[i], verts_lo[j], verts_hi[j], verts_hi[i]]))
    _place(verts_lo + verts_hi, loc, rot)
    return made


def bm_sphere(bm, radius, loc=(0, 0, 0), rot=(0, 0, 0), subdiv=2, scale=(1, 1, 1)):
    tmp = bmesh.new()
    bmesh.ops.create_icosphere(tmp, subdivisions=subdiv, radius=radius)
    for v in tmp.verts:
        v.co.x *= scale[0]
        v.co.y *= scale[1]
        v.co.z *= scale[2]
    _place(tmp.verts, loc, rot)
    made = _append(bm, tmp)
    tmp.free()
    return made


def _place(verts, loc, rot):
    e = Euler(rot, "XYZ")
    for v in verts:
        v.co.rotate(e)
        v.co += Vector(loc)


def _append(dst, src):
    """Copy src bmesh geometry into dst, preserving material slot indices.

    Returns the new faces so callers can assign them a material slot.
    """
    vmap = {}
    for v in src.verts:
        vmap[v] = dst.verts.new(v.co)
    dst.verts.ensure_lookup_table()
    made = []
    for f in src.faces:
        try:
            nf = dst.faces.new([vmap[v] for v in f.verts])
            nf.material_index = f.material_index
            made.append(nf)
        except ValueError:
            pass  # duplicate face from overlapping primitives
    return made


def finish(name, bm, materials, shade_smooth_angle=None):
    """Turn a bmesh into a scene object with materials, then reference it for export."""
    mesh = bpy.data.meshes.new(name)
    bm.normal_update()
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    for m in materials:
        obj.data.materials.append(m)
    if shade_smooth_angle is not None:
        for poly in obj.data.polygons:
            poly.use_smooth = True
        mod = obj.modifiers.new("Smooth", "SMOOTH_BY_ANGLE") if hasattr(bpy.types, "SmoothByAngleModifier") else None
        if mod is not None:
            mod["Input_1"] = shade_smooth_angle
    return obj


def assign(mat_index, faces):
    for f in faces:
        f.material_index = mat_index


# --- asset builders ----------------------------------------------------------


def build_explorer():
    """Field explorer: pale ceramic suit, amber visor, life-support pack."""
    ceramic = make_material("M_Explorer_Suit", (0.82, 0.80, 0.74), roughness=0.55)
    dark = make_material("M_Explorer_Under", (0.10, 0.11, 0.13), roughness=0.75)
    amber = make_material("M_Explorer_Visor", (0.95, 0.60, 0.10), roughness=0.15,
                          metallic=0.4, emission=(1.0, 0.55, 0.08), emission_strength=1.2)
    bm = bmesh.new()

    # Torso + hips: a tapered chest reads as a suit rather than a crate.
    assign(0, bm_box(bm, (0.52, 0.32, 0.62), loc=(0, 0, 1.24), taper=1.12))
    assign(1, bm_box(bm, (0.42, 0.28, 0.20), loc=(0, 0, 0.90)))

    # Head: helmet sphere with a visor band across the front (-Y is forward).
    bm_sphere(bm, 0.17, loc=(0, 0, 1.72), subdiv=2, scale=(1.0, 1.05, 1.1))
    assign(2, bm_box(bm, (0.24, 0.06, 0.10), loc=(0, -0.15, 1.72)))

    # Shoulders / arms.
    for side in (-1, 1):
        assign(0, bm_sphere(bm, 0.11, loc=(side * 0.30, 0, 1.46), subdiv=1))
        assign(0, bm_cyl(bm, 0.075, 0.34, loc=(side * 0.33, 0, 1.28), segments=8))
        assign(1, bm_cyl(bm, 0.070, 0.32, loc=(side * 0.35, 0, 0.98), segments=8))
        assign(1, bm_sphere(bm, 0.075, loc=(side * 0.35, 0, 0.80), subdiv=1))

        # Legs.
        assign(0, bm_cyl(bm, 0.105, 0.40, loc=(side * 0.14, 0, 0.66), segments=8))
        assign(1, bm_cyl(bm, 0.090, 0.38, loc=(side * 0.14, 0, 0.30), segments=8))
        assign(1, bm_box(bm, (0.15, 0.28, 0.10), loc=(side * 0.14, -0.04, 0.06)))

    # Life-support pack.
    assign(1, bm_box(bm, (0.34, 0.16, 0.42), loc=(0, 0.24, 1.28)))
    assign(2, bm_cyl(bm, 0.045, 0.10, loc=(-0.10, 0.33, 1.42), rot=(math.pi / 2, 0, 0), segments=8))
    assign(2, bm_cyl(bm, 0.045, 0.10, loc=(0.10, 0.33, 1.42), rot=(math.pi / 2, 0, 0), segments=8))

    return finish("SM_Explorer", bm, [ceramic, dark, amber], shade_smooth_angle=math.radians(40))


def build_grazer():
    """Grazer: rounded chitin body on four legs, small head, bioluminescent back plates."""
    chitin = make_material("M_Grazer_Chitin", (0.30, 0.36, 0.30), roughness=0.7)
    belly = make_material("M_Grazer_Belly", (0.52, 0.54, 0.44), roughness=0.8)
    glow = make_material("M_Grazer_Glow", (0.25, 0.95, 0.85), roughness=0.3,
                         emission=(0.20, 1.0, 0.85), emission_strength=1.3)
    bm = bmesh.new()

    # Body: long in -Y (forward), so the creature faces the same way as the pawn.
    bm_sphere(bm, 0.48, loc=(0, 0, 0.92), subdiv=2, scale=(0.82, 1.35, 0.78))
    assign(1, bm_sphere(bm, 0.30, loc=(0, -0.02, 0.72), subdiv=1, scale=(0.75, 1.1, 0.55)))

    # Head and snout.
    bm_sphere(bm, 0.20, loc=(0, -0.70, 1.05), subdiv=2, scale=(0.85, 1.0, 0.9))
    assign(0, bm_cyl(bm, 0.09, 0.22, loc=(0, -0.86, 0.98), rot=(math.pi / 2, 0, 0), segments=8, radius_top=0.05))
    for side in (-1, 1):
        assign(2, bm_sphere(bm, 0.035, loc=(side * 0.13, -0.82, 1.10), subdiv=1))

    # Four legs.
    for side in (-1, 1):
        for fy in (-0.34, 0.36):
            assign(0, bm_cyl(bm, 0.085, 0.46, loc=(side * 0.28, fy, 0.56), segments=7, radius_top=0.065))
            assign(1, bm_cyl(bm, 0.065, 0.34, loc=(side * 0.30, fy, 0.20), segments=7, radius_top=0.05))
            assign(1, bm_sphere(bm, 0.08, loc=(side * 0.30, fy, 0.06), subdiv=1, scale=(1, 1.2, 0.6)))

    # Back plates: the bioluminescent signature.
    for i, fy in enumerate((-0.30, 0.0, 0.30)):
        assign(2, bm_box(bm, (0.10, 0.22, 0.06), loc=(0, fy, 1.30), rot=(0.12, 0, 0)))

    # Tail.
    assign(0, bm_cyl(bm, 0.07, 0.40, loc=(0, 0.68, 1.02), rot=(math.radians(75), 0, 0), segments=6, radius_top=0.03))

    return finish("SM_Grazer", bm, [chitin, belly, glow], shade_smooth_angle=math.radians(50))


def build_predator():
    """Predator: lean, plated, forward-hunched, with dorsal spines."""
    plate = make_material("M_Predator_Plate", (0.22, 0.13, 0.16), roughness=0.5, metallic=0.15)
    hide = make_material("M_Predator_Hide", (0.10, 0.09, 0.11), roughness=0.8)
    eye = make_material("M_Predator_Eye", (1.0, 0.30, 0.20), roughness=0.2,
                        emission=(1.0, 0.20, 0.10), emission_strength=1.6)
    bm = bmesh.new()

    # Hunched torso, leaning forward.
    assign(0, bm_box(bm, (0.46, 0.72, 0.42), loc=(0, 0, 1.06), rot=(math.radians(-12), 0, 0), taper=0.8))
    assign(1, bm_sphere(bm, 0.26, loc=(0, -0.10, 0.94), subdiv=1, scale=(0.9, 1.3, 0.8)))

    # Head: wedge with a jaw, low and forward.
    assign(0, bm_box(bm, (0.26, 0.34, 0.22), loc=(0, -0.52, 1.16), rot=(math.radians(8), 0, 0), taper=0.75))
    assign(1, bm_box(bm, (0.20, 0.26, 0.09), loc=(0, -0.60, 1.03)))
    for side in (-1, 1):
        assign(2, bm_sphere(bm, 0.045, loc=(side * 0.10, -0.66, 1.20), subdiv=1))

    # Dorsal spines.
    for i in range(5):
        y = 0.28 - i * 0.17
        h = 0.26 - i * 0.025
        assign(0, bm_cyl(bm, 0.05, h, loc=(0, y, 1.32 + h * 0.2), rot=(math.radians(-20), 0, 0),
                          segments=4, radius_top=0.005))

    # Limbs: long forelimbs, digitigrade hind legs.
    for side in (-1, 1):
        assign(1, bm_cyl(bm, 0.085, 0.50, loc=(side * 0.26, -0.26, 0.86), rot=(math.radians(18), 0, 0), segments=7))
        assign(0, bm_cyl(bm, 0.07, 0.42, loc=(side * 0.26, -0.44, 0.52), rot=(math.radians(-10), 0, 0), segments=7))
        assign(1, bm_box(bm, (0.14, 0.24, 0.08), loc=(side * 0.26, -0.52, 0.30)))

        assign(0, bm_cyl(bm, 0.10, 0.46, loc=(side * 0.28, 0.30, 0.70), segments=7))
        assign(1, bm_cyl(bm, 0.075, 0.40, loc=(side * 0.28, 0.34, 0.30), segments=7))
        assign(1, bm_box(bm, (0.13, 0.26, 0.08), loc=(side * 0.28, 0.30, 0.06)))

    # Tail.
    assign(1, bm_cyl(bm, 0.08, 0.70, loc=(0, 0.62, 1.02), rot=(math.radians(80), 0, 0), segments=6, radius_top=0.02))

    return finish("SM_Predator", bm, [plate, hide, eye], shade_smooth_angle=math.radians(45))


def build_ferrite_cluster():
    """Ferrite deposit: angular violet crystal shards, the game's core resource."""
    crystal = make_material("M_Ferrite_Crystal", (0.34, 0.20, 0.72), roughness=0.16, metallic=0.25,
                            emission=(0.26, 0.12, 0.62), emission_strength=0.55)
    rock = make_material("M_Ferrite_Rock", (0.24, 0.23, 0.26), roughness=0.85)
    bm = bmesh.new()

    # Base outcrop.
    bm_sphere(bm, 0.55, loc=(0, 0, 0.16), subdiv=1, scale=(1.15, 1.0, 0.42))

    # Shards: the tallest points up, others lean out, so the silhouette reads at distance.
    shards = [
        ((0.00, 0.00), 1.90, 0.36, (0.00, 0.06)),
        ((0.32, 0.20), 1.15, 0.26, (0.10, 0.22)),
        ((-0.30, 0.16), 1.35, 0.28, (-0.14, 0.18)),
        ((0.16, -0.32), 0.95, 0.22, (0.20, -0.16)),
        ((-0.22, -0.26), 0.80, 0.20, (-0.18, -0.20)),
        ((0.42, -0.10), 0.62, 0.16, (0.22, 0.02)),
    ]
    for (x, y), height, radius, (rx, ry) in shards:
        assign(0, bm_cyl(bm, radius, height, loc=(x, y, 0.22 + height / 2),
                         rot=(ry, rx, 0.3), segments=6, radius_top=radius * 0.12))

    return finish("SM_FerriteCluster", bm, [crystal, rock], shade_smooth_angle=math.radians(20))


def build_rock():
    """Weathered boulder: three merged noise-displaced lobes on a flattened base.

    A single squashed icosphere read as a blob from every angle; three overlapping lobes of
    different size give a broken, stratified silhouette that catches light in facets.
    """
    stone = make_material("M_Rock_Stone", (0.30, 0.29, 0.31), roughness=0.9)
    bm = bmesh.new()
    rng = random.Random(SEED)
    lobes = [
        ((0.0, 0.0, 0.0), 0.95, (1.18, 1.0, 0.74)),
        ((0.55, 0.22, -0.16), 0.62, (1.05, 1.15, 0.70)),
        ((-0.48, -0.30, -0.20), 0.55, (1.10, 0.95, 0.66)),
        ((0.08, 0.52, -0.26), 0.42, (0.95, 1.0, 0.62)),
    ]
    for loc, radius, scale in lobes:
        tmp = bmesh.new()
        bmesh.ops.create_icosphere(tmp, subdivisions=3, radius=radius)
        for v in tmp.verts:
            n = 0.82 + rng.uniform(-0.16, 0.16)   # deterministic facet jitter
            v.co *= n
            v.co.x *= scale[0]
            v.co.y *= scale[1]
            v.co.z *= scale[2]
            v.co.x += loc[0]
            v.co.y += loc[1]
            v.co.z += loc[2]
        _append(bm, tmp)
        tmp.free()
    return finish("SM_Rock", bm, [stone], shade_smooth_angle=math.radians(48))


def build_alien_tree():
    """Alien tree: leaning fluted trunk, forked branches, five canopy lobes in teal."""
    bark = make_material("M_Tree_Bark", (0.20, 0.17, 0.16), roughness=0.85)
    canopy = make_material("M_Tree_Canopy", (0.12, 0.45, 0.38), roughness=0.7)
    bm = bmesh.new()

    # Trunk: tapered, with a slight lean so a forest does not look stamped.
    assign(0, bm_cyl(bm, 0.27, 2.15, loc=(0, 0, 1.08), rot=(math.radians(3.0), 0, 0),
                     segments=10, radius_top=0.13))
    # Root flare.
    for i in range(6):
        a = 2 * math.pi * i / 6
        assign(0, bm_cyl(bm, 0.10, 0.62, loc=(math.cos(a) * 0.24, math.sin(a) * 0.24, 0.17),
                         rot=(math.radians(60) * math.sin(a), math.radians(60) * math.cos(a), a),
                         segments=5, radius_top=0.03))

    # Forked branches reaching out from the upper trunk, each carrying its own canopy lobe.
    # Branch: base position, tilt, length, radius, canopy offset/radius.
    forks = [
        ((0.10, 0.05, 1.95), (math.radians(34), math.radians(8), 0.0), 1.05, 0.085),
        ((-0.12, 0.08, 1.85), (math.radians(-30), math.radians(-26), 0.0), 0.95, 0.080),
        ((0.02, -0.12, 2.05), (math.radians(24), math.radians(150), 0.0), 0.85, 0.075),
    ]
    for loc, rot, length, radius in forks:
        assign(0, bm_cyl(bm, radius, length, loc=(loc[0] + 0.0, loc[1], loc[2] + length * 0.32),
                         rot=rot, segments=7, radius_top=radius * 0.45))

    # Canopy lobes: crown + one per fork + a lower back lobe, flattened ellipsoids.
    lobes = [
        ((0.00, 0.00, 3.05), 0.86, (1.00, 1.00, 0.66)),
        ((0.75, 0.30, 2.72), 0.62, (1.05, 0.95, 0.62)),
        ((-0.72, -0.34, 2.64), 0.58, (0.95, 1.10, 0.60)),
        ((0.16, -0.60, 2.56), 0.50, (1.00, 0.95, 0.60)),
        ((-0.18, 0.62, 2.50), 0.46, (0.95, 1.00, 0.62)),
    ]
    for (x, y, z), r, sc in lobes:
        assign(1, bm_sphere(bm, r, loc=(x, y, z), subdiv=2, scale=sc))

    return finish("SM_AlienTree", bm, [bark, canopy], shade_smooth_angle=math.radians(55))


def build_workbench():
    """Crafting bench: hard-surface slab with tool rail, so crafting has a real object."""
    body = make_material("M_Bench_Body", (0.34, 0.36, 0.40), roughness=0.45, metallic=0.55)
    trim = make_material("M_Bench_Trim", (0.92, 0.62, 0.16), roughness=0.30, metallic=0.30,
                         emission=(1.0, 0.55, 0.10), emission_strength=1.0)
    bm = bmesh.new()

    assign(0, bm_box(bm, (1.40, 0.80, 0.12), loc=(0, 0, 0.95)))
    assign(0, bm_box(bm, (1.20, 0.66, 0.10), loc=(0, 0, 0.52)))
    for sx in (-1, 1):
        for sy in (-1, 1):
            assign(0, bm_cyl(bm, 0.06, 0.92, loc=(sx * 0.60, sy * 0.30, 0.46), segments=6))
    # Back rail + lights.
    assign(0, bm_box(bm, (1.40, 0.08, 0.60), loc=(0, 0.34, 1.30)))
    for sx in (-1, 1):
        assign(1, bm_box(bm, (0.16, 0.05, 0.05), loc=(sx * 0.45, 0.29, 1.50)))
    # Tool slots on the slab.
    for i in range(3):
        assign(1, bm_box(bm, (0.10, 0.28, 0.03), loc=(-0.42 + i * 0.42, -0.10, 1.02)))

    return finish("SM_Workbench", bm, [body, trim], shade_smooth_angle=math.radians(30))


def build_vendor_terminal():
    """Frontier Supply Terminal: plinth, tapered pedestal, tilted lit screen, amber trim.

    Replaces the two untextured blockout cubes that flanked the workbench at spawn (KI-045):
    a readable kiosk silhouette (screen face toward -Y, the same forward axis as the bench).
    """
    body = make_material("M_Vendor_Body", (0.22, 0.24, 0.27), roughness=0.42, metallic=0.55)
    screen = make_material("M_Vendor_Screen", (0.05, 0.07, 0.09), roughness=0.18,
                           emission=(0.10, 0.42, 0.48), emission_strength=0.9)
    trim = make_material("M_Vendor_Trim", (0.95, 0.62, 0.16), roughness=0.30, metallic=0.20,
                         emission=(1.0, 0.55, 0.12), emission_strength=1.1)
    bm = bmesh.new()
    assign(0, bm_box(bm, (1.20, 0.72, 0.20), loc=(0, 0, 0.10)))               # plinth
    assign(0, bm_box(bm, (0.82, 0.46, 0.95), loc=(0, 0, 0.675), taper=0.92))  # pedestal
    assign(0, bm_box(bm, (1.02, 0.40, 0.12), loc=(0, -0.02, 1.24)))           # desk lip
    assign(2, bm_box(bm, (0.86, 0.06, 0.52), loc=(0, -0.10, 1.56),
                     rot=(math.radians(-14), 0, 0)))                          # screen housing
    assign(1, bm_box(bm, (0.76, 0.03, 0.42), loc=(0, -0.15, 1.55),
                     rot=(math.radians(-14), 0, 0)))                          # lit screen face
    assign(2, bm_box(bm, (0.92, 0.05, 0.05), loc=(0, -0.24, 1.20)))           # trim strip
    for sx in (-1, 1):
        assign(2, bm_box(bm, (0.04, 0.30, 0.04), loc=(sx * 0.43, 0.0, 0.92))) # side vents
    return finish("SM_VendorTerminal", bm, [body, screen, trim], shade_smooth_angle=math.radians(30))


def _terr_hash(ix, iy, seed):
    n = (ix * 374761393 + iy * 668265263 + seed * 982451653) & 0xFFFFFFFF
    n = ((n ^ (n >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((n ^ (n >> 16)) & 0xFFFF) / 65535.0


def _terr_noise(x, y, seed):
    ix = math.floor(x)
    iy = math.floor(y)
    fx = x - ix
    fy = y - iy
    u = fx * fx * (3.0 - 2.0 * fx)
    v = fy * fy * (3.0 - 2.0 * fy)
    a = _terr_hash(ix, iy, seed)
    b = _terr_hash(ix + 1, iy, seed)
    c = _terr_hash(ix, iy + 1, seed)
    d = _terr_hash(ix + 1, iy + 1, seed)
    return (a * (1 - u) + b * u) * (1 - v) + (c * (1 - u) + d * u) * v


def _terr_smoothstep(a, b, x):
    t = max(0.0, min(1.0, (x - a) / (b - a)))
    return t * t * (3.0 - 2.0 * t)


def basin_terrain_height(x, y):
    """Height in metres for the Landing Basin terrain (0 inside the playable flat floor).

    Playable radius is 205 m: every resource node, discovery site, structure and creature
    lives inside 190 m of the origin, so the floor must stay exactly at Z=0 there.  Beyond
    that the ground ramps up into the crater rim that closes the horizon (18-55 m ridges),
    with a lower saddle toward the spawn look direction (bearing 35 deg) so the distant
    skyline reads from the player's first view.  Outer rolling ground rises toward the
    mesh edge so the horizon is always hidden behind terrain, never the lower sky dome.
    """
    r = math.hypot(x, y)
    if r <= 205.0:
        return 0.0
    th = math.atan2(y, x)
    t = _terr_smoothstep(205.0, 305.0, r)
    rim = 34.0 + 14.0 * math.sin(3.0 * th + 0.7) + 7.0 * math.sin(5.0 * th + 2.1) + 4.0 * math.sin(8.0 * th + 4.2)
    # Saddle in the direction the player faces at spawn.
    d = ((th - math.radians(35.0) + math.pi) % (2.0 * math.pi)) - math.pi
    saddle = 1.0 - 0.55 * math.exp(-((d / 0.45) ** 2))
    rim *= saddle
    n1 = _terr_noise(x / 95.0 + 10.3, y / 95.0 - 4.7, 11) - 0.5
    n2 = _terr_noise(x / 34.0 - 3.1, y / 34.0 + 8.2, 23) - 0.5
    h = t * max(14.0, rim) * (1.0 + 0.75 * n1) + t * 3.0 * n2
    if r > 305.0:
        u = _terr_smoothstep(305.0, 480.0, r)
        h += u * (10.0 + 12.0 * _terr_noise(x / 70.0 + 5.0, y / 70.0 + 9.0, 31))
        h += u * 8.0 * _terr_noise(x / 26.0, y / 26.0, 41)
    return max(h, 0.0)


def build_basin_terrain():
    """SM_BasinTerrain: 960 m square heightfield, 201x201 vertices (4.8 m grid).

    Authored as a StaticMesh (complex collision, built in Art/Source/import_assets.py) and
    placed at the world origin in LandingBasin.  Vertex colours tint the ground material:
    warm dust in the flat basin, cooler grey rock on the raised rim.
    """
    mat = make_material("M_Terrain", (0.34, 0.31, 0.24), roughness=0.95)
    n = 201
    size = 960.0
    half = size / 2.0
    step = size / (n - 1)
    verts = []
    for j in range(n):
        y = -half + j * step
        for i in range(n):
            x = -half + i * step
            verts.append((x, y, basin_terrain_height(x, y)))
    faces = []
    for j in range(n - 1):
        for i in range(n - 1):
            a = j * n + i
            b = a + 1
            c = a + n
            d = c + 1
            faces.append((a, b, d))
            faces.append((a, d, c))

    mesh = bpy.data.meshes.new("SM_BasinTerrain")
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    obj = bpy.data.objects.new("SM_BasinTerrain", mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(mat)
    for poly in obj.data.polygons:
        poly.use_smooth = True

    # World-planar UVs already in tile units: one texture tile per 8 m (matches M_Terrain).
    try:
        uv = mesh.uv_layers.new(name="UVMap")
        for poly in mesh.polygons:
            for li in poly.loop_indices:
                vx, vy, _vz = verts[mesh.loops[li].vertex_index]
                uv.data[li].uv = (vx / 8.0, vy / 8.0)
    except Exception as exc:  # noqa: BLE001
        print(f"WARN terrain UVs skipped: {exc}")

    # Corner colour: dusty tint on the floor, cooler rock tint with height.
    try:
        col = mesh.color_attributes.new(name="Col", type="BYTE_COLOR", domain="CORNER")
        for poly in mesh.polygons:
            for li in poly.loop_indices:
                vi = mesh.loops[li].vertex_index
                z = verts[vi][2]
                rock = max(0.0, min(1.0, (z - 2.0) / 22.0))
                r = 1.00 + (0.83 - 1.00) * rock
                g = 0.95 + (0.84 - 0.95) * rock
                b = 0.84 + (0.90 - 0.84) * rock
                col.data[li].color = (r, g, b, 1.0)
        try:
            mesh.color_attributes.active_color = col
        except Exception:  # noqa: BLE001 - API drift; the attribute still exports
            pass
    except Exception as exc:  # noqa: BLE001
        print(f"WARN terrain vertex colours skipped: {exc}")

    return obj


ASSETS = [
    ("SM_Explorer", build_explorer),
    ("SM_Grazer", build_grazer),
    ("SM_Predator", build_predator),
    ("SM_FerriteCluster", build_ferrite_cluster),
    ("SM_Rock", build_rock),
    ("SM_AlienTree", build_alien_tree),
    ("SM_Workbench", build_workbench),
    ("SM_VendorTerminal", build_vendor_terminal),
    ("SM_BasinTerrain", build_basin_terrain),
]


def export_fbx(obj, path):
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(
        filepath=path,
        use_selection=True,
        # Blender works in metres and Unreal in centimetres. `apply_unit_scale` already
        # performs that conversion (the scene is metric, scale_length=1.0), so an extra
        # global_scale of 100 applied it a second time and produced meshes ~100x too
        # large (a 1.9m explorer imported 189m tall). Verified by the extents reported
        # in Art/Source/verify_assets.py.
        global_scale=1.0,
        apply_unit_scale=True,
        axis_forward="-Y",           # Unreal's forward axis
        axis_up="Z",
        bake_space_transform=False,
        mesh_smooth_type="OFF",
        use_mesh_modifiers=True,
        add_leaf_bones=False,
        path_mode="AUTO",
    )


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    written = []
    for name, builder in ASSETS:
        reset_scene()
        obj = builder()
        # Origin at the base so the asset sits on the ground when placed at Z=0.
        path = os.path.join(OUT_DIR, name + ".fbx")
        export_fbx(obj, path)
        size = os.path.getsize(path) if os.path.exists(path) else 0
        tris = sum(len(p.vertices) - 2 for p in obj.data.polygons)
        written.append((name, tris, size))
        print(f"EXPORTED {name}: {tris} tris, {size} bytes -> {path}")

    print(f"\n{len(written)} assets written to {OUT_DIR}")
    for name, tris, size in written:
        if size == 0:
            print(f"ERROR: {name} produced no file", file=sys.stderr)
            return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
