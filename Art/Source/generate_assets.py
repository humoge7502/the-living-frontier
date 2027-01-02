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


def finish(name, bm, materials, shade_smooth_angle=None, recalc=False):
    """Turn a bmesh into a scene object with materials, then reference it for export."""
    if recalc:
        try:
            bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        except Exception:  # noqa: BLE001 - non-manifold shells are fine to leave as built
            pass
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


def bm_tube(bm, pts, radii, segments=8, mat_index=None, cap_start=True, cap_end=True):
    """Tapered round limb along a polyline: trunk, branch, buttress root, crystal shard."""
    path = [Vector(p) for p in pts]
    rings = []
    for i, (p, r) in enumerate(zip(path, radii)):
        if i == 0:
            d = path[1] - path[0]
        elif i == len(path) - 1:
            d = path[-1] - path[-2]
        else:
            d = path[i + 1] - path[i - 1]
        if d.length < 1e-6:
            d = Vector((0.0, 0.0, 1.0))
        d.normalize()
        ref = Vector((0.0, 0.0, 1.0)) if abs(d.z) < 0.92 else Vector((0.0, 1.0, 0.0))
        side = d.cross(ref).normalized()
        up2 = side.cross(d).normalized()
        ring = []
        for k in range(segments):
            a = 2.0 * math.pi * k / segments
            ring.append(bm.verts.new(p + side * (math.cos(a) * r) + up2 * (math.sin(a) * r)))
        rings.append(ring)
    made = []
    for i in range(len(rings) - 1):
        for k in range(segments):
            k2 = (k + 1) % segments
            f = bm.faces.new([rings[i][k], rings[i][k2], rings[i + 1][k2], rings[i + 1][k]])
            if mat_index is not None:
                f.material_index = mat_index
            made.append(f)
    if cap_start:
        f = bm.faces.new(list(reversed(rings[0])))
        if mat_index is not None:
            f.material_index = mat_index
        made.append(f)
    if cap_end:
        f = bm.faces.new(rings[-1])
        if mat_index is not None:
            f.material_index = mat_index
        made.append(f)
    return made


def bm_leaf_card(bm, loc, size, rot, mat_index, uv_layer, cup=0.14):
    """Cupped 2x2 foliage leaf-cluster card (X-Z plane, two-sided in engine) mapped 0..1 to the leaf atlas.

    Slight concavity along the local Y axis gives each card volume so canopies don't read as
    flat intersecting planes under grazing sun angles.
    """
    e = Euler(rot, "XYZ")
    h = size * 0.5
    cu = (-h, 0.0, h)
    grid = []
    for j in range(3):
        row = []
        for i in range(3):
            x, z = cu[i], cu[j]
            # Edges bend outward slightly along +Y to cup the card like a real leaf cluster.
            bend = cup * size * (1.0 - (abs(x) / h) ** 2 * 0.55) * (1.0 - (abs(z) / h) ** 2 * 0.35)
            c = Vector((x, bend, z))
            c.rotate(e)
            row.append(bm.verts.new(Vector(loc) + c))
        grid.append(row)
    made = []
    for j in range(2):
        for i in range(2):
            f = bm.faces.new([grid[j][i], grid[j][i + 1], grid[j + 1][i + 1], grid[j + 1][i]])
            f.material_index = mat_index
            u0, u1 = i * 0.5, (i + 1) * 0.5
            v0, v1 = j * 0.5, (j + 1) * 0.5
            for loop, uv in zip(f.loops, ((u0, v0), (u1, v0), (u1, v1), (u0, v1))):
                loop[uv_layer].uv = uv
            made.append(f)
    return made


def bm_frond_card(bm, length, width, yaw, tilt, mat_index, uv_layer, origin=(0.0, 0.0, 0.0), droop=0.22):
    """Arching 4-segment frond strip with a raised central rachis ridge, radiating along +X."""
    segs = 4
    rows = []
    for s in range(5):
        t = s / segs
        x = length * t
        z = -droop * length * (t * t)
        w = width * (0.42 + 0.62 * math.sin(math.pi * min(0.95, t * 0.88 + 0.14)))
        ridge = w * 0.11  # center rachis raised slightly for 3D depth
        ring = []
        for y, dz in ((-w * 0.5, 0.0), (0.0, ridge), (w * 0.5, 0.0)):
            v = Vector((x, y, z + dz))
            v.rotate(Euler((0.0, -tilt, 0.0), "XYZ"))
            v.rotate(Euler((0.0, 0.0, yaw), "XYZ"))
            ring.append(bm.verts.new(v + Vector(origin)))
        rows.append((t, ring))
    made = []
    for s in range(segs):
        t0, r0 = rows[s]
        t1, r1 = rows[s + 1]
        for k in range(2):
            u0 = 0.0 if k == 0 else 0.5
            u1 = 0.5 if k == 0 else 1.0
            f = bm.faces.new([r0[k], r1[k], r1[k + 1], r0[k + 1]])
            f.material_index = mat_index
            for loop, uv in zip(f.loops, ((u0, t0), (u0, t1), (u1, t1), (u1, t0))):
                loop[uv_layer].uv = uv
            made.append(f)
    return made


def uv_box(bm, faces, tile=1.5, skip_mats=()):
    """World-scale box-projected UVs so a tiling texture reads at a consistent density."""
    uv_layer = bm.loops.layers.uv.verify()
    bm.normal_update()
    for f in faces:
        if f.material_index in skip_mats:
            continue
        n = f.normal
        ax, ay, az = abs(n.x), abs(n.y), abs(n.z)
        for loop in f.loops:
            co = loop.vert.co
            if az >= ax and az >= ay:
                u, v = co.x, co.y
            elif ax >= ay:
                u, v = co.y, co.z
            else:
                u, v = co.x, co.z
            loop[uv_layer].uv = (u / tile, v / tile)


# --- asset builders ----------------------------------------------------------


def build_explorer():
    """Field explorer: sculpted ceramic EVA armor, curved amber visor, pauldrons, dual-cell life-support pack with regional armor plates and harness detail."""
    ceramic = make_material("M_Explorer_Suit", (0.82, 0.80, 0.74), roughness=0.48, metallic=0.12)
    dark = make_material("M_Explorer_Under", (0.10, 0.11, 0.13), roughness=0.72, metallic=0.18)
    amber = make_material("M_Explorer_Visor", (0.95, 0.60, 0.10), roughness=0.12,
                          metallic=0.45, emission=(1.0, 0.55, 0.08), emission_strength=1.35)
    bm = bmesh.new()

    # Armored chest cuirass (segmented sternum plate), collar ring, abdominal core, utility belt + hip pouches.
    assign(0, bm_box(bm, (0.50, 0.30, 0.44), loc=(0.0, 0.0, 1.32), taper=1.16))
    assign(0, bm_box(bm, (0.40, 0.14, 0.28), loc=(0.0, -0.14, 1.34), taper=0.86))
    assign(0, bm_box(bm, (0.24, 0.10, 0.18), loc=(0.0, -0.19, 1.38), taper=0.78))
    assign(1, bm_cyl(bm, 0.17, 0.10, loc=(0.0, 0.0, 1.56), segments=12, radius_top=0.15))
    assign(1, bm_box(bm, (0.40, 0.26, 0.22), loc=(0.0, 0.0, 1.02), taper=0.95))
    assign(1, bm_box(bm, (0.46, 0.31, 0.11), loc=(0.0, 0.0, 0.90)))
    # Belt buckle + 4 utility pouches around the waist.
    assign(0, bm_box(bm, (0.12, 0.06, 0.11), loc=(0.0, -0.165, 0.90)))
    for side in (-1, 1):
        assign(0, bm_box(bm, (0.11, 0.10, 0.13), loc=(side * 0.24, -0.04, 0.90)))
        assign(0, bm_box(bm, (0.08, 0.10, 0.12), loc=(side * 0.20, 0.14, 0.90)))

    # Sculpted EVA helmet with wrap-around curved amber visor, brow guard, cheek guards, and comm basin (-Y forward).
    assign(0, bm_sphere(bm, 0.175, loc=(0.0, 0.0, 1.74), subdiv=3, scale=(0.98, 1.08, 1.08)))
    assign(2, bm_sphere(bm, 0.155, loc=(0.0, -0.055, 1.74), subdiv=3, scale=(0.95, 0.95, 0.62)))
    assign(1, bm_box(bm, (0.28, 0.12, 0.07), loc=(0.0, -0.11, 1.63)))
    assign(1, bm_box(bm, (0.30, 0.10, 0.05), loc=(0.0, -0.09, 1.85)))
    assign(1, bm_box(bm, (0.10, 0.22, 0.06), loc=(0.0, 0.02, 1.91)))
    for side in (-1, 1):
        assign(0, bm_box(bm, (0.05, 0.14, 0.16), loc=(side * 0.155, -0.02, 1.72), taper=0.82))
        assign(1, bm_cyl(bm, 0.036, 0.07, loc=(side * 0.165, 0.02, 1.74), rot=(0, math.pi / 2, 0), segments=8))

    # Articulated arms (layered pauldrons, biceps, elbow pads, gauntlets, cuffs, gloves) and legs.
    for side in (-1, 1):
        assign(0, bm_sphere(bm, 0.135, loc=(side * 0.32, 0.0, 1.48), subdiv=2, scale=(1.1, 1.05, 0.85)))
        assign(0, bm_box(bm, (0.16, 0.20, 0.06), loc=(side * 0.33, 0.0, 1.53), rot=(0, side * 0.28, 0)))
        assign(1, bm_cyl(bm, 0.076, 0.32, loc=(side * 0.34, 0.0, 1.28), segments=10, radius_top=0.082))
        assign(0, bm_sphere(bm, 0.082, loc=(side * 0.35, 0.02, 1.12), subdiv=2))
        assign(0, bm_cyl(bm, 0.074, 0.30, loc=(side * 0.35, -0.02, 0.96), segments=10, radius_top=0.064))
        assign(0, bm_box(bm, (0.115, 0.105, 0.14), loc=(side * 0.355, -0.045, 0.96)))
        assign(1, bm_cyl(bm, 0.072, 0.055, loc=(side * 0.35, -0.03, 0.82), segments=10))
        assign(1, bm_sphere(bm, 0.068, loc=(side * 0.35, -0.04, 0.78), subdiv=2, scale=(0.85, 1.0, 1.15)))

        # Legs: thigh armor + side holster, knee guards, shin greaves + front plate, heavy frontier boots.
        assign(0, bm_cyl(bm, 0.108, 0.38, loc=(side * 0.145, 0.0, 0.68), segments=10, radius_top=0.118))
        assign(0, bm_box(bm, (0.11, 0.13, 0.22), loc=(side * 0.225, 0.0, 0.68), taper=0.88))
        assign(1, bm_box(bm, (0.12, 0.08, 0.12), loc=(side * 0.145, -0.10, 0.49)))
        assign(0, bm_cyl(bm, 0.088, 0.38, loc=(side * 0.145, 0.01, 0.29), segments=10, radius_top=0.098))
        assign(0, bm_box(bm, (0.10, 0.06, 0.28), loc=(side * 0.145, -0.085, 0.29), taper=0.84))
        assign(1, bm_cyl(bm, 0.098, 0.06, loc=(side * 0.145, 0.008, 0.115), segments=10))
        assign(1, bm_box(bm, (0.16, 0.30, 0.11), loc=(side * 0.145, -0.05, 0.055), taper=0.88))

    # Dual-canister life-support backpack + armor shell + amber status ports + comms antenna.
    assign(1, bm_box(bm, (0.36, 0.18, 0.46), loc=(0.0, 0.24, 1.28), taper=0.92))
    assign(0, bm_box(bm, (0.28, 0.10, 0.34), loc=(0.0, 0.31, 1.30), taper=0.88))
    assign(0, bm_box(bm, (0.24, 0.06, 0.08), loc=(0.0, 0.295, 1.54)))
    for side in (-1, 1):
        assign(0, bm_cyl(bm, 0.058, 0.38, loc=(side * 0.12, 0.29, 1.26), segments=10))
        assign(1, bm_cyl(bm, 0.064, 0.05, loc=(side * 0.12, 0.29, 1.46), segments=10))
        assign(2, bm_cyl(bm, 0.036, 0.06, loc=(side * 0.12, 0.35, 1.44), rot=(math.pi / 2, 0, 0), segments=8))
    assign(1, bm_cyl(bm, 0.014, 0.42, loc=(0.15, 0.29, 1.70), segments=6, radius_top=0.008))

    uv_box(bm, bm.faces[:], tile=0.6)
    return finish("SM_Explorer", bm, [ceramic, dark, amber], shade_smooth_angle=math.radians(36))


def build_grazer():
    """Grazer: armored alien herbivore with layered overlapping dorsal carapace plates, dorsal ridges, glowing vents, crested head."""
    chitin = make_material("M_Grazer_Chitin", (0.28, 0.35, 0.29), roughness=0.62, metallic=0.08)
    belly = make_material("M_Grazer_Belly", (0.48, 0.50, 0.42), roughness=0.78)
    glow = make_material("M_Grazer_Glow", (0.22, 0.95, 0.85), roughness=0.25,
                         emission=(0.18, 1.0, 0.85), emission_strength=1.5)
    bm = bmesh.new()

    # Main muscular torso + underbelly (-Y forward).
    assign(0, bm_sphere(bm, 0.48, loc=(0.0, 0.0, 0.94), subdiv=3, scale=(0.84, 1.38, 0.76)))
    assign(1, bm_sphere(bm, 0.34, loc=(0.0, -0.02, 0.74), subdiv=3, scale=(0.76, 1.18, 0.52)))
    # Shoulder and haunch flank carapace ridges.
    for side in (-1, 1):
        assign(0, bm_box(bm, (0.09, 0.46, 0.26), loc=(side * 0.35, -0.02, 0.98), rot=(0, side * 0.22, 0), taper=0.72))

    # 5 overlapping segmented dorsal carapace shields + glowing dorsal vents/spiracles.
    shields = (
        (-0.68, 1.03, 0.56, 0.30),
        (-0.36, 1.19, 0.72, 0.40),
        (0.00, 1.26, 0.82, 0.44),
        (0.34, 1.18, 0.68, 0.40),
        (0.66, 1.02, 0.50, 0.30),
    )
    for fy, fz, scx, scy in shields:
        assign(0, bm_sphere(bm, 0.36, loc=(0.0, fy, fz), subdiv=2, scale=(scx, scy, 0.34)))
        assign(0, bm_box(bm, (0.16, 0.14, 0.07), loc=(0.0, fy, fz + 0.13), rot=(0.12, 0, 0), taper=0.55))
        assign(2, bm_box(bm, (0.08, 0.16, 0.055), loc=(0.0, fy, fz + 0.115), rot=(0.12, 0, 0)))
        for side in (-1, 1):
            assign(2, bm_sphere(bm, 0.042, loc=(side * (scx * 0.44), fy, fz - 0.10), subdiv=2))
            assign(0, bm_box(bm, (0.035, 0.18, 0.10), loc=(side * (scx * 0.50), fy, fz - 0.02), taper=0.68))

    # Articulated neck, crested alien head, grazing snout, mandible tusks, and glowing eyes.
    assign(0, bm_cyl(bm, 0.18, 0.34, loc=(0.0, -0.56, 1.02), rot=(math.radians(72), 0, 0), segments=10, radius_top=0.14))
    assign(0, bm_sphere(bm, 0.21, loc=(0.0, -0.76, 1.10), subdiv=3, scale=(0.82, 1.08, 0.86)))
    assign(0, bm_box(bm, (0.14, 0.30, 0.12), loc=(0.0, -0.66, 1.24), rot=(math.radians(-22), 0, 0), taper=0.62))
    assign(1, bm_cyl(bm, 0.095, 0.24, loc=(0.0, -0.94, 1.01), rot=(math.pi / 2, 0, 0), segments=10, radius_top=0.055))
    for side in (-1, 1):
        assign(2, bm_sphere(bm, 0.036, loc=(side * 0.135, -0.88, 1.14), subdiv=2))
        assign(0, bm_cyl(bm, 0.032, 0.26, loc=(side * 0.11, -0.66, 1.24),
                         rot=(math.radians(-42), side * math.radians(24), 0), segments=6, radius_top=0.008))
        assign(1, bm_cyl(bm, 0.020, 0.14, loc=(side * 0.075, -1.00, 0.97),
                         rot=(math.radians(84), side * math.radians(-18), 0), segments=5, radius_top=0.004))

    # Four armored articulated legs with shoulders/haunches, knee spurs, hooves, and cloven toes.
    for side in (-1, 1):
        for fy in (-0.36, 0.38):
            assign(0, bm_sphere(bm, 0.145, loc=(side * 0.28, fy, 0.80), subdiv=2, scale=(0.9, 1.1, 1.15)))
            assign(0, bm_box(bm, (0.08, 0.18, 0.22), loc=(side * 0.335, fy, 0.82), rot=(0, side * 0.18, 0), taper=0.72))
            assign(0, bm_cyl(bm, 0.088, 0.44, loc=(side * 0.29, fy, 0.56), segments=10, radius_top=0.068))
            assign(0, bm_sphere(bm, 0.076, loc=(side * 0.30, fy, 0.36), subdiv=2))
            assign(1, bm_cyl(bm, 0.064, 0.32, loc=(side * 0.30, fy, 0.20), segments=10, radius_top=0.048))
            assign(1, bm_sphere(bm, 0.088, loc=(side * 0.30, fy - 0.02, 0.05), subdiv=2, scale=(1.0, 1.25, 0.58)))
            # Cloven hoof split.
            assign(0, bm_box(bm, (0.095, 0.07, 0.06), loc=(side * 0.30, fy - 0.09, 0.03), taper=0.65))

    # Segmented tail with armored dorsal ridge plates.
    bm_tube(bm, [(0.0, 0.56, 1.02), (0.0, 0.84, 0.96), (0.0, 1.08, 0.84)],
            [0.095, 0.062, 0.022], segments=9, mat_index=0)
    for ty, tz, s in ((0.64, 1.10, 0.045), (0.82, 1.03, 0.036), (0.98, 0.94, 0.025)):
        assign(0, bm_box(bm, (0.03, 0.10, s), loc=(0.0, ty, tz), rot=(0.35, 0, 0), taper=0.5))

    uv_box(bm, bm.faces[:], tile=0.8)
    return finish("SM_Grazer", bm, [chitin, belly, glow], shade_smooth_angle=math.radians(46))


def build_predator():
    """Predator: lean armored stalker with segmented spine plates, layered rib plates, mandibles, clawed limbs, whip tail with spines."""
    plate = make_material("M_Predator_Plate", (0.20, 0.12, 0.15), roughness=0.44, metallic=0.22)
    hide = make_material("M_Predator_Hide", (0.09, 0.08, 0.10), roughness=0.78)
    eye = make_material("M_Predator_Eye", (1.0, 0.28, 0.18), roughness=0.18,
                        emission=(1.0, 0.22, 0.10), emission_strength=1.9)
    bm = bmesh.new()

    # Forward-hunched armored ribcage, lean waist, dorsal carapace, and segmented flank ribs.
    assign(0, bm_sphere(bm, 0.34, loc=(0.0, -0.14, 1.08), subdiv=3, scale=(0.82, 1.28, 0.78)))
    assign(1, bm_sphere(bm, 0.24, loc=(0.0, 0.22, 0.96), subdiv=3, scale=(0.76, 1.15, 0.72)))
    assign(0, bm_box(bm, (0.44, 0.58, 0.24), loc=(0.0, -0.12, 1.25), rot=(math.radians(-14), 0, 0), taper=0.78))
    for side in (-1, 1):
        for ry in (-0.34, -0.16, 0.02, 0.20):
            assign(0, bm_box(bm, (0.06, 0.14, 0.24), loc=(side * 0.275, ry, 1.08),
                             rot=(0.16, side * 0.20, 0), taper=0.68))

    # Predatory wedge skull, brow ridge, cheek crests, split mandibles, and twin crimson optics.
    assign(0, bm_box(bm, (0.28, 0.38, 0.22), loc=(0.0, -0.58, 1.18), rot=(math.radians(8), 0, 0), taper=0.72))
    assign(0, bm_box(bm, (0.32, 0.24, 0.07), loc=(0.0, -0.56, 1.30), rot=(math.radians(6), 0, 0), taper=0.82))
    assign(1, bm_box(bm, (0.20, 0.28, 0.09), loc=(0.0, -0.66, 1.04), taper=0.80))
    for side in (-1, 1):
        assign(2, bm_sphere(bm, 0.042, loc=(side * 0.105, -0.72, 1.22), subdiv=2))
        assign(0, bm_box(bm, (0.06, 0.22, 0.09), loc=(side * 0.15, -0.50, 1.24),
                         rot=(math.radians(-18), side * math.radians(18), 0), taper=0.6))
        assign(0, bm_cyl(bm, 0.028, 0.18, loc=(side * 0.09, -0.78, 1.05),
                         rot=(math.radians(78), side * math.radians(-16), 0), segments=6, radius_top=0.006))
        # Upper fang pair.
        assign(1, bm_cyl(bm, 0.015, 0.10, loc=(side * 0.055, -0.74, 1.03),
                         rot=(math.radians(102), 0, 0), segments=5, radius_top=0.003))

    # Nine swept razor dorsal spines along the back (taller hero crest at shoulders).
    for i in range(9):
        y = 0.38 - i * 0.115
        h = 0.34 - i * 0.024
        assign(0, bm_cyl(bm, 0.048, h, loc=(0.0, y, 1.32 + h * 0.18), rot=(math.radians(-26), 0, 0),
                          segments=5, radius_top=0.005))

    # Articulated clawed forelimbs with forearm spurs and muscular digitigrade hind legs.
    for side in (-1, 1):
        assign(0, bm_sphere(bm, 0.13, loc=(side * 0.27, -0.22, 1.04), subdiv=2))
        assign(0, bm_box(bm, (0.08, 0.18, 0.09), loc=(side * 0.32, -0.20, 1.08), rot=(0, side * 0.22, 0), taper=0.68))
        assign(1, bm_cyl(bm, 0.082, 0.48, loc=(side * 0.27, -0.28, 0.84), rot=(math.radians(18), 0, 0), segments=10))
        assign(0, bm_cyl(bm, 0.068, 0.42, loc=(side * 0.27, -0.46, 0.50), rot=(math.radians(-12), 0, 0), segments=10))
        assign(0, bm_cyl(bm, 0.024, 0.16, loc=(side * 0.31, -0.38, 0.64), rot=(math.radians(-48), 0, 0),
                         segments=5, radius_top=0.004))
        assign(1, bm_box(bm, (0.14, 0.24, 0.08), loc=(side * 0.27, -0.54, 0.28)))
        for claw_x in (-0.04, 0.0, 0.04):
            assign(0, bm_cyl(bm, 0.016, 0.14, loc=(side * 0.27 + claw_x, -0.68, 0.26),
                             rot=(math.radians(82), 0, 0), segments=5, radius_top=0.003))

        assign(0, bm_sphere(bm, 0.14, loc=(side * 0.26, 0.28, 0.86), subdiv=2, scale=(0.85, 1.25, 1.15)))
        assign(0, bm_box(bm, (0.07, 0.22, 0.16), loc=(side * 0.32, 0.28, 0.92), rot=(0, side * 0.18, 0), taper=0.70))
        assign(0, bm_cyl(bm, 0.095, 0.44, loc=(side * 0.28, 0.30, 0.66), rot=(math.radians(-14), 0, 0), segments=10))
        assign(1, bm_cyl(bm, 0.072, 0.40, loc=(side * 0.28, 0.36, 0.30), rot=(math.radians(10), 0, 0), segments=10))
        assign(1, bm_box(bm, (0.13, 0.28, 0.08), loc=(side * 0.28, 0.30, 0.05)))
        for claw_x in (-0.035, 0.0, 0.035):
            assign(0, bm_cyl(bm, 0.014, 0.12, loc=(side * 0.28 + claw_x, 0.16, 0.035),
                             rot=(math.radians(92), 0, 0), segments=5, radius_top=0.003))

    # Long curved armored whip tail with segmented dorsal spikes.
    bm_tube(bm, [(0.0, 0.42, 0.98), (0.0, 0.78, 1.06), (0.0, 1.12, 1.02), (0.0, 1.44, 0.86)],
            [0.09, 0.068, 0.044, 0.014], segments=9, mat_index=1)
    for ty, tz, s in ((0.56, 1.09, 0.075), (0.76, 1.14, 0.064), (0.96, 1.13, 0.050), (1.16, 1.07, 0.036)):
        assign(0, bm_cyl(bm, 0.018, s, loc=(0.0, ty, tz), rot=(math.radians(-18), 0, 0), segments=4, radius_top=0.003))

    uv_box(bm, bm.faces[:], tile=0.8)
    return finish("SM_Predator", bm, [plate, hide, eye], shade_smooth_angle=math.radians(40))


def _bm_crystal_prism(bm, base, axis, height, radius, mat_index, uv_layer, rng):
    """Six-sided crystal prism with beveled pyramidal tip and true cylindrical prism UVs.

    Cylindrical UVs (U around perimeter, V along axis) align vertical hexagonal growth
    striations in T_Crystal_BC/N cleanly along every facet without chevron artifacts.
    """
    up = Vector((0.0, 0.0, 1.0))
    if abs(axis.dot(up)) > 0.98:
        up = Vector((1.0, 0.0, 0.0))
    side_a = axis.cross(up).normalized()
    side_b = axis.cross(side_a).normalized()
    twist = rng.uniform(0.0, math.pi / 3.0)
    segs = 6
    stations = [
        (0.00, radius * 1.15),
        (0.42, radius * 1.02),
        (0.80, radius * 0.84),
        (0.92, radius * 0.45),
    ]
    rings = []
    for frac, rad in stations:
        center = base + axis * (height * frac)
        ring = []
        for i in range(segs):
            ang = twist + 2.0 * math.pi * i / segs
            jitter = 0.92 + 0.16 * ((i % 2) * 0.6 + rng.uniform(-0.2, 0.2))
            p = center + (side_a * math.cos(ang) + side_b * math.sin(ang)) * (rad * jitter)
            ring.append(bm.verts.new(p))
        rings.append((frac, ring))

    tip = bm.verts.new(base + axis * height)
    for k in range(len(rings) - 1):
        v0, r0 = rings[k]
        v1, r1 = rings[k + 1]
        for i in range(segs):
            i2 = (i + 1) % segs
            f = bm.faces.new([r0[i], r0[i2], r1[i2], r1[i]])
            f.material_index = mat_index
            u0, u1 = i / segs, (i + 1) / segs
            for loop, uv in zip(f.loops, ((u0, v0 * height), (u1, v0 * height),
                                          (u1, v1 * height), (u0, v1 * height))):
                loop[uv_layer].uv = uv

    v_last, r_last = rings[-1]
    for i in range(segs):
        i2 = (i + 1) % segs
        f = bm.faces.new([r_last[i], r_last[i2], tip])
        f.material_index = mat_index
        u0, u1 = i / segs, (i + 1) / segs
        for loop, uv in zip(f.loops, ((u0, v_last * height), (u1, v_last * height),
                                      ((u0 + u1) * 0.5, height))):
            loop[uv_layer].uv = uv


def build_ferrite_cluster():
    """Ferrite deposit: 11 grounded hexagonal crystal shards erupting from layered basalt host rock."""
    crystal = make_material("M_Ferrite_Crystal", (0.30, 0.18, 0.68), roughness=0.14, metallic=0.28,
                            emission=(0.24, 0.12, 0.58), emission_strength=0.45)
    rock = make_material("M_Ferrite_Rock", (0.20, 0.19, 0.22), roughness=0.86)
    bm = bmesh.new()
    rng = random.Random(SEED + 23)
    uv_layer = bm.loops.layers.uv.new("UVMap")

    # Angular host-rock base rooted cleanly below Z=0 so clusters never appear floating.
    host_lobes = (
        ((0.00, 0.00, 0.08), 0.78, (1.28, 1.12, 0.46)),
        ((0.46, -0.24, 0.02), 0.52, (1.15, 1.20, 0.44)),
        ((-0.44, 0.22, 0.04), 0.48, (1.10, 1.05, 0.42)),
    )
    rock_faces = []
    for loc, radius, scale in host_lobes:
        tmp = bmesh.new()
        bmesh.ops.create_icosphere(tmp, subdivisions=2, radius=radius)
        for v in tmp.verts:
            strata = 0.90 + 0.14 * math.sin(v.co.z * 7.5 + v.co.x * 2.1)
            v.co *= strata * (0.90 + rng.uniform(-0.12, 0.12))
            v.co.x *= scale[0]
            v.co.y *= scale[1]
            v.co.z *= scale[2]
            v.co += Vector(loc)
        added = _append(bm, tmp)
        for f in added:
            f.material_index = 1
        rock_faces.extend(added)
        tmp.free()

    uv_box(bm, rock_faces, tile=1.4)

    # 16 hexagonal crystal shards: tall hero spire + mid clusters + basal mineral points + tiny splinters.
    shards = [
        ((0.00, 0.00), 2.95, 0.34, 0.12),
        ((0.38, 0.26), 2.10, 0.25, 0.40),
        ((-0.36, 0.22), 2.24, 0.26, 0.36),
        ((0.22, -0.40), 1.72, 0.22, 0.46),
        ((-0.30, -0.34), 1.46, 0.20, 0.48),
        ((0.58, -0.12), 1.22, 0.17, 0.60),
        ((-0.60, -0.08), 1.06, 0.16, 0.62),
        ((0.14, 0.52), 1.12, 0.16, 0.56),
        ((-0.16, -0.56), 0.90, 0.14, 0.66),
        ((0.48, 0.48), 0.78, 0.13, 0.70),
        ((-0.50, 0.46), 0.70, 0.12, 0.68),
        ((0.72, 0.28), 0.58, 0.10, 0.82),
        ((-0.74, 0.22), 0.50, 0.09, 0.84),
        ((0.92, -0.44), 0.44, 0.08, 0.88),
        ((-0.18, 0.78), 0.46, 0.085, 0.84),
        ((0.30, -0.80), 0.40, 0.075, 0.90),
    ]
    for (x, y), height, radius, splay in shards:
        axis = Vector((x * splay + rng.uniform(-0.08, 0.08),
                       y * splay + rng.uniform(-0.08, 0.08), 1.0)).normalized()
        base = Vector((x * 0.82, y * 0.82, 0.02))
        _bm_crystal_prism(bm, base, axis, height, radius, 0, uv_layer, rng)

    return finish("SM_FerriteCluster", bm, [crystal, rock],
                  shade_smooth_angle=math.radians(16), recalc=True)


def build_rock():
    """Angular stratified basalt boulder with planar cleaves, stepped strata ledges and buried base."""
    stone = make_material("M_Rock_Stone", (0.28, 0.27, 0.29), roughness=0.88)
    bm = bmesh.new()
    rng = random.Random(SEED)
    lobes = [
        ((0.00, 0.00, 0.20), 1.02, (1.28, 1.08, 0.78)),
        ((0.64, 0.24, 0.05), 0.70, (1.14, 1.20, 0.74)),
        ((-0.56, -0.32, 0.03), 0.62, (1.18, 1.00, 0.70)),
        ((0.10, 0.58, -0.01), 0.50, (1.04, 1.06, 0.66)),
        ((-0.28, 0.48, 0.08), 0.44, (0.96, 1.06, 0.72)),
        ((0.44, -0.52, 0.06), 0.42, (1.02, 0.94, 0.70)),
        ((-0.78, 0.16, 0.02), 0.36, (0.96, 0.90, 0.62)),
        ((0.76, -0.26, 0.02), 0.34, (0.92, 0.94, 0.60)),
    ]
    for loc, radius, scale in lobes:
        tmp = bmesh.new()
        bmesh.ops.create_icosphere(tmp, subdivisions=3, radius=radius)
        for v in tmp.verts:
            co = v.co
            # Horizontal strata banding + sharp shelf ledges (stepped z rather than soft sine).
            z_band = co.z * 6.4 + co.x * 1.6 + co.y * 0.9
            strata = 0.90 + 0.14 * math.sin(z_band)
            ledge = 0.055 * math.tanh(math.sin(z_band * 1.7) * 3.0)
            # Angular facet cleaves from three intersecting plane directions.
            cleave_a = abs(math.sin(co.x * 3.3 + co.y * 2.1 + 0.4))
            cleave_b = abs(math.cos(co.x * 1.8 - co.y * 3.0 + 0.9))
            ridge = 0.80 + 0.22 * cleave_a + 0.10 * cleave_b
            n = strata * ridge * (0.92 + rng.uniform(-0.08, 0.08)) + ledge
            co *= n
            co.x *= scale[0]
            co.y *= scale[1]
            co.z *= scale[2]
            # Snap extreme vertical faces into flatter angular cliff planes.
            if co.z > radius * 0.34:
                co.z = radius * 0.20 + (co.z - radius * 0.20) * 0.72
            if co.z < -radius * 0.40:
                co.z = -radius * 0.40
            co += Vector(loc)
        _append(bm, tmp)
        tmp.free()
    uv_box(bm, bm.faces[:], tile=1.5)
    return finish("SM_Rock", bm, [stone], shade_smooth_angle=math.radians(26))


def build_rock_outcrop():
    """SM_RockOutcrop: dramatic 9-tier fractured stratified geological formation with sharp ledges (4.8 x 3.4 m)."""
    stone = make_material("M_Rock_Stone", (0.26, 0.25, 0.27), roughness=0.88)
    bm = bmesh.new()
    rng = random.Random(SEED + 91)
    tiers = [
        ((0.00, 0.00, 0.46), 1.78, (1.58, 1.16, 0.74)),
        ((1.28, 0.45, 0.30), 1.36, (1.36, 1.20, 0.68)),
        ((-1.22, -0.35, 0.26), 1.26, (1.32, 1.12, 0.64)),
        ((0.24, -0.16, 1.56), 1.12, (1.18, 0.94, 0.96)),
        ((-0.56, 0.25, 1.16), 0.96, (1.08, 0.96, 0.86)),
        ((0.74, 0.62, 2.16), 0.74, (1.00, 0.88, 0.92)),
        ((-1.58, 0.78, 0.66), 0.70, (1.12, 0.92, 0.78)),
        ((1.48, -0.68, 0.52), 0.64, (1.06, 0.90, 0.74)),
        ((0.32, 0.18, 2.72), 0.46, (0.88, 0.76, 0.84)),
    ]
    for i, (loc, radius, scale) in enumerate(tiers):
        tmp = bmesh.new()
        bmesh.ops.create_icosphere(tmp, subdivisions=3, radius=radius)
        ang = i * 0.87
        for v in tmp.verts:
            co = v.co
            # Terraced strata step + directional cleavage planes.
            step_z = 0.88 + 0.16 * math.sin(co.z * 5.2 + co.y * 1.4 + ang)
            ledge = 0.07 * math.tanh(math.sin(co.z * 7.8 + co.x * 1.1) * 3.2)
            cleave = 0.80 + 0.28 * abs(math.cos(co.x * 2.2 + co.y * 1.7 + ang * 0.4))
            side_plane = 0.89 + 0.18 * abs(math.sin(co.x * 1.3 - co.y * 2.1))
            co *= (step_z * cleave * side_plane + ledge) * (0.93 + rng.uniform(-0.07, 0.07))
            co.x *= scale[0]
            co.y *= scale[1]
            co.z *= scale[2]
            if co.z < -radius * 0.45:
                co.z = -radius * 0.45
            co += Vector(loc)
            if co.z < -0.28:
                co.z = -0.28
        _append(bm, tmp)
        tmp.free()
    uv_box(bm, bm.faces[:], tile=2.4)
    return finish("SM_RockOutcrop", bm, [stone], shade_smooth_angle=math.radians(24))


def build_alien_tree():
    """Alien canopy tree: 4.6 m twisted multi-stem fluted trunk, buttresses, 8 limbs + forks + secondary branches, cupped layered canopy."""
    bark = make_material("M_Tree_Bark", (0.24, 0.20, 0.17), roughness=0.85)
    canopy = make_material("M_Tree_Canopy", (0.12, 0.45, 0.38), roughness=0.6)
    bm = bmesh.new()
    rng = random.Random(SEED + 11)
    uv_layer = bm.loops.layers.uv.new("UVMap")

    # Principal twisted trunk + secondary companion stem merging into the crown.
    trunk_pts = [(0.00, 0.00, -0.10), (0.06, 0.03, 1.05), (0.17, 0.09, 2.15),
                 (0.24, 0.15, 3.25), (0.34, 0.18, 4.35), (0.38, 0.20, 4.85)]
    bm_tube(bm, trunk_pts, [0.54, 0.38, 0.28, 0.20, 0.12, 0.05], segments=12, mat_index=0)

    stem2_pts = [(0.12, -0.10, 0.50), (-0.34, -0.20, 1.60), (-0.62, -0.34, 2.85), (-0.80, -0.38, 3.90)]
    bm_tube(bm, stem2_pts, [0.26, 0.20, 0.14, 0.05], segments=8, mat_index=0)

    # 9 buttress roots (alternating length for organic asymmetry).
    for i in range(9):
        a = 2.0 * math.pi * i / 9 + rng.uniform(-0.18, 0.18)
        dx, dy = math.cos(a), math.sin(a)
        root_len = 1.35 if i % 2 == 0 else 0.98
        bm_tube(bm,
                [(dx * 0.12, dy * 0.12, 0.82), (dx * 0.62, dy * 0.62, 0.34),
                 (dx * (root_len * 0.80), dy * (root_len * 0.80), 0.08),
                 (dx * root_len, dy * root_len, -0.08)],
                [0.17, 0.10, 0.055, 0.018], segments=6, mat_index=0)

    tips = []
    sub_tips = []
    for i in range(8):
        a = 2.0 * math.pi * i / 8 + rng.uniform(-0.22, 0.22)
        base_z = 2.45 + (i % 4) * 0.44 + rng.uniform(-0.08, 0.08)
        t_frac = max(0.0, min(1.0, (base_z - 2.15) / 2.30))
        base = Vector((0.17 + 0.17 * t_frac, 0.09 + 0.11 * t_frac, base_z))
        reach = 1.95 + rng.uniform(-0.20, 0.55)
        rise = 0.85 + rng.uniform(0.05, 0.48)
        mid = base + Vector((math.cos(a) * reach * 0.52, math.sin(a) * reach * 0.52, rise * 0.58))
        end = base + Vector((math.cos(a) * reach, math.sin(a) * reach, rise + rng.uniform(-0.10, 0.18)))
        bm_tube(bm, [base, mid, end], [0.145, 0.092, 0.032], segments=6, mat_index=0)
        tips.append(end)

        # Primary fork with drooping secondary twig + tertiary twiglet.
        fork_sign = 1.0 if i % 2 == 0 else -1.0
        for fork_k in (0, 1):
            sub_a = a + fork_sign * (0.62 if fork_k == 0 else -0.46) + rng.uniform(-0.16, 0.16)
            sub_reach = reach * (0.54 if fork_k == 0 else 0.36)
            sub_end = mid + Vector((math.cos(sub_a) * sub_reach, math.sin(sub_a) * sub_reach,
                                    0.30 + rng.uniform(-0.05, 0.32)))
            bm_tube(bm, [mid, sub_end], [0.078 if fork_k == 0 else 0.056, 0.022], segments=5, mat_index=0)
            sub_tips.append(sub_end)

            if fork_k == 0:
                twig_a = sub_a + rng.uniform(-0.55, 0.55)
                twig_end = sub_end + Vector((math.cos(twig_a) * 0.62, math.sin(twig_a) * 0.62, rng.uniform(0.05, 0.30)))
                bm_tube(bm, [sub_end, twig_end], [0.040, 0.014], segments=4, mat_index=0)
                sub_tips.append(twig_end)

    # Crown apex terminal leader.
    tips.append(Vector((0.38, 0.20, 5.10)))
    # Companion stem crown tips.
    tips.append(Vector((-0.80, -0.38, 4.25)))
    tips.append(Vector((-0.62, -0.34, 3.35)))

    # Dense cupped leaf clusters: 12 per primary tip, 7 per sub-tip.
    for tip in tips:
        for _ in range(12):
            off = Vector((rng.uniform(-0.86, 0.86), rng.uniform(-0.86, 0.86), rng.uniform(-0.38, 0.58)))
            rot = (math.radians(74) + rng.uniform(-0.50, 0.50), rng.uniform(-0.30, 0.30),
                   rng.uniform(0.0, 2.0 * math.pi))
            bm_leaf_card(bm, tip + off, rng.uniform(1.12, 1.84), rot, 1, uv_layer,
                         cup=rng.uniform(0.08, 0.20))

    for tip in sub_tips:
        for _ in range(6):
            off = Vector((rng.uniform(-0.62, 0.62), rng.uniform(-0.62, 0.62), rng.uniform(-0.28, 0.42)))
            rot = (math.radians(76) + rng.uniform(-0.45, 0.45), rng.uniform(-0.26, 0.26),
                   rng.uniform(0.0, 2.0 * math.pi))
            bm_leaf_card(bm, tip + off, rng.uniform(0.96, 1.50), rot, 1, uv_layer,
                         cup=rng.uniform(0.08, 0.18))

    uv_box(bm, [f for f in bm.faces if f.material_index == 0], tile=1.3)
    return finish("SM_AlienTree", bm, [bark, canopy],
                  shade_smooth_angle=math.radians(55), recalc=True)


def build_spire_tree():
    """Tall 8.4 m alien spire tree: fluted twisting trunk, tiered arching frond whorls with ridged rachis + crown plume."""
    bark = make_material("M_Spire_Bark", (0.22, 0.19, 0.16), roughness=0.85)
    frond = make_material("M_Spire_Frond", (0.14, 0.38, 0.24), roughness=0.6)
    bm = bmesh.new()
    rng = random.Random(SEED + 53)
    uv_layer = bm.loops.layers.uv.new("UVMap")

    # Subtle S-curved trunk with swelling base.
    bm_tube(bm, [(0.0, 0.0, -0.10), (0.07, 0.03, 1.8), (0.02, 0.08, 4.0),
                 (0.12, 0.05, 6.2), (0.15, 0.09, 8.25)],
            [0.40, 0.29, 0.22, 0.14, 0.055], segments=10, mat_index=0)

    # 7 arched prop roots.
    for i in range(7):
        a = 2.0 * math.pi * i / 7 + rng.uniform(-0.22, 0.22)
        dx, dy = math.cos(a), math.sin(a)
        r_out = 0.78 if i % 2 == 0 else 0.60
        bm_tube(bm, [(dx * 0.10, dy * 0.10, 0.62), (dx * r_out * 0.58, dy * r_out * 0.58, 0.22),
                     (dx * r_out, dy * r_out, -0.06)],
                [0.13, 0.065, 0.018], segments=5, mat_index=0)

    # Dead frond-boot stubs spiraling up the lower bare trunk for silhouette detail.
    for i in range(6):
        a = i * 1.07 + 0.4
        z = 1.25 + i * 0.30
        ox = 0.07 * (z / 8.25)
        oy = 0.03 * (z / 8.25)
        bm_tube(bm, [(ox, oy, z), (ox + math.cos(a) * 0.44, oy + math.sin(a) * 0.44, z + 0.10)],
                [0.065, 0.018], segments=4, mat_index=0)

    tiers = [
        (1.95, 2.65, 10), (3.05, 2.48, 10), (4.05, 2.15, 9), (5.00, 1.82, 8),
        (5.88, 1.52, 8), (6.68, 1.20, 7), (7.38, 0.92, 6), (7.92, 0.66, 6),
    ]
    for z, length, count in tiers:
        for i in range(count):
            yaw = 2.0 * math.pi * i / count + rng.uniform(-0.20, 0.20) + z * 0.14
            ox = 0.07 * (z / 8.25) if z < 4.0 else 0.02 + 0.13 * ((z - 4.0) / 4.25)
            oy = 0.03 * (z / 8.25) if z < 4.0 else 0.08 - 0.03 * ((z - 4.0) / 4.25)
            bm_frond_card(bm, length * rng.uniform(0.86, 1.14), 0.56, yaw,
                          rng.uniform(-0.20, 0.12), 1, uv_layer, origin=(ox, oy, z),
                          droop=rng.uniform(0.18, 0.28))

    # Upright crown rosette / apical plume.
    for i in range(7):
        yaw = 2.0 * math.pi * i / 7 + rng.uniform(-0.22, 0.22)
        bm_frond_card(bm, 0.96, 0.40, yaw, rng.uniform(0.68, 1.22), 1, uv_layer,
                      origin=(0.15, 0.09, 8.12), droop=-0.16)

    uv_box(bm, [f for f in bm.faces if f.material_index == 0], tile=1.3)
    return finish("SM_SpireTree", bm, [bark, frond],
                  shade_smooth_angle=math.radians(55), recalc=True)


def build_shrub():
    """Five-tier dense understory fern shrub with woody crown and cupped arching fronds."""
    frond = make_material("M_Shrub_Frond", (0.16, 0.42, 0.20), roughness=0.6)
    base = make_material("M_Shrub_Base", (0.24, 0.20, 0.17), roughness=0.85)
    bm = bmesh.new()
    rng = random.Random(SEED + 37)
    uv_layer = bm.loops.layers.uv.new("UVMap")

    bm_tube(bm, [(0.0, 0.0, -0.06), (0.02, 0.01, 0.28), (0.01, 0.0, 0.52)],
            [0.21, 0.12, 0.06], segments=7, mat_index=1)

    rings = (
        (12, 1.92, 0.66, 0.38, 0.12, 0.26),
        (10, 1.56, 0.58, 0.68, 0.20, 0.24),
        (9, 1.18, 0.48, 1.02, 0.30, 0.20),
        (7, 0.84, 0.38, 1.30, 0.42, 0.16),
        (5, 0.56, 0.30, 1.54, 0.54, 0.10),
    )
    for count, length, width, tilt, z, droop in rings:
        for i in range(count):
            yaw = 2.0 * math.pi * i / count + rng.uniform(-0.18, 0.18) + z * 0.5
            bm_frond_card(bm, length * rng.uniform(0.84, 1.16), width, yaw,
                          tilt + rng.uniform(-0.10, 0.10), 0, uv_layer, origin=(0.0, 0.0, z),
                          droop=droop)

    uv_box(bm, [f for f in bm.faces if f.material_index == 1], tile=0.6)
    return finish("SM_Shrub", bm, [frond, base], shade_smooth_angle=math.radians(50))


def build_grass_tuft():
    """SM_GrassTuft: dense 7-card alien grass clump for ecological ground cover."""
    mat = make_material("M_Grass_Card", (0.18, 0.40, 0.20), roughness=0.65)
    bm = bmesh.new()
    rng = random.Random(SEED + 109)
    uv_layer = bm.loops.layers.uv.new("UVMap")

    for i in range(10):
        yaw = math.pi * i / 10 + rng.uniform(-0.20, 0.20)
        off_r = 0.0 if i == 0 else rng.uniform(0.08, 0.26)
        off_a = rng.uniform(0.0, 2.0 * math.pi)
        ox = math.cos(off_a) * off_r
        oy = math.sin(off_a) * off_r
        w = rng.uniform(0.65, 0.98)
        h = rng.uniform(0.55, 0.88)
        bend = rng.uniform(0.06, 0.18)
        cy, sy = math.cos(yaw), math.sin(yaw)
        nx, ny = -sy, cy
        hw = w * 0.5
        rows = [
            (0.00, 0.00, -0.03),
            (0.55, bend * 0.45, h * 0.55),
            (1.00, bend, h),
        ]
        prev = None
        for v_uv, b_off, z in rows:
            va = bm.verts.new((ox - cy * hw + nx * b_off, oy - sy * hw + ny * b_off, z))
            vb = bm.verts.new((ox + cy * hw + nx * b_off, oy + sy * hw + ny * b_off, z))
            if prev is not None:
                pa, pb, pv = prev
                f = bm.faces.new([pa, pb, vb, va])
                f.material_index = 0
                for loop, uv in zip(f.loops, ((0.0, pv), (1.0, pv), (1.0, v_uv), (0.0, v_uv))):
                    loop[uv_layer].uv = uv
            prev = (va, vb, v_uv)

    return finish("SM_GrassTuft", bm, [mat], shade_smooth_angle=math.radians(60), recalc=True)


def build_bio_flora():
    """SM_BioFlora: cluster of 4 bioluminescent alien fungal canopies for pond & grove accents."""
    stalk = make_material("M_BioFlora_Stalk", (0.20, 0.18, 0.17), roughness=0.80)
    cap = make_material("M_BioFlora_Cap", (0.10, 0.52, 0.58), roughness=0.35,
                        emission=(0.14, 0.72, 0.82), emission_strength=1.4)
    bm = bmesh.new()
    rng = random.Random(SEED + 127)

    specs = [
        ((0.00, 0.00), 1.15, 0.52, 0.10),
        ((0.38, 0.22), 0.78, 0.36, 0.22),
        ((-0.34, 0.26), 0.65, 0.31, 0.24),
        ((0.14, -0.36), 0.52, 0.25, 0.20),
    ]
    for (ox, oy), height, cap_r, lean in specs:
        ang = math.atan2(oy, ox) if (ox or oy) else rng.uniform(0.0, 2.0 * math.pi)
        dx, dy = math.cos(ang) * lean, math.sin(ang) * lean
        p0 = Vector((ox, oy, -0.04))
        p1 = Vector((ox + dx * 0.45, oy + dy * 0.45, height * 0.48))
        p2 = Vector((ox + dx, oy + dy, height))
        bm_tube(bm, [p0, p1, p2], [cap_r * 0.16, cap_r * 0.11, cap_r * 0.08], segments=7, mat_index=0)

        # Ribbed umbrella cap
        tmp = bmesh.new()
        bmesh.ops.create_uvsphere(tmp, u_segments=14, v_segments=7, radius=cap_r)
        for v in tmp.verts:
            if v.co.z < 0.0:
                v.co.z *= 0.24
            else:
                v.co.z *= 0.46
            rib = 1.0 + 0.08 * math.sin(math.atan2(v.co.y, v.co.x) * 7.0)
            v.co.x *= rib
            v.co.y *= rib
            v.co += p2 + Vector((0.0, 0.0, cap_r * 0.06))
        for f in _append(bm, tmp):
            f.material_index = 1
        tmp.free()

    uv_box(bm, bm.faces[:], tile=0.8)
    return finish("SM_BioFlora", bm, [stalk, cap], shade_smooth_angle=math.radians(55), recalc=True)


def build_star_dome():
    """SM_StarDome: unit-radius lat-long sphere (scaled x2200 in the level) for the star field."""
    mat = make_material("M_Stars", (0.02, 0.02, 0.03), roughness=1.0,
                        emission=(0.55, 0.60, 0.80), emission_strength=1.0)
    bm = bmesh.new()
    uvl = bm.loops.layers.uv.new("UVMap")
    segs, rings = 48, 24

    top = bm.verts.new((0.0, 0.0, 1.0))
    bottom = bm.verts.new((0.0, 0.0, -1.0))
    ring_verts = []
    for j in range(1, rings):
        theta = math.pi * j / rings
        ring = []
        for i in range(segs):
            phi = 2.0 * math.pi * i / segs
            ring.append(bm.verts.new((math.sin(theta) * math.cos(phi),
                                      math.sin(theta) * math.sin(phi),
                                      math.cos(theta))))
        ring_verts.append(ring)

    def add_face(verts, uvs):
        f = bm.faces.new(verts)
        for loop, uv in zip(f.loops, uvs):
            loop[uvl].uv = uv
        return f

    for i in range(segs):
        i2 = (i + 1) % segs
        add_face([top, ring_verts[0][i], ring_verts[0][i2]],
                 (((i + 0.5) / segs, 0.0), (i / segs, 1.0 / rings), ((i + 1) / segs, 1.0 / rings)))
    for j in range(len(ring_verts) - 1):
        v0 = 1.0 - (j + 1) / rings
        v1 = 1.0 - (j + 2) / rings
        for i in range(segs):
            i2 = (i + 1) % segs
            add_face([ring_verts[j][i], ring_verts[j][i2], ring_verts[j + 1][i2], ring_verts[j + 1][i]],
                     ((i / segs, v0), ((i + 1) / segs, v0), ((i + 1) / segs, v1), (i / segs, v1)))
    last = ring_verts[-1]
    for i in range(segs):
        i2 = (i + 1) % segs
        add_face([bottom, last[i2], last[i]],
                 (((i + 0.5) / segs, 1.0), ((i + 1) / segs, 1.0 - (rings - 1) / rings),
                  (i / segs, 1.0 - (rings - 1) / rings)))
    return finish("SM_StarDome", bm, [mat], shade_smooth_angle=math.radians(80))


def build_ruin_pillar():
    """Broken ancient pillar: stepped plinth, three shifted drum sections, chipped top."""
    stone = make_material("M_Ruin_Stone", (0.42, 0.40, 0.37), roughness=0.85)
    bm = bmesh.new()
    bm_box(bm, (1.15, 1.15, 0.26), loc=(0, 0, 0.13))
    bm_box(bm, (0.95, 0.95, 0.18), loc=(0, 0, 0.35))
    drums = [
        (0.44, 1.55, 0.38, 0.35, 0.0, 0.0, 0.0, 0.0),
        (1.55, 2.75, 0.35, 0.31, 0.02, -0.02, 0.02, 0.01),
        (2.75, 3.75, 0.31, 0.26, -0.03, 0.02, 0.04, 0.0),
    ]
    for z0, z1, r0, r1, dx, dy, ox, oy in drums:
        bm_tube(bm, [(ox, oy, z0), (ox + dx, oy + dy, z1)], [r0, r1], segments=8)
    bm_box(bm, (0.50, 0.42, 0.14), loc=(0.06, 0.0, 3.82), rot=(0.18, 0.05, 0.3))
    uv_box(bm, bm.faces[:], tile=1.4)
    return finish("SM_RuinPillar", bm, [stone], shade_smooth_angle=math.radians(40))


def build_monolith():
    """Obsidian monolith: tall tapered slab on a low step, glassy dark stone."""
    ob = make_material("M_Monolith", (0.10, 0.11, 0.13), roughness=0.30, metallic=0.10)
    bm = bmesh.new()
    bm_box(bm, (1.75, 0.95, 0.32), loc=(0, 0, 0.16))
    bm_box(bm, (1.30, 0.55, 4.60), loc=(0, 0, 2.62), taper=0.80)
    uv_box(bm, bm.faces[:], tile=1.6)
    return finish("SM_Monolith", bm, [ob], shade_smooth_angle=math.radians(20))


def build_dust_mote():
    """SM_DustMote: subtle 4.5 cm crossed atmospheric speck (prevents floating card artifacts)."""
    mat = make_material("M_Dust", (0.85, 0.80, 0.70), roughness=1.0,
                        emission=(0.85, 0.80, 0.70), emission_strength=0.45)
    bm = bmesh.new()
    uvl = bm.loops.layers.uv.new("UVMap")
    h = 0.0225
    for yaw in (0.0, math.pi / 2):
        verts = []
        for x, z in ((-h, -h), (h, -h), (h, h), (-h, h)):
            v = Vector((x, 0.0, z))
            v.rotate(Euler((0.0, 0.0, yaw), "XYZ"))
            verts.append(bm.verts.new(v))
        f = bm.faces.new(verts)
        for loop, uv in zip(f.loops, ((0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0))):
            loop[uvl].uv = uv
    return finish("SM_DustMote", bm, [mat])


def build_water_plane():
    """SM_WaterPlane: 28 m irregular-shoreline organic pond with vertex-colour shore fade (R/G = center depth, A = 1)."""
    mat = make_material("M_Water", (0.02, 0.10, 0.12), roughness=0.05)
    bm = bmesh.new()
    uvl = bm.loops.layers.uv.new("UVMap")
    segs = 72
    center = bm.verts.new((0.0, 0.0, 0.0))
    rings = []
    fracs = (0.30, 0.55, 0.74, 0.88, 1.0)
    for frac in fracs:
        ring = []
        for i in range(segs):
            ang = 2.0 * math.pi * i / segs
            wobble = 1.0 + 0.12 * math.sin(ang * 3.0 + 0.4) + 0.07 * math.cos(ang * 5.0 - 0.9)
            r = 28.0 * frac * (1.0 + (wobble - 1.0) * frac)
            ring.append(bm.verts.new((math.cos(ang) * r, math.sin(ang) * r, 0.0)))
        rings.append(ring)

    def face(vs):
        f = bm.faces.new(vs)
        for loop in f.loops:
            loop[uvl].uv = (loop.vert.co.x / 6.0, loop.vert.co.y / 6.0)
        return f

    r0, r1, r2, r3, r4 = rings
    for i in range(segs):
        i2 = (i + 1) % segs
        face([center, r0[i], r0[i2]])
        face([r0[i], r1[i], r1[i2], r0[i2]])
        face([r1[i], r2[i], r2[i2], r1[i2]])
        face([r2[i], r3[i], r3[i2], r2[i2]])
        face([r3[i], r4[i], r4[i2], r3[i2]])

    obj = finish("SM_WaterPlane", bm, [mat], shade_smooth_angle=math.radians(80))
    # Vertex colour: R = shore fade (1 at center -> 0 at outer rim, drives water opacity/shallow tint),
    # G = depth tint factor, B = ripple-phase variation, A = 1.
    try:
        mesh = obj.data
        col = mesh.color_attributes.new(name="Col", type="BYTE_COLOR", domain="CORNER")
        for poly in mesh.polygons:
            for li in poly.loop_indices:
                co = mesh.vertices[mesh.loops[li].vertex_index].co
                rr = min(1.0, math.hypot(co.x, co.y) / 28.0)
                fade = max(0.0, min(1.0, 1.0 - rr ** 1.35))
                ripple = 0.5 + 0.5 * math.sin(co.x * 0.55 + co.y * 0.35)
                col.data[li].color = (fade, fade, ripple, 1.0)
        try:
            mesh.color_attributes.active_color = col
        except Exception:  # noqa: BLE001
            pass
        for poly in mesh.polygons:
            poly.use_smooth = True
    except Exception as exc:  # noqa: BLE001
        print(f"WARN water vertex colours skipped: {exc}")
    return obj


def build_rain_streak():
    """SM_RainStreak: one 5x70 cm vertical quad card, UV 0..1 for the T_Rain streak texture."""
    mat = make_material("M_Rain", (0.80, 0.86, 0.92), roughness=1.0,
                        emission=(0.80, 0.86, 0.92), emission_strength=1.0)
    bm = bmesh.new()
    uvl = bm.loops.layers.uv.new("UVMap")
    hw, hh = 0.025, 0.35
    verts = [bm.verts.new((-hw, 0.0, -hh)), bm.verts.new((hw, 0.0, -hh)),
             bm.verts.new((hw, 0.0, hh)), bm.verts.new((-hw, 0.0, hh))]
    f = bm.faces.new(verts)
    for loop, uv in zip(f.loops, ((0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0))):
        loop[uvl].uv = uv
    return finish("SM_RainStreak", bm, [mat])


def build_workbench():
    """Frontier survey workshop: braced field bench with angled instrument console, tool rail,
    canisters, stabiliser feet and amber indicator strips (not a flat office desk)."""
    body = make_material("M_Bench_Body", (0.30, 0.33, 0.37), roughness=0.46, metallic=0.62)
    trim = make_material("M_Bench_Trim", (0.92, 0.62, 0.16), roughness=0.30, metallic=0.30,
                         emission=(1.0, 0.55, 0.10), emission_strength=1.0)
    bm = bmesh.new()

    # Heavy field-bench top on four splayed A-frame stabilisers (industrial survey rig).
    assign(0, bm_box(bm, (1.52, 0.86, 0.11), loc=(0, 0, 0.98)))
    assign(0, bm_box(bm, (1.34, 0.70, 0.07), loc=(0, 0, 0.88)))
    for sx in (-1, 1):
        for sy in (-1, 1):
            assign(0, bm_box(bm, (0.10, 0.10, 0.92), loc=(sx * 0.62, sy * 0.32, 0.44),
                             rot=(0.0, 0.0, math.radians(sx * 6.0)), taper=0.86))
            # Foot pads with rocker profile so the bench reads grounded, not floating.
            assign(0, bm_cyl(bm, 0.13, 0.07, loc=(sx * 0.65, sy * 0.34, 0.035), segments=10))
        # Diagonal gusset braces under the top on both flanks.
        assign(0, bm_box(bm, (0.06, 0.76, 0.06), loc=(sx * 0.60, 0.0, 0.80),
                         rot=(math.radians(18), 0.0, 0.0)))
    assign(0, bm_box(bm, (1.28, 0.08, 0.08), loc=(0, -0.34, 0.46)))
    assign(0, bm_box(bm, (1.28, 0.08, 0.08), loc=(0, 0.34, 0.46)))

    # Rear instrument mast: slanted backboard + overhead tool rail + side canister rack.
    assign(0, bm_box(bm, (1.44, 0.07, 0.72), loc=(0, 0.36, 1.32), rot=(math.radians(-8), 0.0, 0.0)))
    assign(0, bm_cyl(bm, 0.045, 1.46, loc=(0, 0.40, 1.68), rot=(0.0, math.radians(90), 0.0), segments=8))
    for k in range(3):
        # Hanging tool silhouettes (probe wand, cutter head, wrench) off the overhead rail.
        tx = -0.46 + k * 0.42
        assign(1, bm_box(bm, (0.05, 0.05, 0.20), loc=(tx, 0.40, 1.56)))
        assign(0, bm_box(bm, (0.10, 0.08, 0.28), loc=(tx, 0.40, 1.33), taper=0.7))
    # Angled holographic console arm on the right side of the bench.
    assign(0, bm_box(bm, (0.36, 0.30, 0.14), loc=(0.52, -0.10, 1.12), rot=(math.radians(-22), 0.0, 0.0)))
    assign(1, bm_box(bm, (0.30, 0.02, 0.20), loc=(0.52, -0.11, 1.22), rot=(math.radians(-22), 0.0, 0.0)))
    # Sample canisters on the left shelf.
    for c in range(3):
        assign(0, bm_cyl(bm, 0.07, 0.26, loc=(-0.56 + c * 0.17, 0.16, 1.16), segments=10))
        assign(1, bm_cyl(bm, 0.035, 0.045, loc=(-0.56 + c * 0.17, 0.16, 1.31), segments=8))
    # Front amber status strip + drawer handles.
    assign(1, bm_box(bm, (1.10, 0.025, 0.035), loc=(0.0, -0.435, 0.93)))
    for sx in (-1, 1):
        assign(1, bm_box(bm, (0.20, 0.03, 0.03), loc=(sx * 0.30, -0.36, 0.70)))

    uv_box(bm, bm.faces[:], tile=0.85)
    return finish("SM_Workbench", bm, [body, trim], shade_smooth_angle=math.radians(28))


def build_vendor_terminal():
    """Frontier supply terminal: weighted base plinth, ribbed pedestal column, cantilevered
    hood over a tilted dual-bay lit screen, side conduits and amber status bars (field kiosk
    silhouette, not an office desk terminal)."""
    body = make_material("M_Vendor_Body", (0.20, 0.22, 0.26), roughness=0.42, metallic=0.60)
    screen = make_material("M_Vendor_Screen", (0.05, 0.07, 0.09), roughness=0.18,
                           emission=(0.10, 0.42, 0.48), emission_strength=0.9)
    trim = make_material("M_Vendor_Trim", (0.95, 0.62, 0.16), roughness=0.30, metallic=0.20,
                         emission=(1.0, 0.55, 0.12), emission_strength=1.1)
    bm = bmesh.new()

    # Wide weighted base with chamfered footprint and bolt lugs.
    assign(0, bm_box(bm, (1.36, 0.86, 0.14), loc=(0, 0, 0.07)))
    assign(0, bm_box(bm, (1.12, 0.64, 0.12), loc=(0, 0, 0.20), taper=0.86))
    for sx in (-1, 1):
        for sy in (-1, 1):
            assign(0, bm_cyl(bm, 0.075, 0.05, loc=(sx * 0.56, sy * 0.36, 0.16), segments=8))

    # Ribbed pedestal column (three stacked collars narrow -> wide).
    assign(0, bm_box(bm, (0.70, 0.40, 0.44), loc=(0, 0, 0.48), taper=0.88))
    assign(0, bm_box(bm, (0.82, 0.46, 0.07), loc=(0, 0, 0.72)))
    assign(0, bm_box(bm, (0.62, 0.36, 0.40), loc=(0, 0, 0.95), taper=1.08))
    # Slanted screen bay: backing plate + angled display + hood visor.
    assign(0, bm_box(bm, (1.02, 0.10, 0.62), loc=(0, -0.04, 1.38), rot=(math.radians(-16), 0.0, 0.0)))
    assign(1, bm_box(bm, (0.86, 0.025, 0.44), loc=(0, -0.095, 1.385), rot=(math.radians(-16), 0.0, 0.0)))
    assign(0, bm_box(bm, (1.10, 0.26, 0.06), loc=(0, -0.10, 1.70), rot=(math.radians(12), 0.0, 0.0)))
    # Side conduit tubes arcing from pedestal into the screen bay.
    for sx in (-1, 1):
        assign(0, bm_cyl(bm, 0.035, 0.52, loc=(sx * 0.38, 0.02, 1.12), rot=(0.0, 0.0, math.radians(sx * 12)),
                         segments=8))
    # Lower interaction shelf and amber scanner strip.
    assign(0, bm_box(bm, (0.78, 0.32, 0.06), loc=(0, -0.24, 0.86), rot=(math.radians(-12), 0.0, 0.0)))
    assign(2, bm_box(bm, (0.66, 0.025, 0.035), loc=(0, -0.395, 0.865), rot=(math.radians(-12), 0.0, 0.0)))
    assign(2, bm_box(bm, (0.90, 0.04, 0.045), loc=(0, -0.10, 1.72), rot=(math.radians(12), 0.0, 0.0)))

    uv_box(bm, bm.faces[:], tile=0.85)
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


# Pond centre/radius in metres — keep in sync with LF_Pond in make_landing_basin.py.
POND_X, POND_Y, POND_R = 45.0, 78.0, 22.0


def basin_terrain_height(x, y):
    """Height in metres for the Landing Basin terrain.

    Playable floor (r <= 205 m) remains at Z=0 except for the recessed pond hollow (-0.70 m)
    and low natural shoreline berm around (45, 78) m. Beyond r=205 m the terrain rises into
    a dramatic eroded crater rim (25-68 m) with a sightline saddle toward bearing 35 deg.
    """
    r = math.hypot(x, y)
    if r <= 205.0:
        dp = math.hypot(x - POND_X, y - POND_Y)
        if dp < POND_R + 12.0:
            ang = math.atan2(y - POND_Y, x - POND_X)
            eff_r = POND_R * (1.0 + 0.11 * math.sin(ang * 3.0 + 0.4) + 0.06 * math.cos(ang * 5.0 - 0.9))
            if dp < eff_r:
                # Recessed pond basin (-0.70 m center) so LF_Pond at Z=-0.14 m sits cleanly inside.
                t_bed = 1.0 - _terr_smoothstep(eff_r * 0.42, eff_r, dp)
                return -0.70 * t_bed
            t_in = _terr_smoothstep(eff_r - 0.5, eff_r + 3.0, dp)
            t_out = 1.0 - _terr_smoothstep(eff_r + 5.0, eff_r + 11.0, dp)
            return 0.48 * t_in * t_out
        return 0.0

    th = math.atan2(y, x)
    t = _terr_smoothstep(205.0, 315.0, r)
    rim = (42.0 + 18.0 * math.sin(3.0 * th + 0.7)
           + 9.5 * math.sin(5.0 * th + 2.1)
           + 5.5 * math.sin(8.0 * th + 4.2))
    d = ((th - math.radians(35.0) + math.pi) % (2.0 * math.pi)) - math.pi
    saddle = 1.0 - 0.52 * math.exp(-((d / 0.45) ** 2))
    rim *= saddle
    n1 = _terr_noise(x / 92.0 + 10.3, y / 92.0 - 4.7, 11) - 0.5
    n2 = _terr_noise(x / 32.0 - 3.1, y / 32.0 + 8.2, 23) - 0.5
    n3 = abs(_terr_noise(x / 18.0 + 4.1, y / 18.0 - 6.3, 47) - 0.5) * 2.0
    h = t * max(16.0, rim) * (1.0 + 0.78 * n1) + t * (4.2 * n2 + 2.8 * n3)
    if r > 315.0:
        u = _terr_smoothstep(315.0, 480.0, r)
        h += u * (14.0 + 16.0 * _terr_noise(x / 68.0 + 5.0, y / 68.0 + 9.0, 31))
        h += u * 10.0 * _terr_noise(x / 24.0, y / 24.0, 41)
    return max(h, 0.0)


def build_basin_terrain():
    """SM_BasinTerrain: 960 m square heightfield, 241x241 vertices (4.0 m grid).

    Vertex color channels match M_Terrain 4-layer splat shader exactly:
      R = Rock weight (rim slopes + rocky patches)
      G = Moss weight (ecological grove zones + moist hollows)
      B = DampSoil weight (pond shoreline + low moisture belts)
      A = Macro tonal variation (0.76..1.16 mapped into 0..1)
    """
    mat = make_material("M_Terrain", (0.34, 0.31, 0.24), roughness=0.95)
    n = 241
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

    try:
        uv = mesh.uv_layers.new(name="UVMap")
        for poly in mesh.polygons:
            for li in poly.loop_indices:
                vx, vy, _vz = verts[mesh.loops[li].vertex_index]
                # 2.5 m tile period: reduces stretched normal patterns across 960 m terrain
                uv.data[li].uv = (vx / 2.5, vy / 2.5)
    except Exception as exc:  # noqa: BLE001
        print(f"WARN terrain UVs skipped: {exc}")

    try:
        col = mesh.color_attributes.new(name="Col", type="BYTE_COLOR", domain="CORNER")
        for poly in mesh.polygons:
            for li in poly.loop_indices:
                vi = mesh.loops[li].vertex_index
                vx, vy, vz = verts[vi]
                dp = math.hypot(vx - POND_X, vy - POND_Y)
                # R: Rock weight — 0 on flat floor except sparse gravel outcrops, 1 on steep crater rim.
                rock_rim = _terr_smoothstep(1.8, 16.0, vz)
                rock_noise = _terr_noise(vx / 38.0 + 2.3, vy / 38.0 - 5.1, 61)
                rock_patch = _terr_smoothstep(0.68, 0.86, rock_noise) * 0.65
                w_rock = max(0.0, min(1.0, max(rock_rim, rock_patch)))

                # G: Moss weight — organic groves & pond outer ring, absent on high rock cliffs.
                patch = _terr_noise(vx / 52.0 + 3.7, vy / 52.0 - 1.9, 53)
                mottle = _terr_noise(vx / 13.0 + 1.3, vy / 13.0 + 6.1, 71)
                pond_moss = (1.0 - _terr_smoothstep(POND_R + 4.0, POND_R + 28.0, dp)) * 0.80
                grove_moss = _terr_smoothstep(0.46, 0.70, patch) * (0.40 + 0.60 * mottle) * 0.95
                w_moss = max(0.0, min(1.0, max(pond_moss, grove_moss) * (1.0 - rock_rim * 0.88)))

                # B: DampSoil weight — pond bed & shoreline + damp low pockets.
                pond_damp = 1.0 - _terr_smoothstep(POND_R - 2.0, POND_R + 14.0, dp)
                damp_noise = _terr_noise(vx / 44.0 - 7.1, vy / 44.0 + 3.3, 83)
                pocket_damp = _terr_smoothstep(0.66, 0.85, damp_noise) * 0.55 * (1.0 - rock_rim)
                w_damp = max(0.0, min(1.0, max(pond_damp, pocket_damp)))

                # A: Macro tonal variation (encoded 0..1 around 0.5 neutral).
                macro = _terr_noise(vx / 85.0 - 1.4, vy / 85.0 + 4.9, 97)
                detail = _terr_noise(vx / 22.0 + 6.2, vy / 22.0 - 2.8, 103)
                w_macro = max(0.0, min(1.0, 0.15 + 0.70 * (0.65 * macro + 0.35 * detail)))

                col.data[li].color = (w_rock, w_moss, w_damp, w_macro)
        try:
            mesh.color_attributes.active_color = col
        except Exception:  # noqa: BLE001
            pass
    except Exception as exc:  # noqa: BLE001
        print(f"WARN terrain vertex colours skipped: {exc}")

    return obj


def build_distant_mountains():
    """SM_DistantMountains: layered 360-deg mountain ranges with true depth.

    Layer 1 (outer ring): r=460..1850 m ridged skyline, peaks up to ~450 m.
    Layer 2 (inner ridge): r=520..1180 m closer, sharper, taller-shouldered foothills so the
    horizon reads as overlapping ridges receding into aerial haze instead of a single ring.
    Collision is disabled for both in import_assets.py (NO_COLLISION_ASSETS) and on the actors.
    """
    mat = make_material("M_DistantRock", (0.20, 0.22, 0.26), roughness=0.92)
    bm = bmesh.new()
    uvl = bm.loops.layers.uv.new("UVMap")

    def add_range(r_min, r_max, ang_segs, rad_rings, peak_scale, seed_bias, base_z, uv_tile,
                  peak_env_pow, rad_exp, z_floor=-15.0):
        grid = []
        for j in range(rad_rings):
            tf = j / (rad_rings - 1)
            r = r_min + (r_max - r_min) * (tf ** rad_exp)
            ring = []
            for i in range(ang_segs):
                th = 2.0 * math.pi * i / ang_segs
                x = math.cos(th) * r
                y = math.sin(th) * r
                # Ridged multi-octave ranges with distinct valleys and alien spires.
                n_base = _terr_noise(x / 420.0 + 3.1 + seed_bias, y / 420.0 - 2.4, 211)
                n_ridge = 1.0 - abs(_terr_noise(x / 240.0 - 5.2, y / 240.0 + 1.8 + seed_bias, 223) * 2.0 - 1.0)
                n_crag = 1.0 - abs(_terr_noise(x / 110.0 + 8.7, y / 110.0 - 4.3, 239) * 2.0 - 1.0)
                peak_env = math.sin(tf * math.pi) ** peak_env_pow
                azimuth_mod = 0.78 + 0.34 * math.sin(3.0 * th - 0.5) + 0.22 * math.cos(7.0 * th + 1.3)
                z = base_z + peak_env * azimuth_mod * peak_scale * (
                    115.0 + 145.0 * (n_ridge ** 1.6) + 75.0 * n_base + 38.0 * (n_crag ** 2.0))
                if j == 0:
                    z = z_floor + 7.0
                elif j == rad_rings - 1:
                    z = z_floor - 20.0
                ring.append(bm.verts.new((x, y, max(z, z_floor))))
            grid.append(ring)
        for j in range(rad_rings - 1):
            for i in range(ang_segs):
                i2 = (i + 1) % ang_segs
                v00 = grid[j][i]
                v10 = grid[j][i2]
                v11 = grid[j + 1][i2]
                v01 = grid[j + 1][i]
                f = bm.faces.new([v00, v10, v11, v01])
                f.material_index = 0
                for loop in f.loops:
                    loop[uvl].uv = (loop.vert.co.x / uv_tile, loop.vert.co.y / uv_tile)

    # Outer continuous horizon range (460..1850 m) peaking around 330-ish m, extended by ridges.
    add_range(460.0, 1850.0, 144, 14, 1.55, 0.0, -15.0, 65.0, 0.72, 1.25, z_floor=-15.0)
    # Inner foreground ridge layer (520..1180 m): sparser azimuth ring, lower skirt so it overlaps
    # the outer range without holes; rises to distinct secondary peaks (~190-260 m).
    add_range(520.0, 1180.0, 120, 10, 1.02, 37.0, -6.0, 52.0, 0.95, 1.08, z_floor=-10.0)

    return finish("SM_DistantMountains", bm, [mat], shade_smooth_angle=math.radians(38), recalc=True)


def build_habitat_pod():
    """SM_HabitatPod: modular sci-fi frontier shelter (4.2 x 4.2 x 3.1 m, centered at Z=0).

    Vertically centered around Z=0 (-1.50..+1.60 m) to match ALFStructure's +150 cm actor origin
    without shifting ground contact, collision footprint, or persisted coordinates.
    """
    hull = make_material("M_Hab_Hull", (0.32, 0.35, 0.39), roughness=0.46, metallic=0.62)
    trim = make_material("M_Hab_Trim", (0.16, 0.18, 0.21), roughness=0.58, metallic=0.48)
    window = make_material("M_Hab_Window", (0.06, 0.12, 0.16), roughness=0.14, metallic=0.10,
                           emission=(0.75, 0.56, 0.28), emission_strength=0.95)
    beacon = make_material("M_Hab_Status", (0.10, 0.55, 0.65), roughness=0.22,
                           emission=(0.18, 0.82, 0.96), emission_strength=1.6)
    bm = bmesh.new()

    # Heavy foundation plinth + 4 corner landing struts (base sits at Z = -1.50 m).
    assign(1, bm_box(bm, (4.10, 4.10, 0.32), loc=(0.0, 0.0, -1.34)))
    for sx in (-1, 1):
        for sy in (-1, 1):
            assign(1, bm_box(bm, (0.48, 0.48, 0.42), loc=(sx * 1.92, sy * 1.92, -1.29)))
            assign(1, bm_box(bm, (0.28, 0.28, 2.45), loc=(sx * 1.88, sy * 1.88, -0.05)))

    # Tapered armored main cabin + sloped roof crown.
    assign(0, bm_box(bm, (3.85, 3.85, 2.20), loc=(0.0, 0.0, -0.08), taper=0.93))
    assign(1, bm_box(bm, (3.35, 3.35, 0.36), loc=(0.0, 0.0, 1.18), taper=0.84))

    # Armored airlock vestibule on -Y face + cyan status light bar above door.
    assign(1, bm_box(bm, (1.45, 0.52, 2.05), loc=(0.0, -1.96, -0.22)))
    assign(0, bm_box(bm, (1.05, 0.14, 1.82), loc=(0.0, -2.18, -0.32)))
    assign(3, bm_box(bm, (1.12, 0.08, 0.09), loc=(0.0, -2.20, 0.68)))

    # Reinforced panoramic viewport windows on +X and -X walls.
    for sx in (-1, 1):
        assign(1, bm_box(bm, (0.14, 1.85, 0.78), loc=(sx * 1.92, 0.0, 0.22)))
        assign(2, bm_box(bm, (0.08, 1.65, 0.58), loc=(sx * 1.97, 0.0, 0.22)))

    # Roof HVAC / solar pack + comms mast.
    assign(1, bm_box(bm, (1.65, 1.25, 0.28), loc=(-0.45, 0.35, 1.46)))
    assign(0, bm_cyl(bm, 0.06, 0.95, loc=(1.05, 0.95, 1.65), segments=8))
    assign(3, bm_box(bm, (0.14, 0.14, 0.14), loc=(1.05, 0.95, 2.15)))

    uv_box(bm, bm.faces[:], tile=1.2)
    return finish("SM_HabitatPod", bm, [hull, trim, window, beacon], shade_smooth_angle=math.radians(28))


def build_aether_beacon():
    """SM_AetherBeacon: tall sci-fi frontier relay spire (1.6 x 1.6 x 8.1 m, centered at Z=0).

    Vertically centered around Z=0 (-4.00..+4.10 m) to match ALFStructure's +400 cm beacon origin.
    """
    hull = make_material("M_Beacon_Hull", (0.28, 0.31, 0.36), roughness=0.42, metallic=0.68)
    trim = make_material("M_Beacon_Trim", (0.14, 0.16, 0.19), roughness=0.55, metallic=0.52)
    core = make_material("M_Beacon_Core", (0.12, 0.75, 0.92), roughness=0.12, metallic=0.15,
                         emission=(0.24, 0.88, 1.00), emission_strength=3.2)
    bm = bmesh.new()

    # Stepped octagonal foundation plinth anchored at Z = -4.00 m.
    assign(1, bm_cyl(bm, 0.98, 0.42, loc=(0.0, 0.0, -3.79), segments=8))
    assign(0, bm_cyl(bm, 0.76, 0.55, loc=(0.0, 0.0, -3.30), segments=8))

    # Tapered ribbed alloy relay mast.
    bm_tube(bm, [(0.0, 0.0, -3.10), (0.0, 0.0, -0.40), (0.0, 0.0, 2.10), (0.0, 0.0, 3.85)],
            [0.44, 0.30, 0.22, 0.08], segments=8, mat_index=0)

    # Four armored stabilizer buttresses around the lower mast.
    for i in range(4):
        ang = math.pi * 0.5 * i + math.pi * 0.25
        cx, cy = math.cos(ang), math.sin(ang)
        assign(1, bm_box(bm, (0.22, 0.75, 2.40), loc=(cx * 0.48, cy * 0.48, -2.50),
                         rot=(0.0, 0.0, ang + math.pi * 0.5), taper=0.55))

    # Glowing aether crystal energy core + emitter rings near the crown.
    assign(2, bm_cyl(bm, 0.26, 1.35, loc=(0.0, 0.0, 2.55), segments=6))
    for rz in (1.85, 2.55, 3.25):
        assign(1, bm_cyl(bm, 0.52, 0.12, loc=(0.0, 0.0, rz), segments=8))

    # Top transceiver spire finial.
    assign(2, bm_cyl(bm, 0.10, 0.45, loc=(0.0, 0.0, 3.92), segments=6))

    uv_box(bm, bm.faces[:], tile=1.4)
    return finish("SM_AetherBeacon", bm, [hull, trim, core], shade_smooth_angle=math.radians(24))


def build_hero_crystal_spire():
    """SM_HeroCrystalSpire: monumental 18.5 m tilted alien crystal monolith + fractured basalt collar."""
    rock = make_material("M_Spire_Basalt", (0.14, 0.15, 0.17), roughness=0.90)
    crystal = make_material("M_Spire_Crystal", (0.28, 0.62, 0.88), roughness=0.14, metallic=0.06,
                            emission=(0.24, 0.72, 0.98), emission_strength=1.45)
    core = make_material("M_Spire_Core", (0.48, 0.82, 1.00), roughness=0.10, metallic=0.08,
                         emission=(0.45, 0.88, 1.00), emission_strength=2.6)
    bm = bmesh.new()
    uvl = bm.loops.layers.uv.new("UVMap")
    rng = random.Random(7701)

    # Heavy fractured basalt collar sunk -1.6 m so the landmark seats cleanly on sloped ridges.
    # Cycle 11: the smooth 5-lobe sphere collar read as an "egg-shaped grey boulder" in the
    # QA review; replaced with the same angular stratified-basalt construction used by
    # SM_Rock/SM_RockOutcrop (strata banding, cleavage planes, stepped ledges, flat top snap).
    collar_lobes = [
        ((0.0, 0.0, 0.4), 3.8, (1.34, 1.10, 0.60)),
        ((2.6, -1.7, -0.4), 2.6, (1.28, 1.12, 0.58)),
        ((-2.7, 1.5, 0.0), 2.8, (1.30, 1.06, 0.60)),
        ((-1.3, -2.7, -0.6), 2.3, (1.18, 1.08, 0.56)),
        ((1.9, 2.5, -0.4), 2.5, (1.22, 1.12, 0.58)),
    ]
    for li, (loc, radius, sc) in enumerate(collar_lobes):
        tmp = bmesh.new()
        bmesh.ops.create_icosphere(tmp, subdivisions=3, radius=radius)
        ang = li * 0.87
        for v in tmp.verts:
            co = v.co
            # Horizontal strata banding + stepped shelf ledges (same recipe as SM_Rock).
            z_band = co.z * 1.9 + co.x * 0.85 + co.y * 0.55
            strata = 0.90 + 0.14 * math.sin(z_band)
            ledge = 0.06 * math.tanh(math.sin(z_band * 1.7) * 3.0)
            # Angular facet cleaves from intersecting plane directions (no smooth egg).
            cleave_a = abs(math.sin(co.x * 1.05 + co.y * 0.72 + 0.4 + ang))
            cleave_b = abs(math.cos(co.x * 0.62 - co.y * 1.0 + 0.9))
            ridge = 0.80 + 0.22 * cleave_a + 0.10 * cleave_b
            co *= (strata * ridge + ledge) * (0.93 + 0.14 * ((math.sin(co.x * 3.1 + co.y * 2.3) * 0.5 + 0.5)))
            co.x *= sc[0]
            co.y *= sc[1]
            co.z *= sc[2]
            if co.z > radius * 0.32:
                co.z = radius * 0.20 + (co.z - radius * 0.20) * 0.62
            if co.z < -radius * 0.50:
                co.z = -radius * 0.50
            co += Vector(loc)
        for f in _append(bm, tmp):
            f.material_index = 0
        tmp.free()
    uv_box(bm, bm.faces[:], tile=0.22)

    # Monumental tilted main hexagonal spire + bright inner core shard.
    main_axis = Vector((0.26, 0.14, 0.955)).normalized()
    _bm_crystal_prism(bm, Vector((0.0, 0.0, 0.2)), main_axis, 18.5, 2.05, 1, uvl, rng)
    _bm_crystal_prism(bm, Vector((0.55, 0.30, 1.1)), main_axis, 13.8, 1.05, 2, uvl, rng)

    # Flanking crystalline satellite spires radiating out of the basalt collar.
    satellites = [
        (Vector((1.9, -1.1, 0.1)), Vector((0.46, -0.22, 0.86)), 10.6, 1.15, 1),
        (Vector((-2.0, 1.0, 0.2)), Vector((-0.34, 0.28, 0.90)), 9.4, 1.05, 1),
        (Vector((1.2, 1.8, 0.0)), Vector((0.30, 0.44, 0.85)), 7.8, 0.88, 2),
        (Vector((-1.3, -1.8, -0.1)), Vector((-0.26, -0.45, 0.85)), 6.9, 0.82, 1),
        (Vector((2.7, 0.4, -0.2)), Vector((0.58, 0.10, 0.81)), 5.8, 0.70, 1),
        (Vector((-0.4, 2.3, -0.2)), Vector((-0.12, 0.56, 0.82)), 5.2, 0.64, 1),
        (Vector((0.2, -2.4, -0.3)), Vector((0.18, -0.58, 0.79)), 4.6, 0.58, 2),
        (Vector((3.3, -1.4, -0.2)), Vector((0.62, -0.28, 0.73)), 4.2, 0.52, 1),
        (Vector((-3.0, 1.2, -0.2)), Vector((-0.52, 0.22, 0.82)), 4.0, 0.50, 2),
        (Vector((-1.6, 3.0, -0.3)), Vector((-0.24, 0.66, 0.71)), 3.8, 0.48, 1),
        (Vector((2.4, 2.6, -0.3)), Vector((0.44, 0.48, 0.76)), 3.6, 0.46, 2),
    ]
    for base, ax, h, rad, mi in satellites:
        _bm_crystal_prism(bm, base, ax.normalized(), h, rad, mi, uvl, rng)

    return finish("SM_HeroCrystalSpire", bm, [rock, crystal, core], shade_smooth_angle=math.radians(18))


def build_alien_ruin_arch():
    """SM_AlienRuinArch: weathered ancient megalithic alien gateway (8.5 m wide x 7.6 m tall)."""
    stone = make_material("M_Ruin_Stone", (0.24, 0.23, 0.21), roughness=0.88)
    dark = make_material("M_Ruin_Trim", (0.14, 0.15, 0.17), roughness=0.76, metallic=0.18)
    rune = make_material("M_Ruin_Rune", (0.12, 0.62, 0.74), roughness=0.20,
                         emission=(0.20, 0.82, 0.94), emission_strength=1.35)
    bm = bmesh.new()

    # Stepped megalithic foundation plinth (sunk to -0.8 m for uneven ridge seating).
    assign(0, bm_box(bm, (8.8, 3.6, 1.15), loc=(0.0, 0.0, -0.22), taper=0.95))
    assign(1, bm_box(bm, (7.6, 2.8, 0.42), loc=(0.0, 0.0, 0.52), taper=0.96))

    # Twin tapered ancient monolith pillars with carved relief collars + vertical rune seams.
    for sx in (-1, 1):
        px = sx * 2.75
        assign(0, bm_box(bm, (1.65, 1.75, 5.45), loc=(px, 0.0, 3.38), taper=0.82))
        for rz in (1.35, 3.25, 5.15):
            assign(1, bm_box(bm, (1.82, 1.90, 0.26), loc=(px, 0.0, rz), taper=0.95))
        assign(2, bm_box(bm, (0.12, 1.82, 3.90), loc=(px - sx * 0.42, 0.0, 3.35)))
        # Outer buttress wing slabs.
        assign(0, bm_box(bm, (0.95, 1.25, 3.10), loc=(px + sx * 1.15, 0.0, 2.18), taper=0.68))

    # Fractured overhanging lintel beam (left span intact, right span broken/weathered).
    assign(0, bm_box(bm, (5.20, 2.05, 1.28), loc=(-1.15, 0.0, 6.52), rot=(0.0, 0.03, 0.0), taper=0.90))
    assign(1, bm_box(bm, (4.40, 1.55, 0.48), loc=(-1.35, 0.0, 7.28), rot=(0.0, 0.03, 0.0), taper=0.86))
    assign(0, bm_box(bm, (2.25, 1.85, 1.05), loc=(2.65, 0.05, 6.38), rot=(0.02, -0.08, 0.04), taper=0.88))

    # Fallen broken capstone & rubble blocks beside the right pillar.
    assign(0, bm_box(bm, (2.40, 1.55, 0.95), loc=(4.85, 1.15, 0.42), rot=(0.14, 0.28, 0.42), taper=0.88))
    assign(1, bm_box(bm, (1.15, 0.95, 0.62), loc=(3.65, -1.35, 0.30), rot=(-0.10, 0.16, -0.35)))
    assign(0, bm_box(bm, (0.92, 0.85, 0.48), loc=(-4.35, 1.05, 0.22), rot=(0.08, -0.18, 0.25)))

    uv_box(bm, bm.faces[:], tile=0.45)
    return finish("SM_AlienRuinArch", bm, [stone, dark, rune], shade_smooth_angle=math.radians(24))


def build_fallen_log():
    """SM_FallenLog: 5.8 m mossy gnarled fallen alien trunk with shelf fungi for lush groves."""
    bark = make_material("M_FallenLog_Bark", (0.20, 0.16, 0.12), roughness=0.90)
    moss = make_material("M_FallenLog_Moss", (0.14, 0.26, 0.14), roughness=0.86)
    fungi = make_material("M_FallenLog_Fungi", (0.16, 0.64, 0.58), roughness=0.35,
                          emission=(0.18, 0.78, 0.70), emission_strength=1.15)
    bm = bmesh.new()

    pts = [
        (-2.85, 0.08, 0.32),
        (-1.60, -0.05, 0.28),
        (-0.20, 0.06, 0.25),
        (1.25, -0.04, 0.22),
        (2.75, 0.10, 0.18),
    ]
    rads = [0.58, 0.44, 0.38, 0.32, 0.20]
    bm_tube(bm, pts, rads, segments=12, mat_index=0)

    # Flared broken root spurs at the thick (-X) end.
    for ang, dz in ((-0.75, 0.25), (0.65, 0.32), (0.05, 0.68)):
        rx = -3.35
        ry = math.sin(ang) * 0.85
        bm_tube(bm, [(-2.65, 0.05, 0.32), (rx, ry, dz)], [0.24, 0.07], segments=7, mat_index=0)

    # Organic moss cushions draped along the top ridge of the log.
    for mx, my, mz, sx, sy in (
        (-1.45, 0.0, 0.64, 0.95, 0.40),
        (0.15, 0.05, 0.56, 1.10, 0.36),
        (1.55, -0.02, 0.48, 0.78, 0.30),
    ):
        assign(1, bm_sphere(bm, 1.0, loc=(mx, my, mz), subdiv=2, scale=(sx, sy, 0.16)))

    # Bioluminescent shelf-fungi brackets along the damp flank.
    for fx, fy, fz, rad in ((-1.10, 0.40, 0.34, 0.22), (-0.72, 0.42, 0.26, 0.16),
                             (0.85, -0.35, 0.28, 0.20), (1.18, -0.32, 0.22, 0.14)):
        assign(2, bm_sphere(bm, 1.0, loc=(fx, fy, fz), subdiv=2, scale=(rad * 1.1, rad * 0.85, rad * 0.24)))

    uv_box(bm, bm.faces[:], tile=0.8)
    return finish("SM_FallenLog", bm, [bark, moss, fungi], shade_smooth_angle=math.radians(36))


def build_hanging_vine_arch():
    """SM_HangingVineArch: 14 m overarching mossy alien bough arch with hanging vine tendrils."""
    bark = make_material("M_Arch_Bark", (0.19, 0.16, 0.12), roughness=0.90)
    moss = make_material("M_Arch_Moss", (0.14, 0.30, 0.14), roughness=0.84)
    vines = make_material("M_Arch_Vines", (0.16, 0.36, 0.18), roughness=0.62)
    bm = bmesh.new()
    uvl = bm.loops.layers.uv.new("UVMap")
    rng = random.Random(8811)

    # Primary arching mossy alien bough spanning X = -7.2..+7.2 m, cresting at Z = 5.6 m.
    arch_pts = []
    arch_rads = []
    steps = 13
    for i in range(steps):
        t = i / (steps - 1)
        x = -7.2 + 14.4 * t
        y = 0.85 * math.sin(t * math.pi * 1.4)
        z = -0.85 + 6.45 * math.sin(t * math.pi) ** 0.78
        rad = 0.82 - 0.34 * math.sin(t * math.pi)
        arch_pts.append((x, y, z))
        arch_rads.append(rad)
    bm_tube(bm, arch_pts, arch_rads, segments=12, mat_index=0)

    # Secondary twisted sub-limb wrapping alongside the main arch.
    sub_pts = []
    sub_rads = []
    for i in range(9):
        t = i / 8.0
        x = -6.6 + 13.0 * t
        y = -0.75 * math.sin(t * math.pi * 1.8) + 0.35
        z = -0.60 + 5.75 * math.sin(t * math.pi) ** 0.85
        sub_pts.append((x, y, z))
        sub_rads.append(0.42 - 0.18 * math.sin(t * math.pi))
    bm_tube(bm, sub_pts, sub_rads, segments=9, mat_index=0)

    # Moss cushions draped over the upper arch ridge.
    for i in range(2, steps - 2):
        px, py, pz = arch_pts[i]
        r = arch_rads[i]
        assign(1, bm_sphere(bm, 1.0, loc=(px, py, pz + r * 0.78), subdiv=2, scale=(r * 1.65, r * 1.15, r * 0.42)))

    uv_box(bm, bm.faces[:], tile=0.55)

    # Hanging epiphytic vine curtains beneath the arch (curved card strips).
    for i in range(18):
        t = 0.14 + 0.72 * (i / 17.0)
        idx = min(steps - 2, int(t * (steps - 1)))
        frac = t * (steps - 1) - idx
        p0, p1 = arch_pts[idx], arch_pts[idx + 1]
        vx = p0[0] + (p1[0] - p0[0]) * frac + rng.uniform(-0.35, 0.35)
        vy = p0[1] + (p1[1] - p0[1]) * frac + rng.uniform(-0.45, 0.45)
        vz = p0[2] + (p1[2] - p0[2]) * frac - 0.25
        vlen = rng.uniform(1.6, 3.3)
        vw = rng.uniform(0.32, 0.56)
        yaw = rng.uniform(0.0, math.pi * 2.0)
        ca, sa = math.cos(yaw), math.sin(yaw)
        segs = 4
        prev_l = prev_r = None
        for s in range(segs + 1):
            u = s / segs
            sway = 0.16 * math.sin(u * math.pi)
            hw = vw * (1.0 - 0.55 * u) * 0.5
            cx = vx + ca * sway
            cy = vy + sa * sway
            cz = vz - vlen * u
            vl = bm.verts.new((cx - sa * hw, cy + ca * hw, cz))
            vr = bm.verts.new((cx + sa * hw, cy - ca * hw, cz))
            if prev_l is not None:
                f = bm.faces.new([prev_l, prev_r, vr, vl])
                f.material_index = 2
                uvs = [(0.0, 1.0 - (s - 1) / segs), (1.0, 1.0 - (s - 1) / segs),
                       (1.0, 1.0 - u), (0.0, 1.0 - u)]
                for loop, uv in zip(f.loops, uvs):
                    loop[uvl].uv = uv
            prev_l, prev_r = vl, vr

    return finish("SM_HangingVineArch", bm, [bark, moss, vines], shade_smooth_angle=math.radians(36))


def build_cliff_wall():
    """SM_CliffWall: 28 m wide x 24 m tall stratified volcanic cliff buttress with stepped strata ledges and vertical clefts."""
    stone = make_material("M_Cliff_Stone", (0.21, 0.22, 0.25), roughness=0.90)
    bm = bmesh.new()

    lobes = [
        ((0.0, 0.0, 8.5), (10.5, 5.8, 12.2)),
        ((-9.2, 1.2, 6.2), (7.6, 5.2, 9.8)),
        ((9.5, 0.8, 7.0), (8.0, 5.4, 10.6)),
        ((-4.5, -2.8, 1.2), (6.5, 4.8, 4.8)),
        ((5.2, -2.6, 1.5), (6.8, 4.6, 5.2)),
        ((0.5, 1.8, 17.5), (6.2, 4.0, 6.4)),
        ((-6.8, -1.8, 12.2), (4.6, 3.8, 6.2)),
        ((7.2, -1.4, 11.8), (4.8, 4.0, 6.6)),
    ]
    for loc, sc in lobes:
        faces = bm_sphere(bm, 1.0, loc=loc, subdiv=3, scale=sc)
        seen = set()
        for f in faces:
            f.material_index = 0
            for v in f.verts:
                if v not in seen:
                    seen.add(v)
                    p = v.co
                    strata = math.sin(p.z * 1.05 + 0.35 * math.sin(p.x * 0.22))
                    ledge = 0.55 * math.tanh(math.sin(p.z * 2.1 + p.x * 0.12) * 3.0)
                    fissure = math.cos(p.x * 0.62 + p.y * 0.45) * math.sin(p.z * 0.35)
                    crag = math.sin(p.x * 1.4 - p.z * 0.8) * 0.45
                    disp = 0.72 * strata + 0.38 * ledge + 0.85 * fissure + crag
                    if p.length > 1e-4:
                        v.co.x += (p.x / p.length) * disp * 0.85
                        v.co.y += (p.y / p.length) * disp * 1.15
                        v.co.z += 0.35 * strata + 0.18 * ledge
                    if v.co.z < -3.5:
                        v.co.z = -3.5

    uv_box(bm, bm.faces[:], tile=0.14)
    return finish("SM_CliffWall", bm, [stone], shade_smooth_angle=math.radians(22))


def build_shore_rocks():
    """SM_ShoreRocks: 5.4 m wet moss-capped angular pond shoreline boulder & stepped pebble shelf cluster."""
    rock = make_material("M_Shore_Rock", (0.14, 0.16, 0.18), roughness=0.42, metallic=0.05)
    moss = make_material("M_Shore_Moss", (0.12, 0.27, 0.14), roughness=0.78)
    bm = bmesh.new()
    rng = random.Random(SEED + 173)
    specs = [
        ((-1.6, 0.1, 0.26), (1.38, 1.08, 0.72), True),
        ((0.1, -0.25, 0.22), (1.58, 1.18, 0.60), True),
        ((1.8, 0.15, 0.18), (1.18, 0.94, 0.52), True),
        ((-0.7, 0.85, 0.08), (0.74, 0.60, 0.28), False),
        ((1.0, 0.78, 0.07), (0.66, 0.54, 0.24), False),
        ((-2.3, -0.45, 0.05), (0.60, 0.50, 0.22), False),
        ((2.4, -0.35, 0.05), (0.56, 0.46, 0.20), False),
        ((-0.9, -0.8, 0.03), (0.42, 0.36, 0.16), False),
        ((1.3, -0.85, 0.03), (0.38, 0.32, 0.14), False),
    ]
    for idx, (loc, sc, has_moss) in enumerate(specs):
        tmp = bmesh.new()
        bmesh.ops.create_icosphere(tmp, subdivisions=3 if has_moss else 2, radius=1.0)
        ang = idx * 0.71
        for v in tmp.verts:
            p = v.co
            # Angular shore cleavage + shallow waterline shelf.
            facet = 0.88 + 0.20 * abs(math.sin(p.x * 2.7 + p.y * 2.1 + ang)) * abs(math.cos(p.z * 2.3 - ang))
            shelf = 0.06 * math.tanh(math.sin(p.z * 5.0 + p.x * 1.1) * 3.0)
            p *= facet + shelf
            p.x *= sc[0]
            p.y *= sc[1]
            p.z *= sc[2]
            if p.z < -sc[2] * 0.42:
                p.z = -sc[2] * 0.42
            v.co = p + Vector(loc)
        for f in _append(bm, tmp):
            f.material_index = 0
        tmp.free()
        if has_moss:
            assign(1, bm_sphere(bm, 1.0, loc=(loc[0], loc[1], loc[2] + sc[2] * 0.66),
                                subdiv=2, scale=(sc[0] * 0.74, sc[1] * 0.70, sc[2] * 0.16)))

    uv_box(bm, bm.faces[:], tile=0.75)
    return finish("SM_ShoreRocks", bm, [rock, moss], shade_smooth_angle=math.radians(26))


def build_alien_tree_b():
    """SM_AlienTreeB: sprawling multi-stem umbrella canopy variant (5.2 m tall, crimson-teal alien foliage)."""
    bark = make_material("M_TreeB_Bark", (0.20, 0.17, 0.15), roughness=0.88)
    canopy = make_material("M_TreeB_Canopy", (0.16, 0.38, 0.34), roughness=0.58)
    bm = bmesh.new()
    rng = random.Random(SEED + 211)
    uv_layer = bm.loops.layers.uv.new("UVMap")

    # Low forked twin trunks leaning outwards for a wide umbrella silhouette.
    bm_tube(bm, [(0.0, 0.0, -0.12), (-0.12, 0.05, 0.90), (-0.38, 0.14, 1.90), (-0.55, 0.20, 2.75)],
            [0.44, 0.31, 0.22, 0.10], segments=10, mat_index=0)
    bm_tube(bm, [(0.10, -0.05, 0.20), (0.44, -0.12, 1.25), (0.76, -0.24, 2.30), (0.92, -0.30, 3.05)],
            [0.34, 0.25, 0.16, 0.07], segments=9, mat_index=0)
    bm_tube(bm, [(0.0, 0.12, 0.40), (0.10, 0.52, 1.55), (0.16, 0.88, 2.65), (0.20, 1.02, 3.35)],
            [0.28, 0.20, 0.13, 0.05], segments=8, mat_index=0)

    # Flared surface roots.
    for i in range(8):
        a = 2.0 * math.pi * i / 8 + rng.uniform(-0.2, 0.2)
        dx, dy = math.cos(a), math.sin(a)
        rlen = 1.05 + (i % 2) * 0.35
        bm_tube(bm, [(dx * 0.10, dy * 0.10, 0.62), (dx * rlen * 0.55, dy * rlen * 0.55, 0.20),
                     (dx * rlen, dy * rlen, -0.06)], [0.14, 0.075, 0.020], segments=5, mat_index=0)

    tips = []
    # Primary spreading umbrella boughs from the three stems.
    stem_origins = [
        (Vector((-0.42, 0.16, 2.35)), 5, 2.45, 2.85),
        (Vector((0.82, -0.26, 2.65)), 5, 2.20, 3.10),
        (Vector((0.16, 0.92, 2.90)), 4, 2.05, 3.25),
    ]
    for origin, count, reach, z_lift in stem_origins:
        for j in range(count):
            a = 2.0 * math.pi * j / count + rng.uniform(-0.28, 0.28) + origin.z * 0.7
            r = reach * (0.85 + rng.uniform(-0.12, 0.28))
            rise = 0.42 + rng.uniform(0.0, 0.40)
            mid = origin + Vector((math.cos(a) * r * 0.52, math.sin(a) * r * 0.52, rise * 0.7))
            end = origin + Vector((math.cos(a) * r, math.sin(a) * r, rise))
            bm_tube(bm, [origin, mid, end], [0.12, 0.075, 0.026], segments=6, mat_index=0)
            tips.append(end)
            # Drooping secondary fork for layered umbrella depth.
            fa = a + (0.55 if j % 2 == 0 else -0.55) + rng.uniform(-0.15, 0.15)
            fend = mid + Vector((math.cos(fa) * r * 0.45, math.sin(fa) * r * 0.45, -0.08 + rng.uniform(0.0, 0.22)))
            bm_tube(bm, [mid, fend], [0.058, 0.018], segments=5, mat_index=0)
            tips.append(fend)

    # Flat-topped umbrella leaf cloud: flattened Z spread around the spreading tips.
    for tip in tips:
        for _ in range(10):
            off = Vector((rng.uniform(-0.95, 0.95), rng.uniform(-0.95, 0.95), rng.uniform(-0.22, 0.34)))
            rot = (math.radians(80) + rng.uniform(-0.42, 0.42), rng.uniform(-0.26, 0.26),
                   rng.uniform(0.0, 2.0 * math.pi))
            bm_leaf_card(bm, tip + off, rng.uniform(1.05, 1.72), rot, 1, uv_layer,
                         cup=rng.uniform(0.08, 0.18))

    uv_box(bm, [f for f in bm.faces if f.material_index == 0], tile=1.3)
    return finish("SM_AlienTreeB", bm, [bark, canopy],
                  shade_smooth_angle=math.radians(55), recalc=True)


def build_fern_tree():
    """SM_FernTree: 3.6 m multi-crown tree-fern with radiating 3-tier frond parasols and woody caudex."""
    bark = make_material("M_FernTree_Bark", (0.22, 0.19, 0.14), roughness=0.86)
    frond = make_material("M_FernTree_Frond", (0.18, 0.46, 0.24), roughness=0.56)
    bm = bmesh.new()
    rng = random.Random(SEED + 307)
    uv_layer = bm.loops.layers.uv.new("UVMap")

    # Stout fibrous caudex with gentle lean and root flare.
    bm_tube(bm, [(0.0, 0.0, -0.10), (0.04, 0.02, 0.85), (0.10, 0.04, 1.80), (0.13, 0.06, 2.55),
                 (0.14, 0.06, 3.05)],
            [0.36, 0.28, 0.23, 0.19, 0.10], segments=10, mat_index=0)
    for i in range(7):
        a = 2.0 * math.pi * i / 7 + rng.uniform(-0.2, 0.2)
        dx, dy = math.cos(a), math.sin(a)
        bm_tube(bm, [(dx * 0.10, dy * 0.10, 0.58), (dx * 0.52, dy * 0.52, 0.22),
                     (dx * 0.88, dy * 0.88, -0.05)], [0.11, 0.065, 0.020], segments=5, mat_index=0)

    # Spiral frond-scar stubs on the caudex.
    for i in range(8):
        a = i * 0.92 + 0.2
        z = 0.55 + i * 0.22
        ox = 0.04 * (z / 2.6)
        oy = 0.02 * (z / 2.6)
        bm_tube(bm, [(ox, oy, z), (ox + math.cos(a) * 0.34, oy + math.sin(a) * 0.34, z + 0.06)],
                [0.055, 0.016], segments=4, mat_index=0)

    # 3-tier cascading frond parasol (lower drooping, mid spread, upper crown).
    tiers = [
        (2.15, 2.05, 0.58, 0.26, 11),
        (2.65, 1.80, 0.52, 0.42, 10),
        (3.02, 1.32, 0.44, 0.68, 8),
    ]
    for z, length, width, tilt, count in tiers:
        ox = 0.04 + 0.10 * ((z - 0.85) / 2.2)
        oy = 0.02 + 0.04 * ((z - 0.85) / 2.2)
        for i in range(count):
            yaw = 2.0 * math.pi * i / count + rng.uniform(-0.20, 0.20) + z * 0.6
            bm_frond_card(bm, length * rng.uniform(0.84, 1.16), width, yaw,
                          tilt + rng.uniform(-0.10, 0.10), 1, uv_layer, origin=(ox, oy, z),
                          droop=rng.uniform(0.26, 0.36))

    # Upright central unfurling spear fronds.
    for i in range(5):
        yaw = 2.0 * math.pi * i / 5 + rng.uniform(-0.24, 0.24)
        bm_frond_card(bm, 0.80, 0.32, yaw, rng.uniform(0.95, 1.32), 1, uv_layer,
                      origin=(0.14, 0.06, 3.02), droop=-0.18)

    uv_box(bm, [f for f in bm.faces if f.material_index == 0], tile=1.1)
    return finish("SM_FernTree", bm, [bark, frond],
                  shade_smooth_angle=math.radians(54), recalc=True)


def build_fallen_branch():
    """SM_FallenBranch: 3.4 m gnarled weathered fallen bough with snapped forks, moss collar and shelf fungi."""
    bark = make_material("M_Branch_Bark", (0.21, 0.17, 0.13), roughness=0.90)
    moss = make_material("M_Branch_Moss", (0.14, 0.28, 0.14), roughness=0.86)
    fungi = make_material("M_Branch_Fungi", (0.18, 0.66, 0.60), roughness=0.35,
                          emission=(0.20, 0.82, 0.74), emission_strength=1.10)
    bm = bmesh.new()
    rng = random.Random(SEED + 353)

    # Main gnarled bough lying low across the ground with a gentle kink.
    bm_tube(bm, [(-1.70, -0.18, 0.16), (-0.80, 0.04, 0.22), (0.10, -0.02, 0.20),
                 (0.96, 0.12, 0.15), (1.75, 0.02, 0.09)],
            [0.30, 0.24, 0.20, 0.15, 0.07], segments=10, mat_index=0)

    # Snapped secondary boughs branching off mid-span.
    bm_tube(bm, [(-0.72, 0.06, 0.24), (-0.42, 0.56, 0.22), (-0.10, 0.96, 0.14)],
            [0.14, 0.095, 0.04], segments=7, mat_index=0)
    bm_tube(bm, [(0.32, 0.04, 0.20), (0.56, -0.44, 0.16), (0.72, -0.86, 0.08)],
            [0.12, 0.078, 0.03], segments=7, mat_index=0)
    bm_tube(bm, [(0.90, 0.14, 0.15), (1.24, 0.44, 0.20), (1.52, 0.56, 0.24)],
            [0.075, 0.046, 0.018], segments=6, mat_index=0)
    bm_tube(bm, [(-1.42, -0.14, 0.18), (-1.72, -0.56, 0.20), (-1.98, -0.76, 0.16)],
            [0.095, 0.058, 0.022], segments=6, mat_index=0)

    # Broken splintered root stubs at the thick (-X) end.
    for a, dz in ((-0.85, 0.10), (0.65, 0.12), (0.0, 0.24)):
        bm_tube(bm, [(-1.58, -0.14 + math.sin(a) * 0.08, 0.16 + dz * 0.3),
                     (-2.02, -0.18 + math.sin(a) * 0.26, 0.08 + dz)],
                [0.085, 0.020], segments=5, mat_index=0)

    # Moss cushions along the top of the trunk.
    for mx, my, mz, sx, sy in ((-1.10, -0.02, 0.44, 0.56, 0.24),
                               (-0.15, 0.0, 0.42, 0.66, 0.26),
                               (0.62, 0.08, 0.34, 0.48, 0.20)):
        assign(1, bm_sphere(bm, 1.0, loc=(mx, my, mz), subdiv=2, scale=(sx, sy, 0.11)))

    # Small bioluminescent shelf fungi along the damp side.
    for fx, fy, fz, rad in ((-0.86, 0.24, 0.24, 0.14), (-0.52, 0.25, 0.20, 0.10),
                             (0.24, -0.19, 0.20, 0.13), (0.50, -0.18, 0.16, 0.09),
                             (1.22, 0.11, 0.14, 0.085)):
        assign(2, bm_sphere(bm, 1.0, loc=(fx, fy, fz), subdiv=2,
                            scale=(rad * 1.15, rad * 0.88, rad * 0.22)))

    uv_box(bm, bm.faces[:], tile=0.75)
    return finish("SM_FallenBranch", bm, [bark, moss, fungi], shade_smooth_angle=math.radians(38))


ASSETS = [
    ("SM_Explorer", build_explorer),
    ("SM_Grazer", build_grazer),
    ("SM_Predator", build_predator),
    ("SM_FerriteCluster", build_ferrite_cluster),
    ("SM_Rock", build_rock),
    ("SM_RockOutcrop", build_rock_outcrop),
    ("SM_CliffWall", build_cliff_wall),
    ("SM_ShoreRocks", build_shore_rocks),
    ("SM_AlienTree", build_alien_tree),
    ("SM_AlienTreeB", build_alien_tree_b),
    ("SM_SpireTree", build_spire_tree),
    ("SM_FernTree", build_fern_tree),
    ("SM_Shrub", build_shrub),
    ("SM_GrassTuft", build_grass_tuft),
    ("SM_BioFlora", build_bio_flora),
    ("SM_FallenLog", build_fallen_log),
    ("SM_FallenBranch", build_fallen_branch),
    ("SM_HangingVineArch", build_hanging_vine_arch),
    ("SM_Workbench", build_workbench),
    ("SM_VendorTerminal", build_vendor_terminal),
    ("SM_HabitatPod", build_habitat_pod),
    ("SM_AetherBeacon", build_aether_beacon),
    ("SM_HeroCrystalSpire", build_hero_crystal_spire),
    ("SM_AlienRuinArch", build_alien_ruin_arch),
    ("SM_BasinTerrain", build_basin_terrain),
    ("SM_DistantMountains", build_distant_mountains),
    ("SM_StarDome", build_star_dome),
    ("SM_RuinPillar", build_ruin_pillar),
    ("SM_Monolith", build_monolith),
    ("SM_DustMote", build_dust_mote),
    ("SM_WaterPlane", build_water_plane),
    ("SM_RainStreak", build_rain_streak),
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
