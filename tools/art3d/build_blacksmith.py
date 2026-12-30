"""
Procedural 3D Medieval Blacksmith Builder & Multi-State Baker (NEWGAME M7-1 Pilot v2).

Generates `tools/art3d/blend/blacksmith.blend` and renders 4 crisp variants from ONE 3D model:
  1. blacksmith_done   : Full completed blacksmith (clean staggered slate shingles,
                         hollow stone door arch + warm oak door, unobstructed glowing forge & horned anvil!)
  2. blacksmith_winter : Auto-draped 3D snow caps on roof, awning, chimney & plinth (zero rafter poke-through!)
  3. blacksmith_stage1 : Construction stage 1 (stone plinth + timber frame + scaffolding)
  4. blacksmith_stage2 : Construction stage 2 (plaster walls + exposed rafters + chimney & forge masonry)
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
    make_mat, render_4pass, make_collection, link_to, add_box, add_cylinder,
)


def add_prism_gable(name, x_min, x_max, y_min, y_max, z_eave, z_peak, mat, col):
    xm = 0.5 * (x_min + x_max)
    verts = [
        (x_min, y_min, z_eave), (x_max, y_min, z_eave), (xm, y_min, z_peak),
        (x_min, y_max, z_eave), (x_max, y_max, z_eave), (xm, y_max, z_peak),
    ]
    faces = [
        (0, 1, 2), (5, 4, 3),
        (0, 3, 4, 1), (1, 4, 5, 2), (0, 2, 5, 3),
    ]
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    obj.data.materials.append(mat)
    return link_to(obj, col)


def add_sloped_slab(name, p0, p1, y_min, y_max, thickness, mat, col):
    dx = p1[0] - p0[0]
    dz = p1[1] - p0[1]
    L = math.hypot(dx, dz)
    nx, nz = -dz / L, dx / L
    if nz < 0:
        nx, nz = -nx, -nz
    bx0, bz0 = p0[0] - nx * thickness, p0[1] - nz * thickness
    bx1, bz1 = p1[0] - nx * thickness, p1[1] - nz * thickness

    verts = [
        (p0[0], y_min, p0[1]), (p1[0], y_min, p1[1]), (bx1, y_min, bz1), (bx0, y_min, bz0),
        (p0[0], y_max, p0[1]), (p1[0], y_max, p1[1]), (bx1, y_max, bz1), (bx0, y_max, bz0),
    ]
    faces = [
        (0, 1, 2, 3), (7, 6, 5, 4),
        (0, 4, 5, 1), (2, 6, 7, 3),
        (1, 5, 6, 2), (0, 3, 7, 4),
    ]
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    obj.data.materials.append(mat)
    return link_to(obj, col)


def add_shingle_courses(prefix, p_eave, p_top, y_min, y_max, n_courses, n_cols, mat_a, mat_b, col, thick=0.036):
    """
    Create crisp staggered 3D medieval slate roof tiles along a roof slope!
    Alternating slight thickness & two slate shades gives unmistakable chunky pixel-art shingle rows.
    """
    # Continuous dark under-sheathing so zero gaps ever show between tiles
    add_sloped_slab(f"{prefix}_Deck", (p_eave[0], p_eave[1] - 0.012), (p_top[0], p_top[1] - 0.012),
                    y_min + 0.01, y_max - 0.01, 0.030, mat_b, col)

    y_span = y_max - y_min
    tile_y = y_span / n_cols
    for i in range(n_courses):
        t0 = i / n_courses
        t1 = min(1.0, (i + 1.06) / n_courses)
        x0 = p_eave[0] + (p_top[0] - p_eave[0]) * t0
        z0 = p_eave[1] + (p_top[1] - p_eave[1]) * t0 + 0.014
        x1 = p_eave[0] + (p_top[0] - p_eave[0]) * t1
        z1 = p_eave[1] + (p_top[1] - p_eave[1]) * t1
        # Stagger brick-style joints every other row!
        stagger = (tile_y * 0.5) if (i % 2 == 1) else 0.0
        for c in range(n_cols + 1):
            cy0 = max(y_min, y_min + c * tile_y - stagger + 0.008)
            cy1 = min(y_max, y_min + (c + 1) * tile_y - stagger - 0.008)
            if cy1 - cy0 < 0.03:
                continue
            mat_t = mat_a if ((i + c) % 2 == 0) else mat_b
            # Slight per-tile height bump (0.005) creates crisp stepped pixel shingle cadence
            bump = 0.005 if ((i * 3 + c) % 2 == 0) else 0.0
            add_sloped_slab(f"{prefix}_T{i}_{c}", (x0, z0 + bump), (x1, z1 + bump),
                            cy0, cy1, thick, mat_t, col)


def add_beam_between(name, a, b, width, depth, mat, col):
    va = Vector(a)
    vb = Vector(b)
    mid = (va + vb) * 0.5
    diff = vb - va
    length = diff.length
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=mid)
    obj = bpy.context.active_object
    obj.name = name
    obj.scale = (width, depth, length)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    obj.rotation_mode = 'QUATERNION'
    obj.rotation_quaternion = diff.to_track_quat('Z', 'Y')
    obj.data.materials.append(mat)
    return link_to(obj, col)


def build_blacksmith_scene():
    reset_scene()

    # === MEDIEVAL PIXEL-ART PALETTE (harmonized with NEWGAME characters!) ===
    m_stone_base  = make_mat("StoneBase",   "#8e9299", roughness=0.88, mat_tag=1)
    m_stone_dark  = make_mat("StoneDark",   "#6b707a", roughness=0.90, mat_tag=2)
    m_stone_warm  = make_mat("StoneWarm",   "#a4998b", roughness=0.85, mat_tag=3)
    m_plaster     = make_mat("Plaster",     "#e6d2ab", roughness=0.86, mat_tag=4)
    m_timber      = make_mat("TimberDark",  "#764624", roughness=0.78, mat_tag=5)
    m_timber_warm = make_mat("TimberWarm",  "#aa6a34", roughness=0.72, mat_tag=6)
    m_door        = make_mat("DoorWood",    "#96562b", roughness=0.72, mat_tag=7)
    m_slate_a     = make_mat("SlateA",      "#5c6a82", roughness=0.70, mat_tag=8)
    m_slate_b     = make_mat("SlateB",      "#4a566b", roughness=0.74, mat_tag=9)
    m_iron        = make_mat("IronDark",    "#3c424f", roughness=0.42, metallic=0.45, mat_tag=10, specular_boost=True)
    m_anvil       = make_mat("AnvilSteel",  "#7e8898", roughness=0.30, metallic=0.68, mat_tag=11, specular_boost=True)
    m_gold        = make_mat("BrassGold",   "#e4b54a", roughness=0.32, metallic=0.55, mat_tag=12, specular_boost=True)
    m_banner      = make_mat("BannerRed",   "#c63a32", roughness=0.80, mat_tag=13)
    m_water       = make_mat("WaterBlue",   "#50a8ee", roughness=0.22, mat_tag=14, specular_boost=True)
    m_coal        = make_mat("CoalBlack",   "#2b2d36", roughness=0.92, mat_tag=15)
    m_brick_forge = make_mat("ForgeBrick",  "#b56a4a", roughness=0.84, mat_tag=16)
    m_snow        = make_mat("SnowCap",     "#eaf2fc", roughness=0.58, mat_tag=17, specular_boost=True)
    m_scaffold    = make_mat("Scaffold",    "#c49254", roughness=0.82, mat_tag=18)

    # Emissive glow materials
    m_win_glow    = make_mat("WindowGlow",  "#ffc842", emission_strength=1.45, mat_tag=20)
    m_fire_core   = make_mat("FireCore",    "#ffe85c", emission_strength=1.95, mat_tag=21)
    m_fire_outer  = make_mat("FireOuter",   "#ff5c16", emission_strength=1.70, mat_tag=22)

    # Separate collections cleanly so Stage 2 rafters NEVER poke through Stage 3 roof!
    c_stage1  = make_collection("Stage1_FoundationFrame")
    c_scaff   = make_collection("Stage1_Scaffolding")
    c_stage2  = make_collection("Stage2_WallsMasonry")
    c_rafters = make_collection("Stage2_ExposedRaftersOnly")
    c_done    = make_collection("Stage3_FinishedRoofProps")
    c_winter  = make_collection("Winter_SnowCaps")

    # =========================================================================
    # 1. STONE FOUNDATION PLINTH & COURTYARD (Cozy broad 1.12 x 1.06 footprint!)
    # =========================================================================
    add_box("PlinthMain", (0.0, 0.0, 0.055), (1.10, 1.04, 0.11), m_stone_base, c_stage1, bevel=0.01)
    add_box("PlinthBase", (0.0, 0.0, 0.015), (1.14, 1.08, 0.03), m_stone_dark, c_stage1)

    for ix in range(5):
        bx = -0.44 + ix * 0.22
        mat_s = m_stone_base if (ix % 2 == 0) else m_stone_warm
        add_box(f"PlinthBlockSW_{ix}", (bx, -0.525, 0.065), (0.20, 0.035, 0.10), mat_s, c_stage1, bevel=0.008)
    for iy in range(5):
        by = -0.42 + iy * 0.21
        mat_s = m_stone_warm if (iy % 2 == 0) else m_stone_base
        add_box(f"PlinthBlockSE_{iy}", (0.555, by, 0.060), (0.035, 0.19, 0.095), mat_s, c_stage1, bevel=0.008)

    # Porch courtyard flagstone tiles (right half X in [0.02, 0.54])
    for ix in range(2):
        for iy in range(4):
            fx = 0.16 + ix * 0.24
            fy = -0.36 + iy * 0.24
            fm = m_stone_warm if ((ix + iy) % 2 == 0) else m_stone_base
            add_box(f"Flagstone_{ix}_{iy}", (fx, fy, 0.118), (0.215, 0.215, 0.025), fm, c_stage1, bevel=0.006)

    # Stone doorstep in front of workshop door
    add_box("DoorStep", (-0.18, -0.56, 0.048), (0.27, 0.12, 0.085), m_stone_warm, c_stage1, bevel=0.008)

    # =========================================================================
    # 2. MAIN TIMBER FRAME POSTS & BEAMS (Taller, welcoming door & airy porch!)
    # =========================================================================
    w_x0, w_x1 = -0.52, 0.02
    w_y0, w_y1 = -0.49, 0.49
    w_xm = 0.5 * (w_x0 + w_x1)  # -0.25
    z_floor = 0.11
    z_eave  = 0.74              # Generous wall height -> knight stands comfortably under door lintel!
    z_peak  = 1.24              # Broad cozy medieval gable pitch

    for px in (w_x0, w_x1):
        for py in (w_y0, w_y1):
            add_box(f"Post_{px:.2f}_{py:.2f}", (px, py, 0.5 * (z_floor + z_eave)),
                    (0.068, 0.068, z_eave - z_floor), m_timber, c_stage1, bevel=0.005)
    add_box("PostFrontMid", (-0.34, w_y0 - 0.008, 0.5 * (z_floor + z_eave)),
            (0.052, 0.052, z_eave - z_floor), m_timber, c_stage1)

    # Horizontal plate beams (100% parallel to ground X and Y axes!)
    add_box("BeamFrontTop", (w_xm, w_y0 - 0.012, z_eave), (w_x1 - w_x0 + 0.075, 0.068, 0.068), m_timber, c_stage1)
    add_box("BeamBackTop",  (w_xm, w_y1 + 0.012, z_eave), (w_x1 - w_x0 + 0.075, 0.068, 0.068), m_timber, c_stage1)
    add_box("BeamSideLeft", (w_x0 - 0.012, 0.0, z_eave),  (0.068, w_y1 - w_y0 + 0.075, 0.068), m_timber, c_stage1)
    add_box("BeamSideRight",(w_x1 + 0.012, 0.0, z_eave),  (0.068, w_y1 - w_y0 + 0.075, 0.068), m_timber, c_stage1)

    # Gable front king-post & V-bracing struts
    add_box("GableKingPost", (w_xm, w_y0 - 0.014, 0.5 * (z_eave + z_peak)),
            (0.056, 0.056, z_peak - z_eave), m_timber, c_stage1)
    add_beam_between("GableBraceL", (w_xm, w_y0 - 0.014, z_eave + 0.03),
                     (w_x0 + 0.12, w_y0 - 0.014, z_eave + 0.25), 0.046, 0.046, m_timber, c_stage1)
    add_beam_between("GableBraceR", (w_xm, w_y0 - 0.014, z_eave + 0.03),
                     (w_x1 - 0.12, w_y0 - 0.014, z_eave + 0.25), 0.046, 0.046, m_timber, c_stage1)
    add_box("RidgeBeamCore", (w_xm, 0.0, z_peak + 0.03), (0.09, (w_y1 - w_y0) + 0.20, 0.092), m_timber_warm, c_stage1, bevel=0.008)

    # Porch outer oak posts — airy eave (0.63) & beam tucked cleanly UNDER roof lip so forge & anvil shine unobstructed!
    p_x = 0.50
    p_eave_z = 0.63
    for py in (-0.45, 0.45):
        add_box(f"PorchBase_{py:.2f}", (p_x, py, 0.15), (0.115, 0.115, 0.08), m_stone_base, c_stage1, bevel=0.008)
        add_box(f"PorchBand_{py:.2f}", (p_x, py, 0.195), (0.095, 0.095, 0.032), m_iron, c_stage1)
        add_box(f"PorchPost_{py:.2f}", (p_x, py, 0.5 * (0.19 + p_eave_z - 0.03)),
                (0.072, 0.072, p_eave_z - 0.22), m_timber_warm, c_stage1, bevel=0.006)
    add_box("PorchBeamOuter", (p_x - 0.01, 0.0, p_eave_z - 0.045), (0.068, 0.98, 0.062), m_timber_warm, c_stage1, bevel=0.005)
    add_beam_between("PorchBraceF1", (p_x, -0.45, p_eave_z - 0.16), (p_x, -0.32, p_eave_z - 0.05), 0.042, 0.042, m_timber, c_stage1)
    add_beam_between("PorchBraceF2", (p_x, -0.45, p_eave_z - 0.16), (p_x - 0.16, -0.45, p_eave_z - 0.02), 0.042, 0.042, m_timber, c_stage1)
    add_beam_between("PorchBraceB1", (p_x, 0.45, p_eave_z - 0.16), (p_x, 0.32, p_eave_z - 0.05), 0.042, 0.042, m_timber, c_stage1)

    # Stage 1 ONLY: wooden scaffolding planks & stacked lumber pile
    add_box("ScaffPlank1", (0.24, -0.24, 0.38), (0.38, 0.13, 0.028), m_scaffold, c_scaff)
    add_box("ScaffLeg1",   (0.11, -0.24, 0.24), (0.042, 0.042, 0.28), m_scaffold, c_scaff)
    add_box("ScaffLeg2",   (0.37, -0.24, 0.24), (0.042, 0.042, 0.28), m_scaffold, c_scaff)
    add_box("LumberPile1", (-0.18, -0.36, 0.165), (0.34, 0.085, 0.065), m_timber_warm, c_scaff)
    add_box("LumberPile2", (-0.16, -0.32, 0.23),  (0.31, 0.075, 0.058), m_scaffold, c_scaff)

    # =========================================================================
    # 3. STAGE 2: PLASTER WALLS, EXPOSED RAFTERS (Stage 2 ONLY!), CHIMNEY & FORGE
    # =========================================================================
    add_box("CabinPlaster", (w_xm, 0.0, 0.5 * (z_floor + z_eave)),
            (w_x1 - w_x0 - 0.02, w_y1 - w_y0 - 0.02, z_eave - z_floor), m_plaster, c_stage2)
    add_prism_gable("CabinGable", w_x0 + 0.01, w_x1 - 0.01, w_y0 + 0.01, w_y1 - 0.01,
                    z_eave - 0.01, z_peak, m_plaster, c_stage2)
    for k in range(3):
        add_box(f"QuoinSW_{k}", (w_x0 - 0.015, w_y0 - 0.015, 0.17 + k * 0.10),
                (0.09, 0.09, 0.08), m_stone_base if k % 2 == 0 else m_stone_warm, c_stage2, bevel=0.006)

    # Exposed timber rafters — strictly in `c_rafters`, hidden when Stage 3 finished roof is on!
    for iy in range(6):
        ry = -0.47 + iy * 0.188
        add_beam_between(f"RafterL_{iy}", (w_x0 - 0.07, ry, z_eave - 0.04), (w_xm, ry, z_peak + 0.01),
                         0.042, 0.046, m_timber, c_rafters)
        add_beam_between(f"RafterR_{iy}", (w_x1 + 0.04, ry, z_eave - 0.01), (w_xm, ry, z_peak + 0.01),
                         0.042, 0.046, m_timber, c_rafters)
    for iy in range(5):
        ry = -0.44 + iy * 0.22
        add_beam_between(f"PorchRafter_{iy}", (w_x1 + 0.01, ry, z_eave + 0.02), (p_x + 0.05, ry, p_eave_z),
                         0.042, 0.046, m_timber, c_rafters)

    # Stone Chimney rising cleanly from right roof slope
    ch_x, ch_y = -0.04, 0.20
    add_box("ChimneyShaft", (ch_x, ch_y, 1.04), (0.21, 0.23, 0.64), m_stone_warm, c_stage2, bevel=0.008)
    for cz in (1.02, 1.15, 1.27):
        add_box(f"ChimneyCourse_{cz:.2f}", (ch_x, ch_y, cz), (0.226, 0.246, 0.055), m_stone_base, c_stage2, bevel=0.006)
    add_box("ChimneyCrown", (ch_x, ch_y, 1.37), (0.26, 0.28, 0.068), m_stone_warm, c_stage2, bevel=0.008)
    add_box("ChimneyFlue",  (ch_x, ch_y, 1.402), (0.15, 0.17, 0.025), m_coal, c_stage2)

    # Arched Brick/Stone Forge Furnace positioned clearly in the wide-open SE porch view!
    fg_x, fg_y = 0.25, 0.14
    add_box("ForgeBase",    (fg_x, fg_y, 0.185), (0.30, 0.34, 0.15), m_stone_warm, c_stage2, bevel=0.008)
    add_box("ForgeLedge",   (fg_x + 0.045, fg_y, 0.268), (0.35, 0.37, 0.044), m_stone_base, c_stage2, bevel=0.006)
    add_box("ForgeBack",    (fg_x - 0.08, fg_y, 0.415), (0.14, 0.34, 0.27), m_stone_warm, c_stage2, bevel=0.006)
    add_box("ForgeSideL",   (fg_x + 0.055, fg_y + 0.135, 0.395), (0.21, 0.072, 0.24), m_brick_forge, c_stage2, bevel=0.008)
    add_box("ForgeSideR",   (fg_x + 0.055, fg_y - 0.135, 0.395), (0.21, 0.072, 0.24), m_brick_forge, c_stage2, bevel=0.008)
    add_box("ForgeArchTop", (fg_x + 0.055, fg_y, 0.515), (0.23, 0.35, 0.072), m_brick_forge, c_stage2, bevel=0.015)
    add_box("ForgeDarkBox", (fg_x + 0.02, fg_y, 0.375), (0.14, 0.20, 0.19), m_coal, c_stage2)

    # =========================================================================
    # 4. STAGE 3 (DONE): STAGGERED SLATE SHINGLES, TRUE WOOD DOOR, BRIGHT FIRE & ANVIL
    # =========================================================================
    ry0, ry1 = w_y0 - 0.09, w_y1 + 0.09
    add_shingle_courses("MainRoofL", (w_x0 - 0.10, z_eave - 0.05), (w_xm, z_peak + 0.02),
                        ry0, ry1, n_courses=5, n_cols=6, mat_a=m_slate_a, mat_b=m_slate_b, col=c_done)
    add_shingle_courses("MainRoofR", (w_x1 + 0.04, z_eave - 0.01), (w_xm, z_peak + 0.02),
                        ry0, ry1, n_courses=5, n_cols=6, mat_a=m_slate_a, mat_b=m_slate_b, col=c_done)

    # Gable front bargeboards (warm oak framing!)
    add_beam_between("BargeL", (w_x0 - 0.11, ry0 + 0.01, z_eave - 0.06), (w_xm, ry0 + 0.01, z_peak + 0.03),
                     0.058, 0.064, m_timber_warm, c_done)
    add_beam_between("BargeR", (w_x1 + 0.05, ry0 + 0.01, z_eave - 0.02), (w_xm, ry0 + 0.01, z_peak + 0.03),
                     0.058, 0.064, m_timber_warm, c_done)
    for iy in (-0.36, 0.0, 0.36):
        add_box(f"RidgeStrap_{iy:.2f}", (w_xm, iy, z_peak + 0.042), (0.105, 0.048, 0.098), m_iron, c_done)
    add_box("RidgeFinialF", (w_xm, ry0 - 0.01, z_peak + 0.032), (0.105, 0.052, 0.108), m_timber_warm, c_done, rot_deg=(0, 45, 0))

    # Porch Lean-To Slate Awning Roof (staggered slate tiles cleanly above porch beam!)
    add_shingle_courses("PorchRoof", (p_x + 0.09, p_eave_z - 0.005), (w_x1 + 0.01, z_eave + 0.055),
                        -0.53, 0.53, n_courses=4, n_cols=6, mat_a=m_slate_b, mat_b=m_slate_a, col=c_done, thick=0.034)
    add_box("AwningJoinBeam", (w_x1 + 0.03, 0.0, z_eave + 0.055), (0.078, 1.07, 0.068), m_timber_warm, c_done, bevel=0.006)

    # HOLLOW Stone Arch Door Surround + Prominent Warm Oak Plank Door (Bug #2 FIXED!)
    dx = -0.175
    door_h = 0.42
    door_z0 = z_floor
    # Left & right stone door jambs + stone arch top lintel (hollow center!)
    add_box("DoorJambL",   (dx - 0.105, w_y0 - 0.025, door_z0 + door_h * 0.48), (0.052, 0.068, door_h), m_stone_base, c_done, bevel=0.008)
    add_box("DoorJambR",   (dx + 0.105, w_y0 - 0.025, door_z0 + door_h * 0.48), (0.052, 0.068, door_h), m_stone_base, c_done, bevel=0.008)
    add_box("DoorLintel",  (dx,         w_y0 - 0.025, door_z0 + door_h + 0.02), (0.265, 0.072, 0.068), m_stone_warm, c_done, bevel=0.016)
    # Rich warm oak door leaf sitting cleanly proud of the wall!
    add_box("DoorLeaf",    (dx, w_y0 - 0.032, door_z0 + door_h * 0.50), (0.168, 0.044, door_h), m_door, c_done, bevel=0.005)
    # Subtle vertical plank seam groove + dark iron straps + brass door ring!
    add_box("DoorPlankRim",(dx, w_y0 - 0.055, door_z0 + door_h * 0.50), (0.012, 0.010, door_h - 0.02), m_timber, c_done)
    add_box("DoorHingeTop",(dx, w_y0 - 0.058, door_z0 + door_h * 0.72), (0.162, 0.016, 0.032), m_iron, c_done)
    add_box("DoorHingeBot",(dx, w_y0 - 0.058, door_z0 + door_h * 0.28), (0.162, 0.016, 0.032), m_iron, c_done)
    add_cylinder("DoorRing",(dx + 0.048, w_y0 - 0.066, door_z0 + door_h * 0.50), 0.025, 0.016, m_gold, c_done, vertices=10, rot_deg=(90, 0, 0))

    # Glowing Amber Window on -Y front wall (X = -0.43)
    wx = -0.43
    add_box("WinFrame", (wx, w_y0 - 0.025, 0.44), (0.155, 0.052, 0.18), m_timber, c_done, bevel=0.005)
    add_box("WinGlass", (wx, w_y0 - 0.036, 0.44), (0.112, 0.036, 0.135), m_win_glow, c_done)
    add_box("WinMullV", (wx, w_y0 - 0.054, 0.44), (0.018, 0.02, 0.14), m_timber, c_done)
    add_box("WinMullH", (wx, w_y0 - 0.054, 0.44), (0.118, 0.02, 0.018), m_timber, c_done)
    add_box("WinSill",  (wx, w_y0 - 0.048, 0.34), (0.185, 0.08, 0.034), m_timber_warm, c_done, bevel=0.004)

    # Hanging Wall Lantern beside door
    lx, ly, lz = -0.045, w_y0 - 0.075, 0.56
    add_box("LanternArm",  (lx, w_y0 - 0.042, lz + 0.045), (0.024, 0.085, 0.024), m_iron, c_done)
    add_box("LanternCap",  (lx, ly, lz + 0.022), (0.064, 0.064, 0.026), m_iron, c_done)
    add_box("LanternCore", (lx, ly, lz - 0.026), (0.050, 0.050, 0.064), m_win_glow, c_done)
    add_box("LanternBot",  (lx, ly, lz - 0.064), (0.058, 0.058, 0.022), m_iron, c_done)

    # BLAZING Forge Fire & Ember Bed pushed cleanly into the open hearth mouth (100% VISIBLE!)
    add_box("ForgeEmbers", (fg_x + 0.11, fg_y, 0.308), (0.16, 0.22, 0.06), m_fire_outer, c_done)
    add_box("FlameOuterL", (fg_x + 0.12, fg_y - 0.045, 0.388), (0.095, 0.10, 0.14), m_fire_outer, c_done, rot_deg=(10, 0, 14))
    add_box("FlameOuterR", (fg_x + 0.12, fg_y + 0.045, 0.378), (0.095, 0.10, 0.13), m_fire_outer, c_done, rot_deg=(-8, 0, -12))
    add_box("FlameCore",   (fg_x + 0.145, fg_y, 0.375), (0.085, 0.12, 0.115), m_fire_core, c_done, rot_deg=(4, 0, 6))

    # Iconic Horned Steel Anvil on Banded Oak Stump positioned cleanly right of the front post!
    ax, ay = 0.41, -0.17
    add_cylinder("AnvilStump", (ax, ay, 0.195), 0.096, 0.145, m_timber_warm, c_done, vertices=10, bevel=0.006)
    add_cylinder("StumpBand1", (ax, ay, 0.165), 0.100, 0.022, m_iron, c_done, vertices=10)
    add_cylinder("StumpBand2", (ax, ay, 0.230), 0.100, 0.022, m_iron, c_done, vertices=10)
    add_box("AnvilFoot",  (ax, ay, 0.282), (0.115, 0.145, 0.038), m_anvil, c_done, bevel=0.005)
    add_box("AnvilWaist", (ax, ay, 0.318), (0.078, 0.095, 0.046), m_anvil, c_done)
    add_box("AnvilTop",   (ax, ay + 0.01, 0.360), (0.10, 0.19, 0.048), m_anvil, c_done, bevel=0.007)
    bpy.ops.mesh.primitive_cone_add(vertices=8, radius1=0.038, radius2=0.008, depth=0.10,
                                    location=(ax, ay - 0.12, 0.364),
                                    rotation=(math.radians(90), 0, 0))
    horn = bpy.context.active_object
    horn.name = "AnvilHorn"
    horn.data.materials.append(m_anvil)
    link_to(horn, c_done)

    # Water Quench Barrel (tucked neatly left of the front porch post!)
    bx, by = 0.18, -0.40
    add_cylinder("BarrelBody",  (bx, by, 0.205), 0.080, 0.165, m_timber_warm, c_done, vertices=10, bevel=0.005)
    add_cylinder("BarrelHoop1", (bx, by, 0.165), 0.084, 0.022, m_iron, c_done, vertices=10)
    add_cylinder("BarrelHoop2", (bx, by, 0.248), 0.084, 0.022, m_iron, c_done, vertices=10)
    add_cylinder("BarrelWater", (bx, by, 0.288), 0.068, 0.015, m_water, c_done, vertices=10)

    # Coal Bin tucked beside forge right edge
    add_box("CoalBin",   (0.41, 0.34, 0.19), (0.15, 0.17, 0.13), m_timber, c_done, bevel=0.005)
    add_box("CoalMound", (0.41, 0.34, 0.265), (0.12, 0.14, 0.06), m_coal, c_done, bevel=0.02)

    # Red Blacksmith Banner hanging prominently on workshop +X wall facing porch!
    add_box("BannerRod",  (w_x1 + 0.048, -0.26, 0.56), (0.028, 0.18, 0.024), m_timber_warm, c_done)
    add_box("BannerCloth",(w_x1 + 0.048, -0.26, 0.43), (0.020, 0.14, 0.23), m_banner, c_done)
    add_box("BannerIcon", (w_x1 + 0.060, -0.26, 0.44), (0.012, 0.065, 0.052), m_gold, c_done)

    # =========================================================================
    # 5. WINTER SNOW CAPS (Clean uninterrupted sculpted snow blanket — zero poke-through!)
    # =========================================================================
    add_sloped_slab("SnowMainL", (w_x0 - 0.10, z_eave + 0.01), (w_xm, z_peak + 0.08),
                    ry0 + 0.01, ry1 - 0.01, 0.055, m_snow, c_winter)
    add_sloped_slab("SnowMainR", (w_x1 + 0.04, z_eave + 0.05), (w_xm, z_peak + 0.08),
                    ry0 + 0.01, ry1 - 0.01, 0.055, m_snow, c_winter)
    add_box("SnowRidge",    (w_xm, 0.0, z_peak + 0.095), (0.12, (w_y1 - w_y0) + 0.16, 0.055), m_snow, c_winter, bevel=0.022)
    add_sloped_slab("SnowPorch", (p_x + 0.09, p_eave_z + 0.05), (w_x1 + 0.02, z_eave + 0.115),
                    -0.52, 0.52, 0.055, m_snow, c_winter)
    add_box("SnowChimney",  (ch_x, ch_y, 1.42), (0.265, 0.285, 0.042), m_snow, c_winter, bevel=0.016)
    add_box("SnowDoorStep", (-0.18, -0.58, 0.10), (0.25, 0.065, 0.032), m_snow, c_winter, bevel=0.012)

    setup_iso_camera(target=(0.0, 0.0, 0.62), ortho_scale=2.08, distance=14.0)
    setup_medieval_lighting(winter=False)

    return {
        "stage1":  c_stage1,
        "scaff":   c_scaff,
        "stage2":  c_stage2,
        "rafters": c_rafters,
        "done":    c_done,
        "winter":  c_winter,
    }


def set_col_visible(col, visible):
    col.hide_render = not visible
    col.hide_viewport = not visible


def main():
    raw_dir   = os.path.join(SCRIPT_DIR, "_raw")
    blend_dir = os.path.join(SCRIPT_DIR, "blend")
    os.makedirs(raw_dir, exist_ok=True)
    os.makedirs(blend_dir, exist_ok=True)

    cols = build_blacksmith_scene()

    # Default view = Completed (rafters hidden so roof tiles are 100% clean!)
    set_col_visible(cols["stage1"],  True)
    set_col_visible(cols["scaff"],   False)
    set_col_visible(cols["stage2"],  True)
    set_col_visible(cols["rafters"], False)
    set_col_visible(cols["done"],    True)
    set_col_visible(cols["winter"],  False)
    blend_path = os.path.join(blend_dir, "blacksmith.blend")
    bpy.ops.wm.save_as_mainfile(filepath=blend_path)
    print("SAVED_BLEND:", blend_path)

    # Render at 144x144 logical pixel art (ideal crisp pixel density harmonized with chibi characters!)
    RES = 144

    # --- VARIANT 1: COMPLETED ---
    render_4pass(raw_dir, "blacksmith_done", res_x=RES, res_y=RES, samples=24, z_min=12.2, z_max=15.8)

    # --- VARIANT 2: CONSTRUCTION STAGE 1 (Foundation + Frame + Scaffolding) ---
    set_col_visible(cols["stage1"],  True)
    set_col_visible(cols["scaff"],   True)
    set_col_visible(cols["stage2"],  False)
    set_col_visible(cols["rafters"], False)
    set_col_visible(cols["done"],    False)
    set_col_visible(cols["winter"],  False)
    render_4pass(raw_dir, "blacksmith_stage1", res_x=RES, res_y=RES, samples=20, z_min=12.2, z_max=15.8)

    # --- VARIANT 3: CONSTRUCTION STAGE 2 (Walls + Exposed Rafters + Masonry) ---
    set_col_visible(cols["stage1"],  True)
    set_col_visible(cols["scaff"],   False)
    set_col_visible(cols["stage2"],  True)
    set_col_visible(cols["rafters"], True)
    set_col_visible(cols["done"],    False)
    set_col_visible(cols["winter"],  False)
    render_4pass(raw_dir, "blacksmith_stage2", res_x=RES, res_y=RES, samples=20, z_min=12.2, z_max=15.8)

    # --- VARIANT 4: WINTER SNOW CAPS ---
    set_col_visible(cols["stage1"],  True)
    set_col_visible(cols["scaff"],   False)
    set_col_visible(cols["stage2"],  True)
    set_col_visible(cols["rafters"], False)
    set_col_visible(cols["done"],    True)
    set_col_visible(cols["winter"],  True)
    for obj in list(bpy.data.objects):
        if obj.type == 'LIGHT':
            bpy.data.objects.remove(obj, do_unlink=True)
    setup_medieval_lighting(winter=True)
    render_4pass(raw_dir, "blacksmith_winter", res_x=RES, res_y=RES, samples=24, z_min=12.2, z_max=15.8)

    print("BLACKSMITH_4VARIANTS_RENDERED_OK")


if __name__ == "__main__":
    main()
