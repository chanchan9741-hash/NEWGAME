"""
Pixel-Art Post-Processor (Dead Cells / Factorio / AoE II style) for NEWGAME M7.

Takes the 4 crisp logical-resolution passes from Blender:
  - beauty.png : Lit Cycles pass
  - albedo.png : Unlit flat material colors
  - mask.png   : R=emissive, G=specular_boost, B=mat_tag
  - normal.png : World normal [0, 1]
  - depth.png  : Linear camera depth [0, 1]

Produces authentic handcrafted medieval pixel art:
  1. Material-aware 4-band cel shading with 3x3 cluster cleanup (kills 3D speckle!)
     and warm-highlight / cool-shadow hue shift
  2. Selective 1px inner crease lines (colored darker/cooler, NEVER harsh muddy black)
  3. Crisp 1px outer silhouette outline (#1c1924 matching NEWGAME characters)
  4. Optional crop/anchor alignment & clean 4x Nearest-Neighbor upscale for Raylib
"""

import os
import numpy as np
from PIL import Image, ImageDraw


OUTLINE_RGB = np.array([28, 25, 36], dtype=np.float32)  # #1c1924 dark slate outline


def _load_rgba(path):
    return np.asarray(Image.open(path).convert("RGBA"), dtype=np.float32)


def _despeckle_bands(band, alpha, mat_tag):
    """
    Remove isolated 1px cel-band speckles inside the same material region
    (replaces a pixel's band with the median of its same-material 4-neighbors
    when at least 3 of 4 neighbors agree on a different band).
    """
    H, W = band.shape
    out = band.copy()
    p_b = np.pad(band, 1, mode='edge')
    p_a = np.pad(alpha, 1, mode='constant', constant_values=False)
    p_m = np.pad(mat_tag, 1, mode='edge')

    n_up = p_b[:-2, 1:-1]
    n_dn = p_b[2:,  1:-1]
    n_lf = p_b[1:-1, :-2]
    n_rt = p_b[1:-1, 2:]

    same_up = p_a[:-2, 1:-1] & (p_m[:-2, 1:-1] == mat_tag)
    same_dn = p_a[2:,  1:-1] & (p_m[2:,  1:-1] == mat_tag)
    same_lf = p_a[1:-1, :-2] & (p_m[1:-1, :-2] == mat_tag)
    same_rt = p_a[1:-1, 2:]  & (p_m[1:-1, 2:]  == mat_tag)

    for cand in range(5):
        votes = (
            (same_up & (n_up == cand)).astype(np.int32) +
            (same_dn & (n_dn == cand)).astype(np.int32) +
            (same_lf & (n_lf == cand)).astype(np.int32) +
            (same_rt & (n_rt == cand)).astype(np.int32)
        )
        out = np.where(alpha & (votes >= 3), cand, out)
    return out


def pixelize_4pass(raw_dir, prefix, out_1x_path, out_upscaled_path=None,
                   upscale=4, is_hair=False, crop_tight=False, pad_px=2):
    beauty = _load_rgba(os.path.join(raw_dir, f"{prefix}_beauty.png"))
    albedo = _load_rgba(os.path.join(raw_dir, f"{prefix}_albedo.png"))
    mask   = _load_rgba(os.path.join(raw_dir, f"{prefix}_mask.png"))
    normal = _load_rgba(os.path.join(raw_dir, f"{prefix}_normal.png"))
    depth  = _load_rgba(os.path.join(raw_dir, f"{prefix}_depth.png"))

    H, W, _ = beauty.shape
    alpha = beauty[:, :, 3] > 128.0

    b_rgb = beauty[:, :, :3] / 255.0
    a_rgb = albedo[:, :, :3] / 255.0
    is_emissive = (mask[:, :, 0] > 128.0) & alpha
    spec_boost  = (mask[:, :, 1] > 128.0) & alpha
    mat_tag     = np.round(mask[:, :, 2] / 255.0 * 25.0).astype(np.int32)

    # 1. Pure lighting intensity ratio (decouples shading from base material color!)
    lum_w = np.array([0.299, 0.587, 0.114], dtype=np.float32)
    b_lum = np.sum(b_rgb * lum_w, axis=2)
    a_lum = np.maximum(0.06, np.sum(a_rgb * lum_w, axis=2))
    shade = b_lum / a_lum

    # Quantize shading into crisp cel bands with warm-highlight / cool-shadow hue shift
    out_rgb = np.zeros((H, W, 3), dtype=np.float32)

    if is_hair:
        # Clean 4-band + specular glint tailored for chibi hair & steel helmets
        band = np.zeros((H, W), dtype=np.int32)
        band = np.where(shade >= 0.44, 1, band)
        band = np.where(shade >= 0.74, 2, band)
        band = np.where(shade >= 1.05, 3, band)
        band = np.where((shade >= 1.26) & spec_boost, 4, band)
        band = _despeckle_bands(band, alpha & (~is_emissive), mat_tag)
        band = _despeckle_bands(band, alpha & (~is_emissive), mat_tag)

        mults = [
            np.array([0.52, 0.48, 0.58], dtype=np.float32),  # 0: deep shadow
            np.array([0.74, 0.71, 0.79], dtype=np.float32),  # 1: shadow
            np.array([1.00, 0.99, 0.98], dtype=np.float32),  # 2: base midtone
            np.array([1.22, 1.18, 1.09], dtype=np.float32),  # 3: warm highlight
            np.array([1.46, 1.42, 1.34], dtype=np.float32),  # 4: specular pop
        ]
        adds = [
            np.array([-0.02, -0.02,  0.02], dtype=np.float32),
            np.array([-0.01, -0.01,  0.01], dtype=np.float32),
            np.array([ 0.00,  0.00,  0.00], dtype=np.float32),
            np.array([ 0.03,  0.02, -0.01], dtype=np.float32),
            np.array([ 0.11,  0.10,  0.07], dtype=np.float32),
        ]
    else:
        # 4-band medieval architecture cel shading
        band = np.zeros((H, W), dtype=np.int32)
        band = np.where(shade >= 0.40, 1, band)
        band = np.where(shade >= 0.72, 2, band)
        band = np.where(shade >= 1.02, 3, band)
        band = np.where((shade >= 1.24) & spec_boost, 4, band)
        band = _despeckle_bands(band, alpha & (~is_emissive), mat_tag)

        mults = [
            np.array([0.52, 0.51, 0.62], dtype=np.float32),  # 0: deep shadow (cool indigo tint)
            np.array([0.76, 0.76, 0.83], dtype=np.float32),  # 1: shadow
            np.array([1.00, 0.99, 0.97], dtype=np.float32),  # 2: midtone
            np.array([1.18, 1.14, 1.05], dtype=np.float32),  # 3: warm sunlit highlight
            np.array([1.36, 1.30, 1.18], dtype=np.float32),  # 4: metal/snow bright glint
        ]
        adds = [
            np.array([-0.01, -0.01,  0.02], dtype=np.float32),
            np.array([ 0.00,  0.00,  0.01], dtype=np.float32),
            np.array([ 0.00,  0.00,  0.00], dtype=np.float32),
            np.array([ 0.03,  0.02, -0.01], dtype=np.float32),
            np.array([ 0.08,  0.06,  0.02], dtype=np.float32),
        ]

    for b_idx in range(len(mults)):
        m = (band == b_idx) & alpha & (~is_emissive)
        out_rgb[m] = np.clip(a_rgb[m] * mults[b_idx] + adds[b_idx], 0.0, 1.0)

    # Emissive pixels (forge embers, flames, glowing window, lantern) stay luminous & vibrant!
    out_rgb[is_emissive] = np.clip(b_rgb[is_emissive], 0.0, 1.0)

    # 2. Selective 1px Internal Crease Lines (normal jump + depth occlusion + material border)
    n_vec = (normal[:, :, :3] / 255.0) * 2.0 - 1.0
    n_len = np.maximum(1e-5, np.linalg.norm(n_vec, axis=2, keepdims=True))
    n_vec = n_vec / n_len
    z_val = depth[:, :, 0] / 255.0

    crease_strong = np.zeros((H, W), dtype=bool)
    crease_soft   = np.zeros((H, W), dtype=bool)
    highlight_rim = np.zeros((H, W), dtype=bool)

    z_thresh = 0.028 if is_hair else 0.022
    n_dot_strong = 0.25 if is_hair else 0.35
    n_dot_soft   = 0.55 if is_hair else 0.74

    for dy, dx in ((0, 1), (1, 0)):
        a_here = alpha[:H - dy, :W - dx]
        a_nb   = alpha[dy:, dx:]
        both   = a_here & a_nb

        dz = z_val[dy:, dx:] - z_val[:H - dy, :W - dx]
        ndot = np.sum(n_vec[:H - dy, :W - dx] * n_vec[dy:, dx:], axis=2)
        m_diff = (mat_tag[:H - dy, :W - dx] != mat_tag[dy:, dx:])
        em_pair = is_emissive[:H - dy, :W - dx] | is_emissive[dy:, dx:]

        # Occlusion boundary -> draw strong dark crease cleanly on the overlapping front edge
        occ_here = both & (dz > z_thresh) & (~em_pair)
        occ_nb   = both & (dz < -z_thresh) & (~em_pair)
        crease_strong[:H - dy, :W - dx] |= occ_here
        crease_strong[dy:, dx:]         |= occ_nb

        lum_here = np.sum(out_rgb[:H - dy, :W - dx] * lum_w, axis=2)
        lum_nb   = np.sum(out_rgb[dy:, dx:] * lum_w, axis=2)

        # Material boundary -> draw subtle separator on the darker pixel so gold rivets/trim stay pure!
        mat_edge = both & m_diff & (~em_pair)
        crease_soft[:H - dy, :W - dx] |= mat_edge & (lum_here <= lum_nb)
        crease_soft[dy:, dx:]         |= mat_edge & (lum_nb < lum_here)

        # Sharp geometric corners (skipped on smooth hair spheres to prevent noisy pixel dots!)
        if not is_hair:
            sharp_corner = both & (ndot < n_dot_strong) & (~em_pair) & (~occ_here) & (~occ_nb)
            is_ridge_hi = sharp_corner & (n_vec[:H - dy, :W - dx, 2] > 0.45) & (n_vec[dy:, dx:, 2] < 0.35)
            highlight_rim[:H - dy, :W - dx] |= is_ridge_hi
            crease_soft[dy:, dx:] |= (sharp_corner & (~is_ridge_hi))

            facet = both & (ndot < n_dot_soft) & (ndot >= n_dot_strong) & (~em_pair)
            crease_soft[dy:, dx:] |= facet & (lum_nb <= lum_here)

    # Apply subtle sunlit edge highlight first
    hl = highlight_rim & (~crease_strong) & (~is_emissive)
    out_rgb[hl] = np.clip(out_rgb[hl] * np.array([1.14, 1.12, 1.05], dtype=np.float32) + 0.03, 0.0, 1.0)

    # Apply colored internal creases (cool-darkened local hue, never muddy!)
    cs = crease_soft & (~crease_strong) & alpha & (~is_emissive)
    soft_mult = np.array([0.66, 0.64, 0.72], dtype=np.float32) if is_hair else np.array([0.64, 0.62, 0.70], dtype=np.float32)
    out_rgb[cs] = np.clip(out_rgb[cs] * soft_mult, 0.0, 1.0)

    cstr = crease_strong & alpha & (~is_emissive)
    strong_mult = np.array([0.44, 0.41, 0.50], dtype=np.float32) if is_hair else np.array([0.38, 0.36, 0.46], dtype=np.float32)
    out_rgb[cstr] = np.clip(out_rgb[cstr] * strong_mult, 0.0, 1.0)

    # 3. Crisp 1px Outer Silhouette Outline (4-connected dilation around opaque silhouette)
    pad_a = np.pad(alpha, 1, mode='constant', constant_values=False)
    dilated = (
        pad_a[:-2, 1:-1] |  # up
        pad_a[2:,  1:-1] |  # down
        pad_a[1:-1, :-2] |  # left
        pad_a[1:-1, 2:]     # right
    )
    outer_rim = dilated & (~alpha)

    final_rgba = np.zeros((H, W, 4), dtype=np.uint8)
    final_rgba[alpha, :3] = np.clip(np.round(out_rgb[alpha] * 255.0), 0, 255).astype(np.uint8)
    final_rgba[alpha, 3]  = 255
    final_rgba[outer_rim, :3] = OUTLINE_RGB.astype(np.uint8)
    final_rgba[outer_rim, 3]  = 255

    img_1x = Image.fromarray(final_rgba, mode="RGBA")

    if crop_tight:
        bbox = img_1x.getbbox()
        if bbox is not None:
            x0, y0, x1, y1 = bbox
            x0 = max(0, x0 - pad_px)
            y0 = max(0, y0 - pad_px)
            x1 = min(W, x1 + pad_px)
            y1 = min(H, y1 + pad_px)
            img_1x = img_1x.crop((x0, y0, x1, y1))

    os.makedirs(os.path.dirname(os.path.abspath(out_1x_path)), exist_ok=True)
    img_1x.save(out_1x_path)

    if out_upscaled_path:
        os.makedirs(os.path.dirname(os.path.abspath(out_upscaled_path)), exist_ok=True)
        up = img_1x.resize((img_1x.width * upscale, img_1x.height * upscale), Image.NEAREST)
        up.save(out_upscaled_path)

    return img_1x


def draw_iso_parallel_guide(img_rgba, step_px=48, line_color=(255, 48, 48, 175)):
    """Overlay exact mathematical 2:1 isometric red/cyan parallel guide lines (+0.5 / -0.5 slope)."""
    vis = img_rgba.copy().convert("RGBA")
    overlay = Image.new("RGBA", vis.size, (0, 0, 0, 0))
    draw = ImageDraw.Draw(overlay)
    W, H = vis.size
    for offset in range(-H, W + H, step_px):
        draw.line([(0, offset), (W, offset + W // 2)], fill=line_color, width=1)
        draw.line([(0, offset), (W, offset - W // 2)], fill=(56, 210, 255, 130), width=1)
    return Image.alpha_composite(vis, overlay)
