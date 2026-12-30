"""
Shared Blender 5.x utilities for the NEWGAME M7 3D -> Pixel Art pipeline.

Guarantees mathematically exact 2:1 isometric orthographic projection:
- Camera Euler XYZ = (60 deg, 0 deg, 45 deg)
- Ground +X projects to (+2, -1) (SE, bottom-right)
- Ground +Y projects to (+2, +1) (NE, top-right)
- Vertical +Z projects straight up (0, +1)
- Zero perspective distortion -> foundation, beams, eaves, ridge are 0.00px parallel.
"""

import math
import os
import bpy
from mathutils import Vector, Euler


def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = 'CYCLES'
    scene.cycles.device = 'CPU'
    scene.cycles.use_denoising = False
    scene.cycles.use_adaptive_sampling = False
    scene.cycles.pixel_filter_type = 'BOX'
    scene.cycles.filter_width = 0.01  # Razor-sharp pixel boundaries, zero AA blur
    scene.cycles.max_bounces = 3
    scene.cycles.diffuse_bounces = 2
    scene.cycles.glossy_bounces = 1
    scene.cycles.transmission_bounces = 0
    scene.cycles.volume_bounces = 0
    scene.cycles.transparent_max_bounces = 4

    scene.render.film_transparent = True
    scene.render.image_settings.file_format = 'PNG'
    scene.render.image_settings.color_mode = 'RGBA'
    scene.render.image_settings.color_depth = '8'
    scene.render.image_settings.compression = 15

    # Standard view transform keeps punchy medieval pixel-art saturation (no AgX washout)
    scene.view_settings.view_transform = 'Standard'
    scene.view_settings.look = 'None'
    scene.view_settings.exposure = 0.0
    scene.view_settings.gamma = 1.0
    return scene


def setup_iso_camera(target=(0.0, 0.0, 0.55), ortho_scale=1.95, distance=14.0):
    """Create exact 2:1 isometric orthographic camera aimed at `target`."""
    cam_data = bpy.data.cameras.new("IsoCam")
    cam_data.type = 'ORTHO'
    cam_data.ortho_scale = ortho_scale
    cam_data.clip_start = 0.1
    cam_data.clip_end = 100.0

    cam_obj = bpy.data.objects.new("IsoCam", cam_data)
    bpy.context.scene.collection.objects.link(cam_obj)

    rot = Euler((math.radians(60.0), 0.0, math.radians(45.0)), 'XYZ')
    cam_obj.rotation_euler = rot
    # Forward direction (-Z_local) for (60, 0, 45) is (-0.6123724, +0.6123724, -0.5)
    fwd = rot.to_matrix() @ Vector((0.0, 0.0, -1.0))
    t = Vector(target)
    cam_obj.location = t - fwd * distance
    bpy.context.scene.camera = cam_obj
    return cam_obj


def setup_medieval_lighting(winter=False):
    """
    Fixed studio lighting matching NEWGAME's existing character sprites:
    - Warm sunlight from upper-left-front (screen top-left)
    - Cool sky-slate world fill so shadow planes naturally turn cool-blue/indigo
    - Subtle warm/cool back rim light to separate silhouettes cleanly
    """
    scene = bpy.context.scene

    # World ambient fill
    world = bpy.data.worlds.new("IsoWorld")
    scene.world = world
    world.use_nodes = True
    bg = world.node_tree.nodes.get("Background")
    if winter:
        bg.inputs["Color"].default_value = (0.48, 0.58, 0.78, 1.0)
        bg.inputs["Strength"].default_value = 0.72
    else:
        bg.inputs["Color"].default_value = (0.36, 0.44, 0.64, 1.0)
        bg.inputs["Strength"].default_value = 0.62

    def add_sun(name, rot_deg, energy, color, angle_deg=4.0):
        ldata = bpy.data.lights.new(name, type='SUN')
        ldata.energy = energy
        ldata.color = color
        ldata.angle = math.radians(angle_deg)
        lobj = bpy.data.objects.new(name, ldata)
        lobj.rotation_euler = tuple(math.radians(a) for a in rot_deg)
        scene.collection.objects.link(lobj)
        return lobj

    # Key sun: coming from screen upper-left-front (-X, -Y, +Z side)
    # Hits the -Y front-left wall & upper roof bright, puts +X porch/right slope in mid-cool shadow
    key_col = (0.98, 0.96, 1.0) if winter else (1.0, 0.92, 0.78)
    add_sun("KeySun", (42.0, -24.0, -18.0), 3.15 if not winter else 2.85, key_col, angle_deg=3.0)

    # Cool fill from opposite right side so right-facing walls keep crisp readable detail
    add_sun("FillSun", (68.0, 12.0, 108.0), 0.75, (0.58, 0.72, 1.0), angle_deg=25.0)

    # Crisp subtle top-back rim light
    add_sun("RimSun", (35.0, 10.0, 160.0), 0.55, (0.82, 0.90, 1.0), angle_deg=12.0)


def srgb_to_linear(c):
    if c <= 0.04045:
        return c / 12.92
    return ((c + 0.055) / 1.055) ** 2.4


def hex_to_linear_rgba(hex_str):
    h = hex_str.lstrip('#')
    r = int(h[0:2], 16) / 255.0
    g = int(h[2:4], 16) / 255.0
    b = int(h[4:6], 16) / 255.0
    return (srgb_to_linear(r), srgb_to_linear(g), srgb_to_linear(b), 1.0)


def make_mat(name, hex_color, roughness=0.72, metallic=0.0, emission_strength=0.0,
             mat_tag=0, specular_boost=False):
    """Create a clean stylized Cycles material and record its exact flat sRGB color for Pass 2."""
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()

    out = nt.nodes.new("ShaderNodeOutputMaterial")
    rgba = hex_to_linear_rgba(hex_color)

    if emission_strength > 0.0:
        em = nt.nodes.new("ShaderNodeEmission")
        em.inputs["Color"].default_value = rgba
        em.inputs["Strength"].default_value = emission_strength
        nt.links.new(em.outputs["Emission"], out.inputs["Surface"])
    else:
        bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
        bsdf.inputs["Base Color"].default_value = rgba
        bsdf.inputs["Roughness"].default_value = roughness
        bsdf.inputs["Metallic"].default_value = metallic
        nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])

    # Store custom metadata used by the 4-pass renderer
    mat["hex_color"] = hex_color
    mat["is_emissive"] = 1 if emission_strength > 0.0 else 0
    mat["mat_tag"] = int(mat_tag)
    mat["specular_boost"] = 1 if specular_boost else 0
    return mat


def _build_normal_override_mat():
    mat = bpy.data.materials.new("__OverrideNormal")
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    vmul = nt.nodes.new("ShaderNodeVectorMath")
    vmul.operation = 'SCALE'
    vmul.inputs["Scale"].default_value = 0.5
    vadd = nt.nodes.new("ShaderNodeVectorMath")
    vadd.operation = 'ADD'
    vadd.inputs[1].default_value = (0.5, 0.5, 0.5)
    em = nt.nodes.new("ShaderNodeEmission")
    em.inputs["Strength"].default_value = 1.0
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(geo.outputs["Normal"], vmul.inputs[0])
    nt.links.new(vmul.outputs["Vector"], vadd.inputs[0])
    nt.links.new(vadd.outputs["Vector"], em.inputs["Color"])
    nt.links.new(em.outputs["Emission"], out.inputs["Surface"])
    return mat


def _build_depth_override_mat(z_min=11.0, z_max=17.0):
    mat = bpy.data.materials.new("__OverrideDepth")
    mat.use_nodes = True
    nt = mat.node_tree
    nt.nodes.clear()
    cam = nt.nodes.new("ShaderNodeCameraData")
    mrange = nt.nodes.new("ShaderNodeMapRange")
    mrange.clamp = True
    mrange.inputs["From Min"].default_value = z_min
    mrange.inputs["From Max"].default_value = z_max
    mrange.inputs["To Min"].default_value = 0.0
    mrange.inputs["To Max"].default_value = 1.0
    comb = nt.nodes.new("ShaderNodeCombineColor")
    em = nt.nodes.new("ShaderNodeEmission")
    em.inputs["Strength"].default_value = 1.0
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    nt.links.new(cam.outputs["View Z Depth"], mrange.inputs["Value"])
    nt.links.new(mrange.outputs["Result"], comb.inputs["Red"])
    nt.links.new(mrange.outputs["Result"], comb.inputs["Green"])
    nt.links.new(mrange.outputs["Result"], comb.inputs["Blue"])
    nt.links.new(comb.outputs["Color"], em.inputs["Color"])
    nt.links.new(em.outputs["Emission"], out.inputs["Surface"])
    return mat


def render_4pass(out_dir, prefix, res_x=128, res_y=128, samples=24, z_min=11.5, z_max=16.5):
    """
    Render 4 exact-aligned logical-resolution passes:
      1. beauty.png : Lit scene with shadows, warm/cool lighting & emissions
      2. albedo.png : Flat unlit base color per material (for exact cel quantization)
      3. normal.png : World normal encoded in [0, 1] RGB (Raw color space)
      4. depth.png  : Linear camera Z depth in [0, 1] (Raw color space)
    """
    os.makedirs(out_dir, exist_ok=True)
    scene = bpy.context.scene
    vl = bpy.context.view_layer

    scene.render.resolution_x = res_x
    scene.render.resolution_y = res_y
    scene.render.resolution_percentage = 100

    # --- PASS 1: BEAUTY ---
    vl.material_override = None
    scene.view_settings.view_transform = 'Standard'
    scene.cycles.samples = samples
    beauty_path = os.path.join(out_dir, f"{prefix}_beauty.png")
    scene.render.filepath = beauty_path
    bpy.ops.render.render(write_still=True)

    # --- PASS 2: FLAT ALBEDO (+ emissive flag encoded via separate flat swap) ---
    # Temporarily rewire each scene material to pure Emission(base_color)
    saved_links = []
    temp_nodes = []
    for mat in bpy.data.materials:
        if mat.name.startswith("__Override") or not mat.use_nodes:
            continue
        if "hex_color" not in mat:
            continue
        nt = mat.node_tree
        out_node = None
        for n in nt.nodes:
            if n.type == 'OUTPUT_MATERIAL':
                out_node = n
                break
        if out_node is None:
            continue
        orig_from = None
        if out_node.inputs["Surface"].is_linked:
            orig_from = out_node.inputs["Surface"].links[0].from_socket
            nt.links.remove(out_node.inputs["Surface"].links[0])
        em = nt.nodes.new("ShaderNodeEmission")
        em.inputs["Color"].default_value = hex_to_linear_rgba(mat["hex_color"])
        # Encode emissive flag cleanly: non-emissive strength 1.0, emissive strength 1.0
        em.inputs["Strength"].default_value = 1.0
        nt.links.new(em.outputs["Emission"], out_node.inputs["Surface"])
        saved_links.append((nt, out_node, orig_from, em))

    scene.cycles.samples = 1
    albedo_path = os.path.join(out_dir, f"{prefix}_albedo.png")
    scene.render.filepath = albedo_path
    bpy.ops.render.render(write_still=True)

    # Pass 2b: Emissive + Specular Mask (R = is_emissive, G = specular_boost, B = mat_tag/255)
    for (nt, out_node, orig_from, em) in saved_links:
        mat = None
        for m in bpy.data.materials:
            if m.use_nodes and m.node_tree == nt:
                mat = m
                break
        if mat is not None:
            r = 1.0 if mat.get("is_emissive", 0) else 0.0
            g = 1.0 if mat.get("specular_boost", 0) else 0.0
            b = min(1.0, float(mat.get("mat_tag", 0)) / 25.0)
            em.inputs["Color"].default_value = (r, g, b, 1.0)
    scene.view_settings.view_transform = 'Raw'
    mask_path = os.path.join(out_dir, f"{prefix}_mask.png")
    scene.render.filepath = mask_path
    bpy.ops.render.render(write_still=True)

    # Restore original material links
    for (nt, out_node, orig_from, em) in saved_links:
        if out_node.inputs["Surface"].is_linked:
            nt.links.remove(out_node.inputs["Surface"].links[0])
        if orig_from is not None:
            nt.links.new(orig_from, out_node.inputs["Surface"])
        nt.nodes.remove(em)

    # --- PASS 3: WORLD NORMAL ---
    norm_mat = _build_normal_override_mat()
    vl.material_override = norm_mat
    scene.view_settings.view_transform = 'Raw'
    scene.cycles.samples = 1
    normal_path = os.path.join(out_dir, f"{prefix}_normal.png")
    scene.render.filepath = normal_path
    bpy.ops.render.render(write_still=True)

    # --- PASS 4: LINEAR CAMERA DEPTH ---
    depth_mat = _build_depth_override_mat(z_min=z_min, z_max=z_max)
    vl.material_override = depth_mat
    depth_path = os.path.join(out_dir, f"{prefix}_depth.png")
    scene.render.filepath = depth_path
    bpy.ops.render.render(write_still=True)

    # Cleanup overrides
    vl.material_override = None
    scene.view_settings.view_transform = 'Standard'
    bpy.data.materials.remove(norm_mat)
    bpy.data.materials.remove(depth_mat)

    return {
        "beauty": beauty_path,
        "albedo": albedo_path,
        "mask": mask_path,
        "normal": normal_path,
        "depth": depth_path,
    }


def make_collection(name, parent=None):
    col = bpy.data.collections.new(name)
    if parent is None:
        bpy.context.scene.collection.children.link(col)
    else:
        parent.children.link(col)
    return col


def link_to(obj, col):
    for c in list(obj.users_collection):
        c.objects.unlink(obj)
    col.objects.link(obj)
    return obj


def add_box(name, loc, size, mat, col, rot_deg=(0.0, 0.0, 0.0), bevel=0.0):
    """Create a box of exact world dimensions `size=(sx, sy, sz)` centered at `loc`."""
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=loc)
    obj = bpy.context.active_object
    obj.name = name
    obj.scale = (size[0], size[1], size[2])
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    obj.rotation_euler = tuple(math.radians(a) for a in rot_deg)
    if bevel > 0.0:
        mod = obj.modifiers.new("Bevel", 'BEVEL')
        mod.width = bevel
        mod.segments = 2
        mod.limit_method = 'ANGLE'
    if mat is not None:
        obj.data.materials.append(mat)
    return link_to(obj, col)


def add_cylinder(name, loc, radius, depth, mat, col, vertices=12, rot_deg=(0.0, 0.0, 0.0), bevel=0.0):
    bpy.ops.mesh.primitive_cylinder_add(vertices=vertices, radius=radius, depth=depth, location=loc)
    obj = bpy.context.active_object
    obj.name = name
    obj.rotation_euler = tuple(math.radians(a) for a in rot_deg)
    if bevel > 0.0:
        mod = obj.modifiers.new("Bevel", 'BEVEL')
        mod.width = bevel
        mod.segments = 1
    if mat is not None:
        obj.data.materials.append(mat)
    return link_to(obj, col)
