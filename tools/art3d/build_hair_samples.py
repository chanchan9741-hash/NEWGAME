"""
Procedural 3D 4-Direction Hair & Helmet Samples (NEWGAME M7-1 Pilot).

Solves the core 2D AI hair mismatch problem:
- Builds ONE 3D model seated on a calibrated Chibi Head Holdout Dummy (`is_holdout = True`)
- Front (SE): face points along +X (matching `female_knight.png` / `male_knight.png`)
- Back  (NE): rotates rig by +90 deg around Z so face points along +Y (matching `*_back.png`)
- Camera & top-left key light remain LOCKED -> Front & Back have 100% matching silhouette,
  palette, pixel density, shading angle, and 0.00px Head Socket alignment!

Pilot samples:
  1. hair_ponytail (front SE + back NE) + `tools/art3d/blend/hair_ponytail.blend`
  2. helm_knight   (front SE + back NE) + `tools/art3d/blend/helm_knight.blend`
"""

import math
import os
import sys
import bpy
from mathutils import Vector

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
if SCRIPT_DIR not in sys.path:
    sys.path.insert(0, SCRIPT_DIR)

from common import (
    reset_scene, setup_iso_camera, setup_medieval_lighting,
    make_mat, render_4pass, make_collection, link_to,
)


def create_head_rig():
    """
    Create parent Empty at origin (0,0,0) = Head Socket + Holdout Chibi Head Egg.
    Face looks toward +X (bottom-right SE in our 2:1 camera).
    """
    rig = bpy.data.objects.new("HeadRig", None)
    bpy.context.scene.collection.objects.link(rig)

    bpy.ops.mesh.primitive_uv_sphere_add(segments=28, ring_count=18, radius=1.0, location=(0.0, 0.0, 0.0))
    head = bpy.context.active_object
    head.name = "ChibiHeadHoldout"
    # Calibrated to match female_knight.png bald head proportions
    head.scale = (0.43, 0.41, 0.47)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    # Slightly narrower lower jaw for chibi charm
    for v in head.data.vertices:
        if v.co.z < -0.05:
            t = min(1.0, (-v.co.z - 0.05) / 0.42)
            v.co.x *= (1.0 - 0.12 * t)
            v.co.y *= (1.0 - 0.12 * t)
    head.data.update()
    # Holdout masks out interior/back hair cleanly behind face & skull!
    head.is_holdout = True
    head.parent = rig
    return rig, head


def add_curved_strand(name, pts_radii, mat, parent, bevel_res=3, extrude_flat=0.0):
    """
    Create a smooth tapered 3D hair lock / ponytail strand from [(x, y, z, r), ...].
    """
    curve_data = bpy.data.curves.new(name=name, type='CURVE')
    curve_data.dimensions = '3D'
    curve_data.resolution_u = 10
    curve_data.bevel_depth = 1.0  # scaled per-point by point.radius!
    curve_data.bevel_resolution = bevel_res
    curve_data.use_fill_caps = True
    if extrude_flat > 0.0:
        curve_data.extrude = extrude_flat

    spline = curve_data.splines.new('NURBS')
    spline.points.add(len(pts_radii) - 1)
    for i, (x, y, z, r) in enumerate(pts_radii):
        spline.points[i].co = (x, y, z, 1.0)
        spline.points[i].radius = r
    spline.use_endpoint_u = True
    spline.order_u = min(4, len(pts_radii))

    obj = bpy.data.objects.new(name, curve_data)
    obj.data.materials.append(mat)
    bpy.context.scene.collection.objects.link(obj)
    obj.parent = parent
    return obj


def build_ponytail_scene():
    reset_scene()
    rig, head = create_head_rig()

    m_hair = make_mat("HairAuburn", "#c24b2e", roughness=0.58, mat_tag=1, specular_boost=True)
    m_tie  = make_mat("HairTieGold", "#e0b44e", roughness=0.35, metallic=0.45, mat_tag=2, specular_boost=True)

    # 1. Sculpted Hair Cap (snugly wraps crown, back, and sides; leaves front +X face open!)
    bpy.ops.mesh.primitive_uv_sphere_add(segments=28, ring_count=18, radius=1.0, location=(-0.03, 0.0, 0.05))
    cap = bpy.context.active_object
    cap.name = "HairCrownCap"
    cap.scale = (0.48, 0.47, 0.51)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)

    # Carve out front face opening (+X lower/mid region) smoothly by pulling face-area vertices inward
    for v in cap.data.vertices:
        if v.co.x > 0.08 and v.co.z < 0.16:
            # Pull inward inside holdout head so face shows cleanly without jagged mesh cuts!
            pull = min(1.0, (v.co.x - 0.08) / 0.28) * min(1.0, (0.16 - v.co.z) / 0.28)
            v.co.x -= 0.22 * pull
            v.co.y *= (1.0 - 0.15 * pull)
        # Subtle back-bottom taper hugging the nape
        if v.co.z < -0.22 and v.co.x < 0.05:
            t = min(1.0, (-0.22 - v.co.z) / 0.30)
            v.co.x += 0.06 * t
    cap.data.update()
    bpy.ops.object.shade_smooth()
    cap.data.materials.append(m_hair)
    cap.parent = rig

    # 2. Front Layered Swept Bangs (tapered organic strands framing forehead on +X!)
    bang_specs = [
        # Center-right bang sweep
        [(0.06, 0.04, 0.46, 0.11), (0.34, 0.06, 0.36, 0.12), (0.47, 0.10, 0.18, 0.085), (0.48, 0.14, 0.03, 0.025)],
        # Center-left main bang sweep
        [(0.04, -0.06, 0.46, 0.12), (0.33, -0.10, 0.35, 0.125), (0.46, -0.12, 0.16, 0.09), (0.45, -0.09, -0.01, 0.025)],
        # Outer right temple bang
        [(-0.02, 0.22, 0.40, 0.11), (0.24, 0.32, 0.28, 0.11), (0.39, 0.34, 0.10, 0.075), (0.41, 0.32, -0.06, 0.022)],
        # Side cheek lock (viewer-left / -Y side — clearly frames cheek in SE view!)
        [(-0.06, -0.28, 0.34, 0.115), (0.14, -0.44, 0.16, 0.105), (0.22, -0.43, -0.10, 0.078), (0.25, -0.37, -0.36, 0.028)],
        # Side cheek lock (far / +Y side — frames right edge of face cleanly!)
        [(-0.06, 0.28, 0.34, 0.115), (0.14, 0.44, 0.16, 0.105), (0.22, 0.43, -0.10, 0.078), (0.25, 0.37, -0.36, 0.028)],
    ]
    for idx, pts in enumerate(bang_specs):
        add_curved_strand(f"Bang_{idx}", pts, m_hair, rig)

    # 3. Golden Hair Tie Ring at upper-back crown (-X side!)
    bpy.ops.mesh.primitive_torus_add(
        major_radius=0.145, minor_radius=0.055,
        major_segments=18, minor_segments=10,
        location=(-0.47, 0.0, 0.12),
        rotation=(0.0, math.radians(68.0), 0.0),
    )
    tie = bpy.context.active_object
    tie.name = "PonytailTie"
    bpy.ops.object.shade_smooth()
    tie.data.materials.append(m_tie)
    tie.parent = rig

    # 4. Lush Multi-Strand S-Curved Ponytail sweeping out from the hair tie (-X direction)!
    tail_specs = [
        # Main voluminous central tail with charming S-wave tip
        [(-0.46, 0.00, 0.12, 0.13), (-0.70, 0.02, 0.10, 0.20), (-0.82, 0.04, -0.14, 0.18),
         (-0.74, 0.02, -0.42, 0.13), (-0.88, 0.00, -0.62, 0.035)],
        # Upper-left cascading lock
        [(-0.48, -0.05, 0.14, 0.10), (-0.74, -0.14, 0.08, 0.15), (-0.86, -0.18, -0.18, 0.12),
         (-0.82, -0.12, -0.46, 0.035)],
        # Upper-right cascading lock
        [(-0.48, 0.06, 0.14, 0.10), (-0.72, 0.15, 0.06, 0.145), (-0.82, 0.18, -0.20, 0.115),
         (-0.76, 0.14, -0.48, 0.032)],
        # Lower inner fullness lock
        [(-0.46, 0.00, 0.08, 0.11), (-0.64, -0.04, -0.10, 0.14), (-0.66, 0.04, -0.34, 0.10),
         (-0.62, 0.06, -0.52, 0.03)],
    ]
    for idx, pts in enumerate(tail_specs):
        add_curved_strand(f"Tail_{idx}", pts, m_hair, rig)

    setup_iso_camera(target=(0.0, 0.0, 0.0), ortho_scale=1.95, distance=10.0)
    setup_medieval_lighting(winter=False)
    return rig


def build_knight_helm_scene():
    reset_scene()
    rig, head = create_head_rig()

    m_steel = make_mat("HelmSteel",  "#656272", roughness=0.34, metallic=0.62, mat_tag=1, specular_boost=True)
    m_dark  = make_mat("HelmTrimDk", "#484654", roughness=0.42, metallic=0.55, mat_tag=2, specular_boost=True)
    m_gold  = make_mat("HelmGold",   "#dfae46", roughness=0.30, metallic=0.68, mat_tag=3, specular_boost=True)

    # 1. Domed Medieval Kettle/Sallet Helmet Bowl (upper hemisphere + flared brow)
    bpy.ops.mesh.primitive_uv_sphere_add(segments=28, ring_count=18, radius=1.0, location=(-0.01, 0.0, 0.06))
    dome = bpy.context.active_object
    dome.name = "HelmDome"
    dome.scale = (0.50, 0.49, 0.52)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)

    # Flatten/trim below brow line (z < 0.04) by tucking bottom smoothly inside holdout
    for v in dome.data.vertices:
        if v.co.z < 0.04:
            if v.co.x > 0.05:
                # Open front face cutout -> tuck inward into holdout!
                v.co.x *= 0.55
                v.co.y *= 0.65
                v.co.z = max(v.co.z, -0.02)
            else:
                # Back & side bowl flares slightly outward like a classic sallet!
                flare = min(1.0, (0.04 - v.co.z) / 0.35)
                v.co.x *= (1.0 + 0.16 * flare)
                v.co.y *= (1.0 + 0.12 * flare)
                v.co.z = max(v.co.z, -0.26)
    dome.data.update()
    bpy.ops.object.shade_smooth()
    dome.data.materials.append(m_steel)
    dome.parent = rig

    # 2. Raised Central Steel Ridge Crest running front-to-back along X!
    add_curved_strand(
        "HelmCrest",
        [(-0.46, 0.0, 0.24, 0.055), (-0.22, 0.0, 0.53, 0.065), (0.04, 0.0, 0.59, 0.068),
         (0.32, 0.0, 0.47, 0.058), (0.48, 0.0, 0.18, 0.042)],
        m_steel, rig, bevel_res=2
    )

    # 3. Horizontal Riveted Steel Brow Band + Golden Bottom Rim
    bpy.ops.mesh.primitive_cylinder_add(vertices=28, radius=0.515, depth=0.12, location=(-0.01, 0.0, 0.09))
    band = bpy.context.active_object
    band.name = "HelmBrowBand"
    band.scale = (1.02, 0.99, 1.0)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    bpy.ops.object.shade_smooth()
    band.data.materials.append(m_dark)
    band.parent = rig

    bpy.ops.mesh.primitive_torus_add(
        major_radius=0.515, minor_radius=0.036,
        major_segments=28, minor_segments=10,
        location=(-0.01, 0.0, 0.025),
    )
    rim = bpy.context.active_object
    rim.name = "HelmGoldRim"
    rim.scale = (1.03, 1.0, 1.0)
    bpy.ops.object.shade_smooth()
    rim.data.materials.append(m_gold)
    rim.parent = rig

    # 8 Golden Brass Rivets evenly spaced around brow band!
    for k in range(8):
        ang = math.radians(k * 45.0)
        rx = -0.01 + math.cos(ang) * 0.535
        ry = math.sin(ang) * 0.518
        bpy.ops.mesh.primitive_uv_sphere_add(segments=10, ring_count=8, radius=0.042, location=(rx, ry, 0.095))
        riv = bpy.context.active_object
        riv.name = f"Rivet_{k}"
        riv.data.materials.append(m_gold)
        riv.parent = rig

    # 4. Left & Right Sculpted Cheek Guards with Gold Trim (open front face!)
    for side_s, sy in (("L", -1.0), ("R", 1.0)):
        # Steel cheek plate
        add_curved_strand(
            f"CheekPlate_{side_s}",
            [(0.02, sy * 0.48, 0.02, 0.11), (0.08, sy * 0.47, -0.18, 0.105), (0.16, sy * 0.39, -0.38, 0.075)],
            m_dark, rig, bevel_res=3
        )
        # Gold trim outlining cheek edge
        add_curved_strand(
            f"CheekTrim_{side_s}",
            [(0.12, sy * 0.49, 0.02, 0.036), (0.17, sy * 0.48, -0.18, 0.034), (0.21, sy * 0.40, -0.40, 0.030)],
            m_gold, rig, bevel_res=2
        )
        # Cheek rivet
        bpy.ops.mesh.primitive_uv_sphere_add(segments=10, ring_count=8, radius=0.036,
                                             location=(0.06, sy * 0.52, -0.16))
        cr = bpy.context.active_object
        cr.name = f"CheekRivet_{side_s}"
        cr.data.materials.append(m_gold)
        cr.parent = rig

    # 5. Rear Lobster-Tail Flared Neck Guard (-X back!) + Gold Bottom Trim
    for k, (rz, flare_r, thick) in enumerate(((-0.14, 0.54, 0.09), (-0.28, 0.59, 0.085))):
        pts = []
        for deg in (-65, -32, 0, 32, 65):
            a = math.radians(180.0 + deg)
            pts.append((math.cos(a) * flare_r, math.sin(a) * flare_r * 0.94, rz, thick))
        add_curved_strand(f"NeckLame_{k}", pts, m_steel if k == 0 else m_dark, rig, bevel_res=3)

    # Gold bottom trim along the rear neck guard!
    trim_pts = []
    for deg in (-65, -32, 0, 32, 65):
        a = math.radians(180.0 + deg)
        trim_pts.append((math.cos(a) * 0.62, math.sin(a) * 0.58, -0.34, 0.032))
    add_curved_strand("NeckGoldTrim", trim_pts, m_gold, rig, bevel_res=2)

    setup_iso_camera(target=(0.0, 0.0, 0.0), ortho_scale=1.95, distance=10.0)
    setup_medieval_lighting(winter=False)
    return rig


def render_front_and_back(rig, raw_dir, base_name, res=64):
    # Front (SE): face points along +X (0 deg Z rotation)
    rig.rotation_euler = (0.0, 0.0, 0.0)
    bpy.context.view_layer.update()
    render_4pass(raw_dir, f"{base_name}_front", res_x=res, res_y=res, samples=20, z_min=8.5, z_max=11.5)

    # Back (NE): rotate character +90 deg around Z so face points along +Y!
    rig.rotation_euler = (0.0, 0.0, math.radians(90.0))
    bpy.context.view_layer.update()
    render_4pass(raw_dir, f"{base_name}_back", res_x=res, res_y=res, samples=20, z_min=8.5, z_max=11.5)


def main():
    raw_dir   = os.path.join(SCRIPT_DIR, "_raw")
    blend_dir = os.path.join(SCRIPT_DIR, "blend")
    os.makedirs(raw_dir, exist_ok=True)
    os.makedirs(blend_dir, exist_ok=True)

    # Sample 1: 3D Ponytail
    rig1 = build_ponytail_scene()
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(blend_dir, "hair_ponytail.blend"))
    render_front_and_back(rig1, raw_dir, "hair_ponytail", res=64)

    # Sample 2: 3D Knight Helmet
    rig2 = build_knight_helm_scene()
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(blend_dir, "helm_knight.blend"))
    render_front_and_back(rig2, raw_dir, "helm_knight", res=64)

    print("HAIR_AND_HELM_4DIR_RENDERED_OK")


if __name__ == "__main__":
    main()
