"""
1-Command M7 Character 3D -> Pixel Art Pilot Baker & Full Harmony Showcase Generator.

Bakes:
  - Female Knight 3D (Front SE 2x2 sheet + Back NE 2x2 sheet, 512x512 drop-in!)
  - Male Knight 3D   (Front SE 2x2 sheet + Back NE 2x2 sheet, 512x512 drop-in!)
  - Animated Walk+Attack Preview GIFs (with 3D Ponytail & 3D Knight Helm!)
  - Review Sheet 1 (`pilot_characters_sheet.png`):
      Old 2D vs New 3D Front & Back 2x2 sheets + Bald vs 3D Hair/Helm Equipped!
  - Review Sheet 2 (`pilot_full_3d_harmony.png`):
      100% 3D->Dot Scene Mockup! New 3D Blacksmith + New 3D Female Knight (w/ 3D Ponytail)
      + New 3D Male Knight (w/ 3D Knight Helm) on a 2:1 isometric meadow!
"""

import json
import os
import shutil
import subprocess
import sys
from PIL import Image, ImageDraw, ImageFont

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
REPO_ROOT  = os.path.abspath(os.path.join(SCRIPT_DIR, "..", ".."))
RAW_DIR    = os.path.join(SCRIPT_DIR, "_raw")
OUT_DIR    = os.path.join(SCRIPT_DIR, "out")
ARTIFACT_DIR = r"C:\Users\ChanS0o0\.gemini\antigravity\brain\b770746c-57db-49f1-92ff-c0157b13573c"

if SCRIPT_DIR not in sys.path:
    sys.path.insert(0, SCRIPT_DIR)

from pixelize import pixelize_4pass


def find_blender():
    candidates = [
        os.path.join(os.environ.get("LOCALAPPDATA", ""), "Programs", "Blender", "blender-5.3.1-windows-x64", "blender.exe"),
        r"C:\Program Files\Blender Foundation\Blender 5.3\blender.exe",
    ]
    for p in candidates:
        if os.path.isfile(p):
            return p
    found = shutil.which("blender")
    if found:
        return found
    raise FileNotFoundError("blender.exe not found")


def load_font(size=16):
    for fp in (r"C:\Windows\Fonts\malgunbd.ttf", r"C:\Windows\Fonts\segoeui.ttf", r"C:\Windows\Fonts\arial.ttf"):
        if os.path.isfile(fp):
            try:
                return ImageFont.truetype(fp, size)
            except Exception:
                pass
    return ImageFont.load_default()


def draw_checker_bg(w, h, tile=16, c1=(42, 54, 48, 255), c2=(36, 48, 42, 255)):
    img = Image.new("RGBA", (w, h), c1)
    draw = ImageDraw.Draw(img)
    for y in range(0, h, tile):
        for x in range(0, w, tile):
            if ((x // tile) + (y // tile)) % 2 == 1:
                draw.rectangle([x, y, x + tile - 1, y + tile - 1], fill=c2)
    return img


def assemble_2x2_sheet(char_name, dir_name):
    """Assemble 4 logical 64x64 pixel frames into a crisp 512x512 (4x nearest) 2x2 sprite sheet."""
    sheet_1x = Image.new("RGBA", (128, 128), (0, 0, 0, 0))
    for f_idx in range(4):
        prefix = f"{char_name}_{dir_name}_f{f_idx}"
        f1x_path = os.path.join(OUT_DIR, f"{prefix}_1x.png")
        img_1x = pixelize_4pass(
            RAW_DIR, prefix,
            out_1x_path=f1x_path,
            out_upscaled_path=None,
            upscale=4, is_hair=True, crop_tight=False
        )
        col = f_idx % 2
        row = f_idx // 2
        sheet_1x.alpha_composite(img_1x, (col * 64, row * 64))

    sheet_4x = sheet_1x.resize((512, 512), Image.NEAREST)
    out_1x = os.path.join(OUT_DIR, f"{char_name}_{dir_name}_1x.png")
    out_4x = os.path.join(OUT_DIR, f"{char_name}_{dir_name}.png")
    sheet_1x.save(out_1x)
    sheet_4x.save(out_4x)
    return sheet_4x


def composite_hair_on_3d_cell(cell_256, hair_img, anc, is_back=False, flip_x=False, is_male=False):
    """Composite a 3D-baked hair/helmet onto a 256x256 character cell using Blender's exact projected Head anchor!"""
    canvas = cell_256.transpose(Image.FLIP_LEFT_RIGHT) if flip_x else cell_256.copy()
    W = canvas.width

    hcx_n  = (1.0 - anc["head_cx"]) if flip_x else anc["head_cx"]
    htop_n = anc["head_top"]

    # Exact calibrated scale matching the tighter 1.80 ortho chibi head!
    head_w = (0.214 if is_male else 0.222) * W
    hh = head_w * (1.42 if is_back else 1.38)
    hw = hh * (hair_img.width / max(1.0, float(hair_img.height)))
    hcx  = hcx_n * W
    htop = htop_n * W

    if is_back:
        dx = (hcx - hw * 0.43) if flip_x else (hcx - hw * 0.57)
        dy = htop - hh * 0.12
    else:
        dx = (hcx - hw * 0.37) if flip_x else (hcx - hw * 0.63)
        dy = htop - hh * 0.17

    h_im = hair_img.transpose(Image.FLIP_LEFT_RIGHT) if flip_x else hair_img
    h_res = h_im.resize((max(1, int(round(hw))), max(1, int(round(hh)))), Image.NEAREST)
    canvas.alpha_composite(h_res, (int(round(dx)), int(round(dy))))
    return canvas


def build_character_review_sheet(anchors):
    # Layout: 2 rows (Female Knight, Male Knight) x 4 panels:
    #   Col 0: NEW 3D Front (SE) 2x2 Sheet (Bald Modular)
    #   Col 1: NEW 3D Back  (NE) 2x2 Sheet (Bald Modular — 100% same armor & color!)
    #   Col 2: NEW 3D Front (SE) Equipped w/ 3D Hair/Helm (4 frames!)
    #   Col 3: NEW 3D Back  (NE) Equipped w/ 3D Hair/Helm (4 frames!)
    panel_sz = 360
    pad = 16
    hdr = 48
    cols, rows = 4, 2
    W = pad + cols * (panel_sz + pad)
    H = hdr + pad + rows * (panel_sz + 32 + pad)

    canvas = Image.new("RGBA", (W, H), (20, 23, 29, 255))
    draw = ImageDraw.Draw(canvas)
    f_title = load_font(22)
    f_lbl   = load_font(15)

    draw.text((pad, 10),
              "M7 Pilot: Articulated 3D -> Pixel Art Characters (Front SE & Back NE, 4-Frame Walk/Attack + 3D Hair/Helm)",
              fill=(238, 214, 152, 255), font=f_title)

    hair_pf = Image.open(os.path.join(OUT_DIR, "hair_ponytail_front.png")).convert("RGBA")
    hair_pb = Image.open(os.path.join(OUT_DIR, "hair_ponytail_back.png")).convert("RGBA")
    helm_kf = Image.open(os.path.join(OUT_DIR, "helm_knight_front.png")).convert("RGBA")
    helm_kb = Image.open(os.path.join(OUT_DIR, "helm_knight_back.png")).convert("RGBA")

    configs = [
        ("female_knight_3d", False, "Female Knight", hair_pf, hair_pb, "3D Ponytail"),
        ("male_knight_3d",   True,  "Male Knight",   helm_kf, helm_kb, "3D Knight Helm"),
    ]

    for r, (cname, is_male, pretty, hf, hb, hlabel) in enumerate(configs):
        sh_f = Image.open(os.path.join(OUT_DIR, f"{cname}_front.png")).convert("RGBA")
        sh_b = Image.open(os.path.join(OUT_DIR, f"{cname}_back.png")).convert("RGBA")

        # Build equipped 2x2 sheets!
        eq_f = Image.new("RGBA", (512, 512), (0, 0, 0, 0))
        eq_b = Image.new("RGBA", (512, 512), (0, 0, 0, 0))
        for f_idx in range(4):
            cx = (f_idx % 2) * 256
            cy = (f_idx // 2) * 256
            cf = sh_f.crop((cx, cy, cx + 256, cy + 256))
            cb = sh_b.crop((cx, cy, cx + 256, cy + 256))
            eq_f.alpha_composite(composite_hair_on_3d_cell(cf, hf, anchors[cname]["front"][f_idx], False, False, is_male), (cx, cy))
            eq_b.alpha_composite(composite_hair_on_3d_cell(cb, hb, anchors[cname]["back"][f_idx],  True,  False, is_male), (cx, cy))

        # Also save equipped animated GIFs (Walk cycle + Attack) in tools/art3d/out/!
        gif_frames = []
        seq = [0, 1, 0, 2, 0, 3]
        for fi in seq:
            cx, cy = (fi % 2) * 256, (fi // 2) * 256
            bg_g = draw_checker_bg(256, 256, tile=16, c1=(52, 74, 52, 255), c2=(46, 66, 46, 255))
            bg_g.alpha_composite(eq_f.crop((cx, cy, cx + 256, cy + 256)))
            gif_frames.append(bg_g.convert("P", palette=Image.ADAPTIVE))
        gif_frames[0].save(
            os.path.join(OUT_DIR, f"{cname}_anim.gif"),
            save_all=True, append_images=gif_frames[1:], duration=240, loop=0
        )

        panels = [
            (f"{pretty} — 3D Front SE (Modular Bald)", sh_f),
            (f"{pretty} — 3D Back NE (Same Mesh 90°)", sh_b),
            (f"{pretty} — Front + {hlabel}", eq_f),
            (f"{pretty} — Back + {hlabel}", eq_b),
        ]

        for c, (lbl, im) in enumerate(panels):
            x0 = pad + c * (panel_sz + pad)
            y0 = hdr + pad + r * (panel_sz + 32 + pad)
            bg = draw_checker_bg(panel_sz, panel_sz, tile=18, c1=(46, 62, 52, 255), c2=(40, 54, 46, 255))
            # Subtle 2x2 grid divider lines
            dg = ImageDraw.Draw(bg)
            dg.line([(panel_sz // 2, 0), (panel_sz // 2, panel_sz)], fill=(75, 92, 82, 180), width=1)
            dg.line([(0, panel_sz // 2), (panel_sz, panel_sz // 2)], fill=(75, 92, 82, 180), width=1)

            im_r = im.resize((panel_sz, panel_sz), Image.NEAREST)
            bg.alpha_composite(im_r)
            canvas.alpha_composite(bg, (x0, y0))
            draw.rectangle([x0, y0, x0 + panel_sz - 1, y0 + panel_sz - 1], outline=(108, 188, 134, 255), width=2)
            draw.text((x0 + 4, y0 + panel_sz + 6), lbl, fill=(232, 236, 242, 255), font=f_lbl)

    out_path = os.path.join(OUT_DIR, "pilot_characters_sheet.png")
    canvas.save(out_path)
    shutil.copy2(out_path, os.path.join(ARTIFACT_DIR, "pilot_characters_sheet.png"))
    print("SAVED_SHEET:", out_path)


def build_full_3d_harmony_scene(anchors):
    """
    Show a 100% unified 3D->Dot in-game mockup scene!
    New 3D Blacksmith + New 3D Female Knight (SE + NE) + New 3D Male Knight (SW + Attack)
    standing on a clean 2:1 isometric meadow with cobble road — proving total visual harmony!
    """
    W, H = 960, 540
    scene = Image.new("RGBA", (W, H), (66, 102, 56, 255))
    draw = ImageDraw.Draw(scene)

    # Draw subtle 2:1 isometric meadow & cobblestone tiles (scaled 3x of game TILE_WIDTH=84 -> 252x126!)
    tw, th = 252, 126
    cx0, cy0 = W // 2, 332
    for gy in range(-4, 6):
        for gx in range(-4, 6):
            sx = cx0 + (gx - gy) * (tw // 2)
            sy = cy0 + (gx + gy) * (th // 2)
            pts = [(sx, sy - th // 2), (sx + tw // 2, sy), (sx, sy + th // 2), (sx - tw // 2, sy)]
            is_road = (gy == 1)
            if is_road:
                col = (134, 128, 116, 255) if (gx + gy) % 2 == 0 else (126, 120, 109, 255)
            else:
                col = (78, 116, 64, 255) if (gx + gy) % 2 == 0 else (72, 108, 60, 255)
            draw.polygon(pts, fill=col, outline=(58, 88, 50, 160))

    # Ground contact shadow helper
    def draw_shadow(cx, cy, rx, ry):
        ov = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        od = ImageDraw.Draw(ov)
        od.ellipse([cx - rx, cy - ry, cx + rx, cy + ry], fill=(12, 18, 14, 110))
        scene.alpha_composite(ov)

    # Place 3D Blacksmith on tile (0, 0) at exact in-game drawWidth = 1.36 * tw = 342px!
    bs = Image.open(os.path.join(OUT_DIR, "blacksmith_done.png")).convert("RGBA")
    bs_w = int(round(tw * 1.40))
    bs_h = int(round(bs_w * (bs.height / bs.width)))
    bs_r = bs.resize((bs_w, bs_h), Image.NEAREST)
    draw_shadow(cx0, cy0 + 8, 126, 62)
    scene.alpha_composite(bs_r, (cx0 - bs_w // 2, cy0 + th // 2 + 6 - bs_h))

    # Load 3D characters + 3D hair/helm
    fk_f = Image.open(os.path.join(OUT_DIR, "female_knight_3d_front.png")).convert("RGBA")
    fk_b = Image.open(os.path.join(OUT_DIR, "female_knight_3d_back.png")).convert("RGBA")
    mk_f = Image.open(os.path.join(OUT_DIR, "male_knight_3d_front.png")).convert("RGBA")
    mk_b = Image.open(os.path.join(OUT_DIR, "male_knight_3d_back.png")).convert("RGBA")
    hp_f = Image.open(os.path.join(OUT_DIR, "hair_ponytail_front.png")).convert("RGBA")
    hp_b = Image.open(os.path.join(OUT_DIR, "hair_ponytail_back.png")).convert("RGBA")
    hk_f = Image.open(os.path.join(OUT_DIR, "helm_knight_front.png")).convert("RGBA")
    hk_b = Image.open(os.path.join(OUT_DIR, "helm_knight_back.png")).convert("RGBA")

    # Exact in-game character cell size at 3x zoom: cellDraw = (36/0.77)*3 = 140px!
    cell_sz = 144

    def place_char(sheet, hair, anc, f_idx, is_back, flip_x, is_male, foot_x, foot_y):
        cx, cy = (f_idx % 2) * 256, (f_idx // 2) * 256
        cell = sheet.crop((cx, cy, cx + 256, cy + 256))
        eq = composite_hair_on_3d_cell(cell, hair, anc, is_back, flip_x, is_male)
        eq_r = eq.resize((cell_sz, cell_sz), Image.NEAREST)
        draw_shadow(foot_x, foot_y + 2, 26, 11)
        y0 = int(round(foot_y - anc["foot_y"] * cell_sz))
        scene.alpha_composite(eq_r, (foot_x - cell_sz // 2, y0))

    # 1. Female Knight (SE Idle, w/ 3D Ponytail) standing by the blacksmith doorstep!
    place_char(fk_f, hp_f, anchors["female_knight_3d"]["front"][0], 0, False, False, False, cx0 - 155, cy0 + 96)
    # 2. Male Knight (SW Walk A, w/ 3D Knight Helm) walking along the cobble road toward the forge!
    place_char(mk_f, hk_f, anchors["male_knight_3d"]["front"][1],   1, False, True,  True,  cx0 + 175, cy0 + 128)
    # 3. Female Knight (NE Walk B, w/ 3D Ponytail Back) heading toward the forge porch!
    place_char(fk_b, hp_b, anchors["female_knight_3d"]["back"][2],  2, True,  False, False, cx0 - 38,  cy0 + 178)
    # 4. Male Knight (SE Attack Lunge, w/ 3D Knight Helm) testing his newly forged blade!
    place_char(mk_f, hk_f, anchors["male_knight_3d"]["front"][3],   3, False, False, True,  cx0 + 300, cy0 + 82)

    # Subtle header pill
    ov = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    od = ImageDraw.Draw(ov)
    od.rectangle([0, 0, W, 40], fill=(18, 22, 28, 215))
    scene.alpha_composite(ov)
    draw.text((16, 9),
              "100% Unified 3D -> Pixel Art In-Game Scale & Style Harmony (Blacksmith + Male/Female Knights + 4-Dir Hair/Helm)",
              fill=(238, 214, 152, 255), font=load_font(16))

    out_path = os.path.join(OUT_DIR, "pilot_full_3d_harmony.png")
    scene.save(out_path)
    shutil.copy2(out_path, os.path.join(ARTIFACT_DIR, "pilot_full_3d_harmony.png"))
    print("SAVED_HARMONY:", out_path)


def main():
    os.makedirs(RAW_DIR, exist_ok=True)
    os.makedirs(OUT_DIR, exist_ok=True)

    blender_exe = find_blender()
    print("[ART3D] Running Blender character baker...")
    script_path = os.path.join(SCRIPT_DIR, "build_character_samples.py")
    res = subprocess.run(
        [blender_exe, "--background", "--factory-startup", "--python", script_path],
        capture_output=True, text=True, encoding="utf-8", errors="replace"
    )
    if res.returncode != 0:
        print(res.stdout[-2500:])
        print(res.stderr[-2500:])
        raise RuntimeError(f"Blender failed (rc={res.returncode})")
    for line in res.stdout.splitlines():
        if any(k in line for k in ("SAVED_", "CHAR_RENDERED_OK", "Error", "Traceback")):
            print("  ", line)

    with open(os.path.join(RAW_DIR, "character_anchors.json"), "r", encoding="utf-8") as f:
        anchors = json.load(f)

    print("[ART3D] Pixelizing & assembling 2x2 sprite sheets...")
    for cname in ("female_knight_3d", "male_knight_3d"):
        for dname in ("front", "back"):
            assemble_2x2_sheet(cname, dname)

    build_character_review_sheet(anchors)
    build_full_3d_harmony_scene(anchors)
    print("[ART3D] CHARACTER PILOT BAKE COMPLETE!")


if __name__ == "__main__":
    main()
