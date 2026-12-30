"""
1-Command M7-1 Pilot Baker & Visual Review Sheet Generator.

Usage:
  python tools/art3d/bake_pilot.py
"""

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

from pixelize import pixelize_4pass, draw_iso_parallel_guide


def find_blender():
    candidates = [
        os.path.join(os.environ.get("LOCALAPPDATA", ""), "Programs", "Blender", "blender-5.3.1-windows-x64", "blender.exe"),
        r"C:\Program Files\Blender Foundation\Blender 5.3\blender.exe",
        r"C:\Program Files\Blender Foundation\Blender 4.5\blender.exe",
    ]
    for p in candidates:
        if os.path.isfile(p):
            return p
    found = shutil.which("blender")
    if found:
        return found
    raise FileNotFoundError("blender.exe not found")


def run_blender_script(blender_exe, script_name):
    script_path = os.path.join(SCRIPT_DIR, script_name)
    print(f"[ART3D] Running Blender: {script_name} ...")
    res = subprocess.run(
        [blender_exe, "--background", "--factory-startup", "--python", script_path],
        capture_output=True, text=True, encoding="utf-8", errors="replace"
    )
    if res.returncode != 0:
        print(res.stdout[-2500:])
        print(res.stderr[-2500:])
        raise RuntimeError(f"Blender failed on {script_name} (rc={res.returncode})")
    for line in res.stdout.splitlines():
        if any(k in line for k in ("SAVED_BLEND", "RENDERED_OK", "Error", "Traceback")):
            print("  ", line)


def load_font(size=18):
    for fp in (r"C:\Windows\Fonts\malgunbd.ttf", r"C:\Windows\Fonts\segoeui.ttf", r"C:\Windows\Fonts\arial.ttf"):
        if os.path.isfile(fp):
            try:
                return ImageFont.truetype(fp, size)
            except Exception:
                pass
    return ImageFont.load_default()


def draw_checker_bg(w, h, tile=16, c1=(38, 43, 52, 255), c2=(46, 52, 62, 255)):
    img = Image.new("RGBA", (w, h), c1)
    draw = ImageDraw.Draw(img)
    for y in range(0, h, tile):
        for x in range(0, w, tile):
            if ((x // tile) + (y // tile)) % 2 == 1:
                draw.rectangle([x, y, x + tile - 1, y + tile - 1], fill=c2)
    return img


def composite_hair_on_unit(unit_sheet_path, hair_img, is_back=False, flip_x=False,
                           is_male=False, scale_out=256):
    """Composite a hair/helmet PNG onto frame 0 of unit sheet using exact assets.cpp formulas!"""
    sheet = Image.open(unit_sheet_path).convert("RGBA")
    qw, qh = sheet.width // 2, sheet.height // 2
    cell = sheet.crop((0, 0, qw, qh))
    if flip_x:
        cell = cell.transpose(Image.FLIP_LEFT_RIGHT)
    if cell.size != (scale_out, scale_out):
        cell = cell.resize((scale_out, scale_out), Image.NEAREST)

    canvas = cell.copy()
    hcx_norm  = 0.508 if is_back else 0.512
    htop_norm = 0.070 if is_back else 0.082
    if flip_x:
        hcx_norm = 1.0 - hcx_norm

    head_w = (0.172 if is_male else 0.188) * scale_out
    hh = head_w * (1.44 if is_back else 1.40)
    hw = hh * (hair_img.width / max(1.0, float(hair_img.height)))
    hcx = hcx_norm * scale_out
    htop = htop_norm * scale_out
    if is_back:
        dx = (hcx - hw * 0.44) if flip_x else (hcx - hw * 0.56)
    else:
        dx = (hcx - hw * 0.36) if flip_x else (hcx - hw * 0.64)
    dy = htop - hh * (0.14 if is_back else 0.19)

    h_im = hair_img.transpose(Image.FLIP_LEFT_RIGHT) if flip_x else hair_img
    h_res = h_im.resize((max(1, int(round(hw))), max(1, int(round(hh)))), Image.NEAREST)
    canvas.alpha_composite(h_res, (int(round(dx)), int(round(dy))))
    return canvas


def build_blacksmith_review_sheet():
    cell = 440
    pad  = 18
    hdr  = 46
    cols, rows = 3, 2
    W = pad + cols * (cell + pad)
    H = hdr + pad + rows * (cell + 34 + pad)

    canvas = Image.new("RGBA", (W, H), (22, 25, 31, 255))
    draw = ImageDraw.Draw(canvas)
    f_title = load_font(22)
    f_lbl   = load_font(16)

    draw.text((pad, 10), "M7-1 Pilot: 3D (Blender 5.3) -> Pixel Art Blacksmith & Multi-State Bake",
              fill=(238, 214, 152, 255), font=f_title)

    old_bs    = Image.open(os.path.join(REPO_ROOT, "assets", "buildings", "blacksmith.png")).convert("RGBA")
    new_done  = Image.open(os.path.join(OUT_DIR, "blacksmith_done.png")).convert("RGBA")
    new_win   = Image.open(os.path.join(OUT_DIR, "blacksmith_winter.png")).convert("RGBA")
    new_st1   = Image.open(os.path.join(OUT_DIR, "blacksmith_stage1.png")).convert("RGBA")
    new_st2   = Image.open(os.path.join(OUT_DIR, "blacksmith_stage2.png")).convert("RGBA")
    fk_sheet  = Image.open(os.path.join(REPO_ROOT, "assets", "units", "female_knight.png")).convert("RGBA")
    fk_f0     = fk_sheet.crop((0, 0, fk_sheet.width // 2, fk_sheet.height // 2))
    hair_new  = Image.open(os.path.join(OUT_DIR, "hair_ponytail_front.png")).convert("RGBA")
    fk_with_hair = composite_hair_on_unit(
        os.path.join(REPO_ROOT, "assets", "units", "female_knight.png"),
        hair_new, is_back=False, flip_x=False, scale_out=256
    )

    # Create scale-check image: new blacksmith + female knight at exact in-game proportion!
    # In-game: Blacksmith drawWidth = 84*1.36 = 114.24px; Character cellDraw = 36/0.77 = 46.75px -> ratio = 0.409
    scale_check = new_done.resize((cell - 20, cell - 20), Image.NEAREST)
    char_sz = int(round((cell - 20) * 0.41))
    char_im = fk_with_hair.resize((char_sz, char_sz), Image.NEAREST)
    # Place character standing neatly by the doorstep (not blocking the oak door!)
    scale_check.alpha_composite(char_im, (int((cell - 20) * 0.01), int((cell - 20) * 0.57)))

    # Parallel 2:1 guide over new blacksmith
    guide_img = draw_iso_parallel_guide(new_done.resize((cell - 20, cell - 20), Image.NEAREST), step_px=44)

    tiles = [
        ("1. OLD 2D AI Blacksmith (noisy/high-detail)", old_bs),
        ("2. NEW 3D->Dot Blacksmith + In-Game Char Scale", scale_check),
        ("3. 2:1 Iso Parallel Check (0.00px distortion)", guide_img),
        ("4. Auto-Baked Winter Snow (same .blend)", new_win),
        ("5. Construction Stage 1 (Frame + Scaffold)", new_st1),
        ("6. Construction Stage 2 (Walls + Rafters)", new_st2),
    ]

    for idx, (label, img) in enumerate(tiles):
        r = idx // cols
        c = idx % cols
        x0 = pad + c * (cell + pad)
        y0 = hdr + pad + r * (cell + 34 + pad)

        # Panel background (meadow-ish dark slate so pixel outline reads like in-game)
        bg_c1 = (58, 86, 52, 255) if idx != 3 else (120, 138, 156, 255)
        bg_c2 = (52, 78, 48, 255) if idx != 3 else (112, 130, 148, 255)
        panel = draw_checker_bg(cell, cell, tile=22, c1=bg_c1, c2=bg_c2)

        # Fit sprite cleanly inside cell preserving aspect ratio with NEAREST
        im = img.copy()
        max_dim = cell - 20
        sc = min(max_dim / im.width, max_dim / im.height)
        nw, nh = max(1, int(round(im.width * sc))), max(1, int(round(im.height * sc)))
        im = im.resize((nw, nh), Image.NEAREST)
        panel.alpha_composite(im, ((cell - nw) // 2, (cell - nh) // 2))

        canvas.alpha_composite(panel, (x0, y0))
        draw.rectangle([x0, y0, x0 + cell - 1, y0 + cell - 1], outline=(105, 112, 128, 255), width=2)
        draw.text((x0 + 6, y0 + cell + 6), label, fill=(230, 234, 240, 255), font=f_lbl)

    out_path = os.path.join(OUT_DIR, "pilot_blacksmith_sheet.png")
    canvas.save(out_path)
    shutil.copy2(out_path, os.path.join(ARTIFACT_DIR, "pilot_blacksmith_sheet.png"))
    print("SAVED_SHEET:", out_path)


def build_hair_review_sheet():
    cell = 230
    pad  = 14
    hdr  = 46
    cols, rows = 6, 2
    W = pad + cols * (cell + pad)
    H = hdr + pad + rows * (cell + 32 + pad)

    canvas = Image.new("RGBA", (W, H), (22, 25, 31, 255))
    draw = ImageDraw.Draw(canvas)
    f_title = load_font(21)
    f_lbl   = load_font(14)

    draw.text((pad, 10), "M7-1 Pilot: 3D -> 4-Direction Hair & Helmet (Same .blend, 90 deg Turn, 0px Pivot Drift)",
              fill=(238, 214, 152, 255), font=f_title)

    u_front = os.path.join(REPO_ROOT, "assets", "units", "female_knight.png")
    u_back  = os.path.join(REPO_ROOT, "assets", "units", "female_knight_back.png")

    old_pf = Image.open(os.path.join(REPO_ROOT, "assets", "hair", "hair_ponytail.png")).convert("RGBA")
    old_pb = Image.open(os.path.join(REPO_ROOT, "assets", "hair", "hair_ponytail_back.png")).convert("RGBA")
    old_hf = Image.open(os.path.join(REPO_ROOT, "assets", "hair", "helm_knight.png")).convert("RGBA")
    old_hb = Image.open(os.path.join(REPO_ROOT, "assets", "hair", "helm_knight_back.png")).convert("RGBA")

    new_pf = Image.open(os.path.join(OUT_DIR, "hair_ponytail_front.png")).convert("RGBA")
    new_pb = Image.open(os.path.join(OUT_DIR, "hair_ponytail_back.png")).convert("RGBA")
    new_hf = Image.open(os.path.join(OUT_DIR, "helm_knight_front.png")).convert("RGBA")
    new_hb = Image.open(os.path.join(OUT_DIR, "helm_knight_back.png")).convert("RGBA")

    rows_data = [
        [
            ("OLD Ponytail Front (SE)", composite_hair_on_unit(u_front, old_pf, False, False)),
            ("OLD Ponytail Back (mismatch)", composite_hair_on_unit(u_back, old_pb, True, False)),
            ("NEW 3D Ponytail SE (Front)", composite_hair_on_unit(u_front, new_pf, False, False)),
            ("NEW 3D Ponytail SW (Flip)", composite_hair_on_unit(u_front, new_pf, False, True)),
            ("NEW 3D Ponytail NE (Back)", composite_hair_on_unit(u_back, new_pb, True, False)),
            ("NEW 3D Ponytail NW (Flip)", composite_hair_on_unit(u_back, new_pb, True, True)),
        ],
        [
            ("OLD Knight Helm Front", composite_hair_on_unit(u_front, old_hf, False, False)),
            ("OLD Knight Helm Back", composite_hair_on_unit(u_back, old_hb, True, False)),
            ("NEW 3D Helm SE (Front)", composite_hair_on_unit(u_front, new_hf, False, False)),
            ("NEW 3D Helm SW (Flip)", composite_hair_on_unit(u_front, new_hf, False, True)),
            ("NEW 3D Helm NE (Back)", composite_hair_on_unit(u_back, new_hb, True, False)),
            ("NEW 3D Helm NW (Flip)", composite_hair_on_unit(u_back, new_hb, True, True)),
        ],
    ]

    for r, row_items in enumerate(rows_data):
        for c, (label, img) in enumerate(row_items):
            x0 = pad + c * (cell + pad)
            y0 = hdr + pad + r * (cell + 32 + pad)

            is_old = (c < 2)
            c1 = (52, 42, 46, 255) if is_old else (44, 62, 52, 255)
            c2 = (46, 37, 41, 255) if is_old else (38, 55, 46, 255)
            panel = draw_checker_bg(cell, cell, tile=16, c1=c1, c2=c2)

            im = img.resize((cell - 12, cell - 12), Image.NEAREST)
            panel.alpha_composite(im, (6, 6))

            # Also show tiny isolated sprite preview in top-right corner of the NEW tiles!
            if c in (2, 4):
                iso = (new_pf if (r == 0 and c == 2) else
                       new_pb if (r == 0 and c == 4) else
                       new_hf if (r == 1 and c == 2) else new_hb)
                thumb_sz = 64
                sc = min(thumb_sz / iso.width, thumb_sz / iso.height)
                tw, th = max(1, int(iso.width * sc)), max(1, int(iso.height * sc))
                t_im = iso.resize((tw, th), Image.NEAREST)
                draw_p = ImageDraw.Draw(panel)
                draw_p.rectangle([cell - 72, 6, cell - 6, 72], fill=(24, 28, 34, 220), outline=(140, 150, 165, 255))
                panel.alpha_composite(t_im, (cell - 72 + (66 - tw) // 2, 6 + (66 - th) // 2))

            canvas.alpha_composite(panel, (x0, y0))
            border_c = (180, 92, 92, 255) if is_old else (108, 194, 134, 255)
            draw.rectangle([x0, y0, x0 + cell - 1, y0 + cell - 1], outline=border_c, width=2)
            draw.text((x0 + 4, y0 + cell + 6), label, fill=(230, 234, 240, 255), font=f_lbl)

    out_path = os.path.join(OUT_DIR, "pilot_hair_4dir_sheet.png")
    canvas.save(out_path)
    shutil.copy2(out_path, os.path.join(ARTIFACT_DIR, "pilot_hair_4dir_sheet.png"))
    print("SAVED_SHEET:", out_path)


def main():
    os.makedirs(RAW_DIR, exist_ok=True)
    os.makedirs(OUT_DIR, exist_ok=True)

    blender_exe = find_blender()
    print("[ART3D] Using Blender:", blender_exe)

    run_blender_script(blender_exe, "build_blacksmith.py")
    run_blender_script(blender_exe, "build_hair_samples.py")

    print("[ART3D] Running pixel-art post-processing...")
    for name in ("blacksmith_done", "blacksmith_winter", "blacksmith_stage1", "blacksmith_stage2"):
        pixelize_4pass(
            RAW_DIR, name,
            out_1x_path=os.path.join(OUT_DIR, f"{name}_1x.png"),
            out_upscaled_path=os.path.join(OUT_DIR, f"{name}.png"),
            upscale=4, is_hair=False, crop_tight=True, pad_px=2
        )

    for name in ("hair_ponytail_front", "hair_ponytail_back", "helm_knight_front", "helm_knight_back"):
        pixelize_4pass(
            RAW_DIR, name,
            out_1x_path=os.path.join(OUT_DIR, f"{name}_1x.png"),
            out_upscaled_path=os.path.join(OUT_DIR, f"{name}.png"),
            upscale=4, is_hair=True, crop_tight=True, pad_px=1
        )

    build_blacksmith_review_sheet()
    build_hair_review_sheet()
    print("[ART3D] PILOT BAKE COMPLETE!")


if __name__ == "__main__":
    main()
