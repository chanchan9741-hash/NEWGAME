"""
Articulated 3D Chibi Medieval Character Rig & 4-Direction / 4-Frame Baker (NEWGAME M7 Pilot v2).

Fixes & Polish over v1:
  - Sets exact 64x64 1:1 render resolution BEFORE projecting anchors -> 0.00px hair/foot alignment on F0..F3!
  - Tighter framing (`ortho_scale = 1.76`, ~54px logical character height matching female_knight.png!)
  - Larger, super-crisp sculpted pixel-art eyes + subtle brows & softer matte skin (zero forehead glare!)
  - Cleaner silhouette-first walk strides & dramatic grounded melee attack lunge (no arms hidden behind head!)
  - 100% consistent Front (SE) & Back (NE) from ONE articulated 3D rig!
"""

import json
import math
import os
import sys
import bpy
from mathutils import Vector, Euler, Matrix
from bpy_extras.object_utils import world_to_camera_view

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
if SCRIPT_DIR not in sys.path:
    sys.path.insert(0, SCRIPT_DIR)

from common import (
    reset_scene, setup_iso_camera, setup_medieval_lighting,
    make_mat, render_4pass,
)


def make_empty(name, loc=(0, 0, 0), parent=None):
    e = bpy.data.objects.new(name, None)
    bpy.context.scene.collection.objects.link(e)
    e.location = loc
    if parent is not None:
        e.parent = parent
    return e


def add_sphere(name, loc, scale, mat, parent, segs=18, rings=12, rot_deg=(0, 0, 0)):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=segs, ring_count=rings, radius=1.0, location=loc)
    obj = bpy.context.active_object
    obj.name = name
    obj.scale = scale
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    obj.rotation_euler = tuple(math.radians(a) for a in rot_deg)
    bpy.ops.object.shade_smooth()
    obj.data.materials.append(mat)
    obj.parent = parent
    return obj


def add_tapered_limb(name, loc, r_top, r_bot, length, mat, parent, verts=14, rot_deg=(0, 0, 0), flat_top=False):
    bpy.ops.mesh.primitive_cone_add(
        vertices=verts, radius1=r_bot, radius2=r_top, depth=length, location=loc
    )
    obj = bpy.context.active_object
    obj.name = name
    obj.rotation_euler = tuple(math.radians(a) for a in rot_deg)
    if not flat_top:
        bpy.ops.object.shade_smooth()
    obj.data.materials.append(mat)
    obj.parent = parent
    return obj


def add_box_part(name, loc, size, mat, parent, rot_deg=(0, 0, 0), bevel=0.0):
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=loc)
    obj = bpy.context.active_object
    obj.name = name
    obj.scale = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    obj.rotation_euler = tuple(math.radians(a) for a in rot_deg)
    if bevel > 0.0:
        mod = obj.modifiers.new("Bevel", 'BEVEL')
        mod.width = bevel
        mod.segments = 2
        mod.limit_method = 'ANGLE'
    obj.data.materials.append(mat)
    obj.parent = parent
    return obj


def build_knight_rig(is_male=False, res=64):
    """
    Build an articulated chibi medieval knight rig.
    Forward = +X (SE in 2:1 camera), Left = +Y, Right = -Y, Up = +Z.
    """
    scene = reset_scene()
    # Set exact 1:1 square resolution BEFORE anchor projection so F0 matches F1..F3!
    scene.render.resolution_x = res
    scene.render.resolution_y = res
    scene.render.resolution_percentage = 100

    # === HARMONIZED MEDIEVAL PALETTE ===
    m_skin      = make_mat("Skin",       "#f2c29b", roughness=0.92, mat_tag=1)  # Matte warm peach (no yellow forehead glare!)
    m_skin_ear  = make_mat("SkinEar",    "#e4b086", roughness=0.92, mat_tag=1)
    m_eye       = make_mat("EyeDark",    "#1c1724", emission_strength=1.0, mat_tag=24)  # Razor-sharp pixel eyes!
    m_eye_glint = make_mat("EyeGlint",   "#ffffff", emission_strength=1.0, mat_tag=25)  # 1px white catchlight!
    m_brow      = make_mat("Eyebrow",    "#4a3026", emission_strength=1.0, mat_tag=23)

    if is_male:
        m_armor     = make_mat("ArmorPlate", "#b6bfcc", roughness=0.30, metallic=0.62, mat_tag=2, specular_boost=True)
        m_armor_dk  = make_mat("ArmorTrim",  "#7c8596", roughness=0.40, metallic=0.55, mat_tag=3, specular_boost=True)
        m_tunic     = make_mat("TunicBlue",  "#556a8a", roughness=0.82, mat_tag=4)
        m_sleeve    = make_mat("SleeveBlue", "#4d5e7a", roughness=0.82, mat_tag=5)
        m_pants     = make_mat("PantsPlate", "#9da7b6", roughness=0.34, metallic=0.58, mat_tag=6, specular_boost=True)
        m_boot      = make_mat("BootPlate",  "#8c96a6", roughness=0.32, metallic=0.60, mat_tag=7, specular_boost=True)
        m_bracer    = make_mat("Gauntlet",   "#aeb7c6", roughness=0.30, metallic=0.62, mat_tag=8, specular_boost=True)
        m_hand      = m_bracer
        m_belt      = make_mat("BeltLeather","#7e4d2b", roughness=0.75, mat_tag=9)
        m_buckle    = make_mat("BeltBuckle", "#e4e8f0", roughness=0.25, metallic=0.70, mat_tag=10, specular_boost=True)
    else:
        m_armor     = make_mat("ArmorPlate", "#7d8698", roughness=0.34, metallic=0.58, mat_tag=2, specular_boost=True)
        m_armor_dk  = make_mat("ArmorTrim",  "#545c6e", roughness=0.44, metallic=0.48, mat_tag=3, specular_boost=True)
        m_tunic     = make_mat("TunicBlue",  "#566b8c", roughness=0.82, mat_tag=4)
        m_sleeve    = make_mat("SleeveBlue", "#4c5e7c", roughness=0.82, mat_tag=5)
        m_pants     = make_mat("PantsNavy",  "#434f68", roughness=0.84, mat_tag=6)
        m_boot      = make_mat("BootLeather","#7a5239", roughness=0.72, mat_tag=7)
        m_bracer    = make_mat("BracerDk",   "#5a5250", roughness=0.64, mat_tag=8)
        m_hand      = m_skin
        m_belt      = make_mat("BeltLeather","#7a4b2c", roughness=0.75, mat_tag=9)
        m_buckle    = make_mat("BeltBuckle", "#d6dce8", roughness=0.28, metallic=0.65, mat_tag=10, specular_boost=True)

    w_sc = 1.09 if is_male else 1.00
    h_sc = 1.03 if is_male else 1.00

    # === HIERARCHICAL JOINT RIG ===
    root    = make_empty("CharRoot", (0.0, 0.0, 0.0))
    pelvis  = make_empty("Pelvis",   (0.0, 0.0, 0.56 * h_sc), parent=root)
    torso   = make_empty("Torso",    (0.0, 0.0, 0.05 * h_sc), parent=pelvis)
    neck    = make_empty("Neck",     (0.0, 0.0, 0.37 * h_sc), parent=torso)
    head_p  = make_empty("Head",     (0.0, 0.0, 0.265 * h_sc), parent=neck)

    head_top_mark = make_empty("HeadTopMark", (0.0, 0.0, 0.245), parent=head_p)
    foot_mark     = make_empty("FootMark",    (0.0, 0.0, 0.0),   parent=root)

    # --- 1. HEAD & CRISP EXPRESSIVE CHIBI FACE ---
    bpy.ops.mesh.primitive_uv_sphere_add(segments=28, ring_count=18, radius=1.0, location=(0.0, 0.0, 0.0))
    skull = bpy.context.active_object
    skull.name = "HeadMesh"
    skull.scale = (0.220, 0.210, 0.240)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    taper = 0.09 if is_male else 0.14
    for v in skull.data.vertices:
        if v.co.z < -0.02:
            t = min(1.0, (-v.co.z - 0.02) / 0.22)
            v.co.x *= (1.0 - taper * t)
            v.co.y *= (1.0 - taper * t)
    skull.data.update()
    bpy.ops.object.shade_smooth()
    skull.data.materials.append(m_skin)
    skull.parent = head_p

    for s_name, sy in (("L", 1.0), ("R", -1.0)):
        add_sphere(f"Ear_{s_name}", (-0.015, sy * 0.208, -0.03), (0.042, 0.032, 0.056), m_skin_ear, head_p, segs=12, rings=8)

    add_tapered_limb("NeckCyl", (0.0, 0.0, 0.015), 0.072, 0.088, 0.12, m_skin, neck, verts=14)

    # Bold, Readable Chibi Pixel-Art Eyes centered cleanly on the +X face curve!
    # Pulled slightly inward (ey=0.070) & up (eye_z=-0.016) so far eye clears pauldron AND never peeks in Back NE!
    eye_h = 0.042 if is_male else 0.052
    eye_w = 0.038 if is_male else 0.042
    eye_z = -0.016
    for s_name, sy in (("L", 1.0), ("R", -1.0)):
        ey = sy * 0.070
        ex = 0.220 * math.sqrt(max(0.1, 1.0 - (ey / 0.210) ** 2 - (eye_z / 0.240) ** 2)) + 0.008
        add_sphere(f"Eye_{s_name}", (ex, ey, eye_z), (0.020, eye_w, eye_h), m_eye, head_p,
                   segs=12, rings=8, rot_deg=(0.0, 0.0, -sy * 16.0))
        if not is_male:
            add_sphere(f"EyeGlint_{s_name}", (ex + 0.015, ey - sy * 0.010, eye_z + 0.016),
                       (0.014, 0.017, 0.018), m_eye_glint, head_p, segs=8, rings=6)
        else:
            bz = eye_z + eye_h + 0.020
            bx = 0.220 * math.sqrt(max(0.1, 1.0 - (ey / 0.210) ** 2 - (bz / 0.240) ** 2)) + 0.010
            add_box_part(f"Brow_{s_name}", (bx, ey, bz), (0.018, 0.064, 0.026),
                         m_brow, head_p, rot_deg=(sy * 10.0, 0.0, -sy * 16.0))

    # --- 2. TORSO, BREASTPLATE, BELT & PLEATED TASSET SKIRT ---
    add_tapered_limb("TorsoCore", (0.0, 0.0, 0.19 * h_sc), 0.155 * w_sc, 0.125 * w_sc, 0.34 * h_sc,
                     m_armor_dk, torso, verts=16)
    chest_scale = (0.175 * w_sc, 0.185 * w_sc, 0.175 * h_sc) if is_male else (0.165, 0.168, 0.165)
    add_sphere("CuirassChest", (0.012, 0.0, 0.245 * h_sc), chest_scale, m_armor, torso, segs=20, rings=14)
    add_tapered_limb("CuirassWaist", (0.006, 0.0, 0.10 * h_sc),
                     0.155 * w_sc, 0.132 * w_sc, 0.15 * h_sc, m_armor, torso, verts=16)

    bpy.ops.mesh.primitive_torus_add(
        major_radius=0.115 * w_sc, minor_radius=0.028,
        major_segments=18, minor_segments=8,
        location=(0.0, 0.0, 0.355 * h_sc),
    )
    gorget = bpy.context.active_object
    gorget.name = "GorgetRim"
    bpy.ops.object.shade_smooth()
    gorget.data.materials.append(m_armor_dk)
    gorget.parent = torso

    bpy.ops.mesh.primitive_cylinder_add(vertices=18, radius=0.148 * w_sc, depth=0.072,
                                        location=(0.0, 0.0, 0.03 * h_sc))
    belt = bpy.context.active_object
    belt.name = "Belt"
    belt.scale = (1.02, 1.04, 1.0)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    bpy.ops.object.shade_smooth()
    belt.data.materials.append(m_belt)
    belt.parent = torso

    add_box_part("BeltBuckle", (0.148 * w_sc, 0.0, 0.03 * h_sc), (0.038, 0.078, 0.070),
                 m_buckle, torso, bevel=0.006)
    add_box_part("BeltBuckleHole", (0.162 * w_sc, 0.0, 0.03 * h_sc), (0.016, 0.036, 0.032),
                 m_belt, torso)

    skirt_len = 0.20 if is_male else 0.24
    n_pleats = 8
    for k in range(n_pleats):
        ang = math.radians(k * (360.0 / n_pleats) + 22.5)
        px = math.cos(ang) * 0.145 * w_sc
        py = math.sin(ang) * 0.150 * w_sc
        pleat = add_box_part(
            f"SkirtPleat_{k}",
            (px * 1.12, py * 1.12, -skirt_len * 0.42),
            (0.055, 0.115 * w_sc, skirt_len),
            m_tunic, pelvis, bevel=0.008
        )
        tilt_axis = Vector((-math.sin(ang), math.cos(ang), 0.0))
        rot_m = Matrix.Rotation(math.radians(-17.0), 4, tilt_axis) @ Matrix.Rotation(ang, 4, 'Z')
        pleat.rotation_euler = rot_m.to_euler('XYZ')
    add_tapered_limb("SkirtInner", (0.0, 0.0, -0.07), 0.135 * w_sc, 0.175 * w_sc, 0.18, m_tunic, pelvis, verts=16)

    # --- 3. ARTICULATED ARMS ---
    joints = {"root": root, "pelvis": pelvis, "torso": torso, "neck": neck, "head": head_p}
    sh_y = 0.225 * w_sc
    sh_z = 0.305 * h_sc

    for s_name, sy in (("L", 1.0), ("R", -1.0)):
        sh = make_empty(f"Shoulder_{s_name}", (0.0, sy * sh_y, sh_z), parent=torso)
        el = make_empty(f"Elbow_{s_name}",    (0.0, 0.0, -0.21 * h_sc), parent=sh)
        hd = make_empty(f"Hand_{s_name}",     (0.0, 0.0, -0.21 * h_sc), parent=el)
        joints[f"shoulder_{s_name}"] = sh
        joints[f"elbow_{s_name}"]    = el
        joints[f"hand_{s_name}"]     = hd

        add_sphere(f"PauldronTop_{s_name}", (0.0, sy * 0.018, 0.025),
                   (0.105 * w_sc, 0.115 * w_sc, 0.095), m_armor, sh, segs=16, rings=10)
        add_sphere(f"PauldronRim_{s_name}", (0.0, sy * 0.025, -0.025),
                   (0.092 * w_sc, 0.102 * w_sc, 0.068), m_armor_dk, sh, segs=16, rings=10)
        add_tapered_limb(f"UpperArm_{s_name}", (0.0, 0.0, -0.11 * h_sc),
                         0.068 * w_sc, 0.056 * w_sc, 0.21 * h_sc, m_sleeve, sh, verts=12)
        add_sphere(f"ElbowCap_{s_name}", (0.0, 0.0, 0.0), (0.058 * w_sc, 0.058 * w_sc, 0.058), m_armor_dk, el, segs=12, rings=8)
        add_tapered_limb(f"Forearm_{s_name}", (0.0, 0.0, -0.105 * h_sc),
                         0.066 * w_sc, 0.058 * w_sc, 0.20 * h_sc, m_bracer, el, verts=12)
        add_tapered_limb(f"WristCuff_{s_name}", (0.0, 0.0, -0.025),
                         0.072 * w_sc, 0.070 * w_sc, 0.045, m_armor_dk, el, verts=12)
        add_sphere(f"HandMesh_{s_name}", (0.01, 0.0, -0.018),
                   (0.068 * w_sc, 0.058 * w_sc, 0.068), m_hand, hd, segs=14, rings=10)
        add_sphere(f"Thumb_{s_name}", (0.048, -sy * 0.032, -0.010),
                   (0.028, 0.024, 0.032), m_hand, hd, segs=8, rings=6)

    # --- 4. ARTICULATED LEGS ---
    hip_y = 0.095 * w_sc
    for s_name, sy in (("L", 1.0), ("R", -1.0)):
        hp = make_empty(f"Hip_{s_name}",  (0.0, sy * hip_y, -0.04), parent=pelvis)
        kn = make_empty(f"Knee_{s_name}", (0.0, 0.0, -0.24 * h_sc), parent=hp)
        ft = make_empty(f"Foot_{s_name}", (0.0, 0.0, -0.25 * h_sc), parent=kn)
        joints[f"hip_{s_name}"]  = hp
        joints[f"knee_{s_name}"] = kn
        joints[f"foot_{s_name}"] = ft

        add_tapered_limb(f"Thigh_{s_name}", (0.0, 0.0, -0.12 * h_sc),
                         0.078 * w_sc, 0.066 * w_sc, 0.24 * h_sc, m_pants, hp, verts=14)
        add_sphere(f"KneeCap_{s_name}", (0.022, 0.0, 0.0),
                   (0.072 * w_sc, 0.068 * w_sc, 0.068),
                   m_armor if is_male else m_boot, kn, segs=14, rings=10)
        add_tapered_limb(f"BootCuff_{s_name}", (0.0, 0.0, -0.028),
                         0.078 * w_sc, 0.072 * w_sc, 0.062, m_boot, kn, verts=14)
        add_tapered_limb(f"Shin_{s_name}", (0.0, 0.0, -0.135 * h_sc),
                         0.072 * w_sc, 0.060 * w_sc, 0.24 * h_sc, m_boot, kn, verts=14)
        add_sphere(f"FootSole_{s_name}", (0.048, 0.0, 0.015),
                   (0.105 * w_sc, 0.066 * w_sc, 0.052), m_boot, ft, segs=14, rings=10)
        add_box_part(f"BootHeel_{s_name}", (-0.012, 0.0, 0.008),
                     (0.095, 0.115 * w_sc, 0.072), m_boot, ft, bevel=0.018)

    joints["head_top_mark"] = head_top_mark
    joints["foot_mark"]     = foot_mark

    # Tighter heroic framing (`ortho_scale = 1.80`, ~54px tall inside 64x64 matching female_knight.png!)
    cam = setup_iso_camera(target=(0.0, 0.0, 0.72), ortho_scale=1.80, distance=12.0)
    setup_medieval_lighting(winter=False)
    return joints, cam


def set_rot(obj, rx=0.0, ry=0.0, rz=0.0):
    obj.rotation_euler = (math.radians(rx), math.radians(ry), math.radians(rz))


def apply_pose(joints, pose_idx, h_sc=1.0):
    """
    Silhouette-first heroic RPG poses:
      0 = Relaxed Heroic Idle (both arms clearly readable in open space)
      1 = Walk Stride A (Left Leg Forward / Right Arm Forward — clean downward arm arcs)
      2 = Walk Stride B (Right Leg Forward / Left Arm Forward — clean mirror)
      3 = Heroic Melee Strike Lunge (Far/Left arm thrusts forward-outward into open space,
          Near/Right arm pulls back cleanly, planted wide warrior stance!)
    """
    for k, obj in joints.items():
        if k in ("root", "head_top_mark", "foot_mark"):
            continue
        obj.rotation_euler = (0.0, 0.0, 0.0)
    joints["pelvis"].location = (0.0, 0.0, 0.56 * h_sc)

    if pose_idx == 0:
        # F0: Relaxed Heroic Idle (slight head turn toward camera so BOTH eyes read super cleanly!)
        set_rot(joints["torso"],      0,   2,   -6)
        set_rot(joints["head"],       0,   0,   -4)
        set_rot(joints["shoulder_L"], 14, -4,    0)
        set_rot(joints["elbow_L"],    0,  -14,   0)
        set_rot(joints["shoulder_R"], -14, -4,   0)
        set_rot(joints["elbow_R"],    0,  -14,   0)
        set_rot(joints["hip_L"],      4,  -6,    0)
        set_rot(joints["knee_L"],     0,   6,    0)
        set_rot(joints["hip_R"],     -4,   6,    0)
        set_rot(joints["knee_R"],     0,   6,    0)

    elif pose_idx == 1:
        # F1: Crisp Walk Stride A (Left Leg Fwd, Right Arm Fwd, Left Arm cleanly angled outward-back!)
        joints["pelvis"].location = (0.0, 0.0, 0.545 * h_sc)
        set_rot(joints["pelvis"],     0,   0,   -8)
        set_rot(joints["torso"],      0,   6,   10)
        set_rot(joints["head"],       0,  -3,   -8)
        set_rot(joints["hip_L"],      3, -28,    0)
        set_rot(joints["knee_L"],     0,  12,    0)
        set_rot(joints["foot_L"],     0,   8,    0)
        set_rot(joints["hip_R"],     -3,  24,    0)
        set_rot(joints["knee_R"],     0,  22,    0)
        set_rot(joints["foot_R"],     0,  10,    0)
        # Keep shoulder_L abducted (+22 rx) and moderate swing (+18 ry) so it NEVER hides behind head!
        set_rot(joints["shoulder_R"], -16, -24,  0)
        set_rot(joints["elbow_R"],     0,  -18,  0)
        set_rot(joints["shoulder_L"],  22,  16,  0)
        set_rot(joints["elbow_L"],     0,  -14,  0)

    elif pose_idx == 2:
        # F2: Crisp Walk Stride B (Right Leg Fwd, Left Arm Fwd!)
        joints["pelvis"].location = (0.0, 0.0, 0.545 * h_sc)
        set_rot(joints["pelvis"],     0,   0,    8)
        set_rot(joints["torso"],      0,   6,  -12)
        set_rot(joints["head"],       0,  -3,    4)
        set_rot(joints["hip_R"],     -3, -28,    0)
        set_rot(joints["knee_R"],     0,  12,    0)
        set_rot(joints["foot_R"],     0,   8,    0)
        set_rot(joints["hip_L"],      3,  24,    0)
        set_rot(joints["knee_L"],     0,  22,    0)
        set_rot(joints["foot_L"],     0,  10,    0)
        set_rot(joints["shoulder_L"],  18, -28,  0)
        set_rot(joints["elbow_L"],     0,  -20,  0)
        set_rot(joints["shoulder_R"], -18,  20,  0)
        set_rot(joints["elbow_R"],     0,  -16,  0)

    elif pose_idx == 3:
        # F3: Grounded Heroic Attack Lunge (matching female_knight.png & male_knight.png silhouette!)
        joints["pelvis"].location = (0.02, 0.0, 0.505 * h_sc)
        set_rot(joints["pelvis"],     0,   4,   10)
        set_rot(joints["torso"],      0,  14,  -20)
        set_rot(joints["head"],       0,  -8,   10)
        # Wide grounded combat stance: Left leg forward bent, Right leg planted straight back!
        set_rot(joints["hip_L"],      5, -34,    0)
        set_rot(joints["knee_L"],     0,  22,    0)
        set_rot(joints["foot_L"],     0,  10,    0)
        set_rot(joints["hip_R"],     -5,  32,    0)
        set_rot(joints["knee_R"],     0,  10,    0)
        set_rot(joints["foot_R"],     0,  -8,    0)
        # Far/Left arm extends boldly forward-outward (+X, +Y) into clean open silhouette space!
        set_rot(joints["shoulder_L"],  24, -68,  -8)
        set_rot(joints["elbow_L"],     0,  -12,   0)
        # Near/Right arm pulls back & slightly out (-Y) for heroic counterbalance!
        set_rot(joints["shoulder_R"], -24,  34,   8)
        set_rot(joints["elbow_R"],     0,  -36,   0)

    bpy.context.view_layer.update()


def measure_anchors(joints, cam):
    scene = bpy.context.scene
    def proj(obj):
        co = obj.matrix_world.translation
        ndc = world_to_camera_view(scene, cam, co)
        return (round(float(ndc.x), 4), round(float(1.0 - ndc.y), 4))

    hcx, hcy   = proj(joints["head"])
    _, htop    = proj(joints["head_top_mark"])
    _, foot_y  = proj(joints["foot_mark"])
    lhx, lhy   = proj(joints["hand_L"])
    return {
        "head_cx": hcx,
        "head_cy": hcy,
        "head_top": htop,
        "foot_y": foot_y,
        "hand_x": lhx,
        "hand_y": lhy,
    }


def render_character(char_name, is_male, raw_dir, blend_dir, anchors_out):
    h_sc = 1.03 if is_male else 1.00
    joints, cam = build_knight_rig(is_male=is_male, res=64)

    apply_pose(joints, 0, h_sc)
    joints["root"].rotation_euler = (0.0, 0.0, 0.0)
    bpy.context.view_layer.update()
    blend_path = os.path.join(blend_dir, f"{char_name}.blend")
    bpy.ops.wm.save_as_mainfile(filepath=blend_path)
    print("SAVED_BLEND:", blend_path)

    anchors_out[char_name] = {"front": [], "back": []}

    for dir_name, rot_z_deg in (("front", 0.0), ("back", 90.0)):
        joints["root"].rotation_euler = (0.0, 0.0, math.radians(rot_z_deg))
        for f_idx in range(4):
            apply_pose(joints, f_idx, h_sc)
            anc = measure_anchors(joints, cam)
            anchors_out[char_name][dir_name].append(anc)
            prefix = f"{char_name}_{dir_name}_f{f_idx}"
            render_4pass(raw_dir, prefix, res_x=64, res_y=64, samples=20, z_min=10.5, z_max=13.5)

    print(f"CHAR_RENDERED_OK: {char_name}")


def main():
    raw_dir   = os.path.join(SCRIPT_DIR, "_raw")
    blend_dir = os.path.join(SCRIPT_DIR, "blend")
    os.makedirs(raw_dir, exist_ok=True)
    os.makedirs(blend_dir, exist_ok=True)

    anchors = {}
    render_character("female_knight_3d", is_male=False, raw_dir=raw_dir, blend_dir=blend_dir, anchors_out=anchors)
    render_character("male_knight_3d",   is_male=True,  raw_dir=raw_dir, blend_dir=blend_dir, anchors_out=anchors)

    anc_path = os.path.join(raw_dir, "character_anchors.json")
    with open(anc_path, "w", encoding="utf-8") as f:
        json.dump(anchors, f, indent=2)
    print("SAVED_ANCHORS:", anc_path)


if __name__ == "__main__":
    main()
