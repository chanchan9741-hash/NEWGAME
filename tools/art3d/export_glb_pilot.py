"""
Export Modular 3D Assets (.glb) for Raylib In-Game 3D -> Pixel Art Caching (M7 Option 3 Pilot).

Exports into `assets/models/`:
  - buildings/blacksmith.glb        : Full 3D Blacksmith (Y-up glTF 2.0)
  - chars/{female,male}_*.glb       : Articulated rigid body segments, each centered at its exact joint pivot!
  - gear/hair_ponytail.glb          : Neutral tintable ponytail + gold hair tie (exact Head socket scale!)
  - gear/helm_knight.glb            : Steel & gold knight sallet helmet (exact Head socket scale!)
  - gear/wep_iron_sword.glb         : Classic steel broadsword (exact Hand grip pivot!)
  - gear/wep_rune_greatsword.glb    : Winged greatsword w/ glowing arcane rune core (exact Hand grip pivot!)
  - gear/wep_crystal_staff.glb      : Oak wizard staff w/ glowing crystal orb (exact Hand grip pivot!)
  - gear/shield_kite.glb            : Steel-rimmed heraldic kite shield (exact Offhand pivot!)

All materials export clean BaseColor + Emissive factors read natively by Raylib 6.0 `LoadModel()`.
"""

import math
import os
import sys
import bpy
from mathutils import Vector

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
REPO_ROOT  = os.path.abspath(os.path.join(SCRIPT_DIR, "..", ".."))
MODELS_DIR = os.path.join(REPO_ROOT, "assets", "models")

if SCRIPT_DIR not in sys.path:
    sys.path.insert(0, SCRIPT_DIR)

from common import reset_scene, make_mat, hex_to_linear_rgba
import build_blacksmith
import build_hair_samples
import build_character_samples


def convert_emissives_to_principled():
    """
    Ensure every material uses Principled BSDF (glTF 2.0 exporter maps Principled
    Base Color + Emission Color/Strength cleanly into standard glTF PBR factors that Raylib reads!).
    """
    for mat in bpy.data.materials:
        if not mat.use_nodes or "hex_color" not in mat:
            continue
        is_em = bool(mat.get("is_emissive", 0))
        rgba = hex_to_linear_rgba(mat["hex_color"])
        nt = mat.node_tree
        nt.nodes.clear()
        out = nt.nodes.new("ShaderNodeOutputMaterial")
        bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
        bsdf.inputs["Base Color"].default_value = rgba
        bsdf.inputs["Roughness"].default_value = 0.72
        if is_em:
            if "Emission Color" in bsdf.inputs:
                bsdf.inputs["Emission Color"].default_value = rgba
            if "Emission Strength" in bsdf.inputs:
                bsdf.inputs["Emission Strength"].default_value = 1.0
        nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])


def export_selected_glb(filepath, objects):
    os.makedirs(os.path.dirname(filepath), exist_ok=True)
    bpy.ops.object.select_all(action='DESELECT')
    valid = []
    for o in objects:
        if o is not None and o.type in ('MESH', 'CURVE'):
            o.select_set(True)
            valid.append(o)
    if not valid:
        raise RuntimeError(f"No exportable meshes for {filepath}")
    bpy.context.view_layer.objects.active = valid[0]

    # Convert any NURBS/Bezier curves cleanly to meshes before export
    has_curve = any(o.type == 'CURVE' for o in valid)
    if has_curve:
        bpy.ops.object.convert(target='MESH')

    bpy.ops.export_scene.gltf(
        filepath=filepath,
        export_format='GLB',
        use_selection=True,
        export_apply=True,
        export_yup=True,
        export_materials='EXPORT',
        export_normals=True,
        export_texcoords=False,
        export_cameras=False,
        export_lights=False,
    )
    print(f"  EXPORTED_GLB: {os.path.relpath(filepath, REPO_ROOT)} ({os.path.getsize(filepath)} bytes)")


def export_blacksmith_glb():
    cols = build_blacksmith.build_blacksmith_scene()
    convert_emissives_to_principled()
    # Collect visible completed building meshes (Stage1 + Stage2 + Done; exclude scaffolding, rafters, snow!)
    objs = []
    for key in ("stage1", "stage2", "done"):
        for o in cols[key].objects:
            if o.type == 'MESH':
                objs.append(o)
    export_selected_glb(os.path.join(MODELS_DIR, "buildings", "blacksmith.glb"), objs)


def export_headgear_glbs():
    # Character head radius = 0.220 vs build_hair_samples dummy radius = 0.430 -> exact socket ratio = 0.514
    HEAD_RATIO = 0.514

    # 1. Ponytail (neutral light base hair color so Raylib can tint it to ANY hair dye color at runtime!)
    rig = build_hair_samples.build_ponytail_scene()
    # Set HairAuburn base to bright neutral light-warm grey so runtime RGB dye tints vibrantly!
    for m in bpy.data.materials:
        if m.name == "HairAuburn":
            m["hex_color"] = "#e8e4e0"
    convert_emissives_to_principled()
    meshes = [o for o in bpy.data.objects if o.parent == rig and not getattr(o, "is_holdout", False) and o.type in ('MESH', 'CURVE')]
    for o in meshes:
        o.parent = None
        o.location *= HEAD_RATIO
        o.scale *= HEAD_RATIO
    bpy.context.view_layer.update()
    export_selected_glb(os.path.join(MODELS_DIR, "gear", "hair_ponytail.glb"), meshes)

    # 2. Knight Helmet
    rig2 = build_hair_samples.build_knight_helm_scene()
    convert_emissives_to_principled()
    meshes2 = [o for o in bpy.data.objects if o.parent == rig2 and not getattr(o, "is_holdout", False) and o.type in ('MESH', 'CURVE')]
    for o in meshes2:
        o.parent = None
        o.location *= HEAD_RATIO
        o.scale *= HEAD_RATIO
    bpy.context.view_layer.update()
    export_selected_glb(os.path.join(MODELS_DIR, "gear", "helm_knight.glb"), meshes2)

    # 3. Male Short Hair (neutral light tintable base -> runtime hair dye works for all villagers/lords!)
    reset_scene()
    m_hair = make_mat("ShortHairNeutral", "#e8e4e0", roughness=0.62)
    bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=16, radius=1.0, location=(-0.025, 0.0, 0.045))
    cap = bpy.context.active_object
    cap.name = "ShortHairCap"
    cap.scale = (0.48, 0.47, 0.49)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    for v in cap.data.vertices:
        if v.co.x > 0.04 and v.co.z < 0.14:
            pull = min(1.0, (v.co.x - 0.04) / 0.25) * min(1.0, (0.14 - v.co.z) / 0.25)
            v.co.x -= 0.25 * pull
            v.co.y *= (1.0 - 0.14 * pull)
    cap.data.update()
    bpy.ops.object.shade_smooth()
    cap.data.materials.append(m_hair)
    sh_parts = [cap]
    # Short spiky/swept front bangs + clean sideburns
    for idx, pts in enumerate([
        [(0.06, -0.04, 0.46, 0.11), (0.34, -0.06, 0.36, 0.11), (0.46, -0.04, 0.18, 0.055)],
        [(0.04,  0.14, 0.44, 0.10), (0.30,  0.18, 0.33, 0.10), (0.44,  0.18, 0.17, 0.050)],
        [(0.02, -0.22, 0.40, 0.10), (0.24, -0.28, 0.28, 0.09), (0.38, -0.26, 0.12, 0.045)],
        [(-0.04, -0.36, 0.24, 0.09), (0.04, -0.45, 0.06, 0.075), (0.08, -0.42, -0.10, 0.035)],
        [(-0.04,  0.36, 0.24, 0.09), (0.04,  0.45, 0.06, 0.075), (0.08,  0.42, -0.10, 0.035)],
    ]):
        o = build_hair_samples.add_curved_strand(f"ShortBang_{idx}", pts, m_hair, None, bevel_res=2)
        sh_parts.append(o)
    convert_emissives_to_principled()
    for o in sh_parts:
        o.location *= HEAD_RATIO
        o.scale *= HEAD_RATIO
    bpy.context.view_layer.update()
    export_selected_glb(os.path.join(MODELS_DIR, "gear", "hair_short_m.glb"), sh_parts)

    # 4. Forest Ranger Hood (pointed medieval cowl framing face, open front!)
    reset_scene()
    m_hood = make_mat("RangerHoodGreen", "#3e784c", roughness=0.84)
    m_trim = make_mat("RangerHoodTrim",  "#c89e4a", roughness=0.65)
    bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=16, radius=1.0, location=(-0.05, 0.0, 0.05))
    hcap = bpy.context.active_object
    hcap.name = "HoodBody"
    hcap.scale = (0.55, 0.52, 0.55)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    for v in hcap.data.vertices:
        if v.co.x > 0.14 and v.co.z < 0.24:
            pull = min(1.0, (v.co.x - 0.14) / 0.26) * min(1.0, (0.24 - v.co.z) / 0.34)
            v.co.x -= 0.30 * pull
            v.co.y *= (1.0 - 0.16 * pull)
    hcap.data.update()
    bpy.ops.object.shade_smooth()
    hcap.data.materials.append(m_hood)
    # Pointed medieval hood tail drooping gracefully behind crown (-X)!
    tail = build_hair_samples.add_curved_strand(
        "HoodTail",
        [(-0.28, 0.0, 0.34, 0.22), (-0.58, 0.0, 0.26, 0.17), (-0.82, 0.0, 0.06, 0.09), (-0.90, 0.0, -0.06, 0.03)],
        m_hood, None, bevel_res=3
    )
    # Gold/leather hood face-rim arch
    rim_pts = []
    for deg in (-110, -70, -35, 0, 35, 70, 110):
        a = math.radians(deg)
        rim_pts.append((0.36 - 0.18 * (1.0 - math.cos(a)), math.sin(a) * 0.49, 0.04 + math.cos(a) * 0.46, 0.042))
    hrim = build_hair_samples.add_curved_strand("HoodRim", rim_pts, m_trim, None, bevel_res=2)
    hood_parts = [hcap, tail, hrim]
    convert_emissives_to_principled()
    for o in hood_parts:
        o.location *= HEAD_RATIO
        o.scale *= HEAD_RATIO
    bpy.context.view_layer.update()
    export_selected_glb(os.path.join(MODELS_DIR, "gear", "helm_hood.glb"), hood_parts)


def export_character_segment_glbs(prefix, is_male):
    """
    Export articulated body segments with EACH segment's own joint pivot at world (0,0,0)!
    This allows C++ in Raylib to pose any walk/attack/work/sleep animation with rigid matrix transforms.
    """
    joints, _ = build_character_samples.build_knight_rig(is_male=is_male, res=64)
    convert_emissives_to_principled()

    # Neutral resting pose so local child coordinates match exact joint pivots!
    for k, obj in joints.items():
        if k in ("root", "head_top_mark", "foot_mark"):
            continue
        obj.rotation_euler = (0.0, 0.0, 0.0)
    bpy.context.view_layer.update()

    # Group direct mesh children of each joint Empty, unparent cleanly keeping local offset from joint = (0,0,0)!
    joint_map = {
        "pelvis":   joints["pelvis"],
        "torso":    joints["torso"],
        "head":     joints["head"],
        "arm_u_l":  joints["shoulder_L"],
        "arm_u_r":  joints["shoulder_R"],
        "arm_f_l":  joints["elbow_L"],
        "arm_f_r":  joints["elbow_R"],
        "hand_l":   joints["hand_L"],
        "hand_r":   joints["hand_R"],
        "leg_u_l":  joints["hip_L"],
        "leg_u_r":  joints["hip_R"],
        "leg_l_l":  joints["knee_L"],
        "leg_l_r":  joints["knee_R"],
        "foot_l":   joints["foot_L"],
        "foot_r":   joints["foot_R"],
    }

    # Include Neck cylinder inside Torso so neck attaches cleanly at top of torso!
    neck_empty = joints["neck"]
    for o in list(bpy.data.objects):
        if o.parent == neck_empty and o.type == 'MESH':
            o.parent = joints["torso"]
            o.location = o.location + neck_empty.location

    for seg_name, j_empty in joint_map.items():
        children = [o for o in bpy.data.objects if o.parent == j_empty and o.type == 'MESH']
        if not children:
            continue
        # Temporarily move joint to origin (keeping children's local offset from joint!)
        saved_loc = j_empty.location.copy()
        saved_parent = j_empty.parent
        j_empty.parent = None
        j_empty.location = (0.0, 0.0, 0.0)
        bpy.context.view_layer.update()

        export_selected_glb(os.path.join(MODELS_DIR, "chars", f"{prefix}_{seg_name}.glb"), children)

        j_empty.parent = saved_parent
        j_empty.location = saved_loc
        bpy.context.view_layer.update()


def _add_box(name, loc, size, mat, rot_deg=(0, 0, 0), bevel=0.0):
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=loc)
    o = bpy.context.active_object
    o.name = name
    o.scale = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    o.rotation_euler = tuple(math.radians(a) for a in rot_deg)
    if bevel > 0.0:
        m = o.modifiers.new("Bevel", 'BEVEL')
        m.width = bevel
        m.segments = 1
    o.data.materials.append(mat)
    return o


def _add_cyl(name, loc, r1, r2, depth, mat, verts=12, rot_deg=(0, 0, 0)):
    bpy.ops.mesh.primitive_cone_add(vertices=verts, radius1=r1, radius2=r2, depth=depth, location=loc)
    o = bpy.context.active_object
    o.name = name
    o.rotation_euler = tuple(math.radians(a) for a in rot_deg)
    o.data.materials.append(mat)
    return o


def export_weapons_and_shield_glbs():
    """
    Create crisp 3D medieval weapons & kite shield centered at exact Hand grip pivot (0,0,0)!
    Weapon points along +X (forward from fist) and slightly +Z (upward).
    """
    # 1. Iron Broadsword
    reset_scene()
    m_steel = make_mat("BladeSteel", "#cfd8e6", roughness=0.25, metallic=0.72)
    m_guard = make_mat("IronGuard",  "#555c6a", roughness=0.40, metallic=0.60)
    m_grip  = make_mat("LeatherGrp", "#6e4226", roughness=0.78)
    m_gold  = make_mat("PommelGold", "#dfb044", roughness=0.30, metallic=0.65)
    parts = [
        _add_cyl("Grip",     (0.0, 0.0, 0.0),  0.026, 0.026, 0.16, m_grip),
        _add_box("Pommel",   (0.0, 0.0, -0.09), (0.055, 0.055, 0.055), m_gold, bevel=0.012),
        _add_box("Guard",    (0.0, 0.0, 0.095), (0.20, 0.048, 0.042), m_guard, bevel=0.008),
        _add_box("Blade",    (0.0, 0.0, 0.36),  (0.078, 0.024, 0.50), m_steel, bevel=0.006),
        _add_cyl("BladeTip", (0.0, 0.0, 0.665), 0.044, 0.004, 0.12, m_steel, verts=4, rot_deg=(0, 0, 45)),
    ]
    convert_emissives_to_principled()
    export_selected_glb(os.path.join(MODELS_DIR, "gear", "wep_iron_sword.glb"), parts)

    # 2. Runic Greatsword (+7 Enchanted Glowing Rune Blade!)
    reset_scene()
    m_steel = make_mat("RuneSteel",  "#9aa6ba", roughness=0.25, metallic=0.75)
    m_gold  = make_mat("RuneGold",   "#ebb946", roughness=0.28, metallic=0.70)
    m_grip  = make_mat("RuneGrip",   "#4a2838", roughness=0.78)
    m_glow  = make_mat("RuneGlow",   "#5ce6ff", emission_strength=1.0)
    parts = [
        _add_cyl("Grip",     (0.0, 0.0, 0.0),   0.028, 0.028, 0.20, m_grip),
        _add_box("Pommel",   (0.0, 0.0, -0.11), (0.068, 0.068, 0.068), m_gold, bevel=0.015),
        _add_box("Guard",    (0.0, 0.0, 0.11),  (0.28, 0.058, 0.052), m_gold, bevel=0.01),
        _add_box("Blade",    (0.0, 0.0, 0.45),  (0.115, 0.030, 0.66), m_steel, bevel=0.008),
        _add_box("RuneCore", (0.0, 0.0, 0.43),  (0.046, 0.038, 0.52), m_glow),
        _add_cyl("BladeTip", (0.0, 0.0, 0.85),  0.064, 0.005, 0.16, m_steel, verts=4, rot_deg=(0, 0, 45)),
    ]
    convert_emissives_to_principled()
    export_selected_glb(os.path.join(MODELS_DIR, "gear", "wep_rune_greatsword.glb"), parts)

    # 3. Arcane Crystal Staff
    reset_scene()
    m_wood  = make_mat("StaffWood",  "#7c4d2b", roughness=0.78)
    m_gold  = make_mat("StaffGold",  "#e6b446", roughness=0.30, metallic=0.65)
    m_orb   = make_mat("ArcaneOrb",  "#a86cff", emission_strength=1.0)
    parts = [
        _add_cyl("Shaft",    (0.0, 0.0, 0.22),  0.028, 0.034, 1.05, m_wood, verts=10),
        _add_cyl("Collar",   (0.0, 0.0, 0.72),  0.055, 0.048, 0.07, m_gold, verts=10),
        _add_box("ProngL",   (-0.07, 0.0, 0.82),(0.028, 0.028, 0.16), m_gold, rot_deg=(0, -18, 0)),
        _add_box("ProngR",   (0.07,  0.0, 0.82),(0.028, 0.028, 0.16), m_gold, rot_deg=(0,  18, 0)),
    ]
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2, radius=0.088, location=(0.0, 0.0, 0.86))
    orb = bpy.context.active_object
    orb.name = "CrystalOrb"
    orb.data.materials.append(m_orb)
    parts.append(orb)
    convert_emissives_to_principled()
    export_selected_glb(os.path.join(MODELS_DIR, "gear", "wep_crystal_staff.glb"), parts)

    # 4. Heraldic Kite Shield (mounted on offhand forearm, face pointing outward +Y / +X)
    reset_scene()
    m_rim   = make_mat("ShieldSteel","#a6b0c0", roughness=0.32, metallic=0.65)
    m_face  = make_mat("ShieldBlue", "#35558a", roughness=0.65)
    m_gold  = make_mat("ShieldGold", "#e8ba4c", roughness=0.30, metallic=0.65)
    parts = [
        _add_box("ShieldTop",    (0.0, 0.0,  0.08), (0.042, 0.25, 0.20), m_rim,  bevel=0.010),
        _add_box("ShieldFaceT",  (0.014, 0.0, 0.08),(0.032, 0.20, 0.16), m_face, bevel=0.006),
        _add_cyl("ShieldTip",    (0.0, 0.0, -0.10), 0.018, 0.135, 0.20, m_rim,  verts=4, rot_deg=(0, 0, 45)),
        _add_box("ShieldCrossV", (0.026, 0.0, 0.04),(0.020, 0.045, 0.26), m_gold),
        _add_box("ShieldCrossH", (0.026, 0.0, 0.09),(0.020, 0.17, 0.045), m_gold),
    ]
    convert_emissives_to_principled()
    export_selected_glb(os.path.join(MODELS_DIR, "gear", "shield_kite.glb"), parts)

    # 5. Curved Wooden Longbow (for Archer adventurers!)
    reset_scene()
    m_bow  = make_mat("BowOak",    "#986032", roughness=0.72)
    m_str  = make_mat("BowString", "#e6e2d8", roughness=0.80)
    m_gold = make_mat("BowGrip",   "#dfb044", roughness=0.38)
    arc = build_hair_samples.add_curved_strand(
        "BowArc",
        [(-0.14, 0.0, -0.44, 0.022), (0.04, 0.0, -0.22, 0.032), (0.09, 0.0, 0.0, 0.036),
         (0.04, 0.0, 0.22, 0.032), (-0.14, 0.0, 0.44, 0.022)],
        m_bow, None, bevel_res=2
    )
    bstr = _add_cyl("BowStringCyl", (-0.135, 0.0, 0.0), 0.011, 0.011, 0.86, m_str, verts=6)
    bgrip = _add_cyl("BowGripCyl",  (0.09, 0.0, 0.0), 0.042, 0.042, 0.12, m_gold, verts=8)
    convert_emissives_to_principled()
    export_selected_glb(os.path.join(MODELS_DIR, "gear", "wep_longbow.glb"), [arc, bstr, bgrip])

    # 6. Woodcutter / Worker Hand Axe (for Villagers/Artisans working!)
    reset_scene()
    m_wood  = make_mat("AxeWood",  "#8b5830", roughness=0.78)
    m_steel = make_mat("AxeSteel", "#b8c2d0", roughness=0.32, metallic=0.68)
    m_dark  = make_mat("AxeHead",  "#5a6270", roughness=0.45, metallic=0.60)
    axe_parts = [
        _add_cyl("AxeHandle", (0.0, 0.0, 0.14), 0.026, 0.024, 0.56, m_wood, verts=8),
        _add_box("AxeSocket", (0.0, 0.0, 0.38), (0.075, 0.055, 0.085), m_dark, bevel=0.008),
        _add_box("AxeBlade",  (0.09, 0.0, 0.38),(0.13, 0.026, 0.175), m_steel, rot_deg=(0, 8, 0), bevel=0.006),
    ]
    convert_emissives_to_principled()
    export_selected_glb(os.path.join(MODELS_DIR, "gear", "tool_axe.glb"), axe_parts)


def main():
    print("[EXPORT_GLB] Exporting modular 3D assets for Raylib 6.0...")
    export_blacksmith_glb()
    export_headgear_glbs()
    export_character_segment_glbs("female", is_male=False)
    export_character_segment_glbs("male",   is_male=True)
    export_weapons_and_shield_glbs()
    print("[EXPORT_GLB] ALL_GLBS_EXPORTED_OK")


if __name__ == "__main__":
    main()
