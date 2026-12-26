#!/usr/bin/env python3
"""Generate the Cbrowse application icon (PNG + multi-resolution ICO)."""
import math
from PIL import Image, ImageDraw

SIZE = 512


def rounded_rect_mask(size, radius):
    mask = Image.new("L", (size, size), 0)
    d = ImageDraw.Draw(mask)
    d.rounded_rectangle([0, 0, size - 1, size - 1], radius=radius, fill=255)
    return mask


def make_icon():
    img = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)

    # Background: deep blue-violet rounded square
    d.rounded_rectangle([8, 8, SIZE - 9, SIZE - 9], radius=112,
                        fill=(26, 27, 44, 255))

    # Subtle top highlight
    hi = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
    hd = ImageDraw.Draw(hi)
    hd.rounded_rectangle([24, 24, SIZE - 25, 250], radius=96,
                         fill=(64, 70, 120, 70))
    img = Image.alpha_composite(img, hi)
    d = ImageDraw.Draw(img)

    # Outer orbit ring
    d.ellipse([96, 96, SIZE - 96, SIZE - 96], outline=(76, 194, 255, 255),
              width=30)

    # Stylised "C": arc from 40deg to 320deg
    cx, cy, r = SIZE / 2, SIZE / 2, 118
    bbox = [cx - r, cy - r, cx + r, cy + r]
    d.arc(bbox, start=42, end=318, fill=(240, 246, 255, 255), width=46)

    # Accent dot / cut of the C
    d.ellipse([cx + 58, cy - 42, cx + 132, cy + 32],
              fill=(255, 138, 76, 255))

    return img


def main():
    img = make_icon()
    base = "../app/icons"
    import os
    here = os.path.dirname(os.path.abspath(__file__))
    out = os.path.normpath(os.path.join(here, base))
    os.makedirs(out, exist_ok=True)
    img.save(os.path.join(out, "cbrowse.png"))
    img.resize((256, 256), Image.LANCZOS).save(
        os.path.join(out, "icon256.png"))
    img.save(os.path.join(out, "cbrowse.ico"),
             sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64),
                    (128, 128), (256, 256)])
    print("icons written to", out)


if __name__ == "__main__":
    main()
