# /// script
# requires-python = ">=3.10"
# dependencies = ["pillow==12.3.0", "resvg-py==0.6.0"]
# ///
"""Regenerate platform/shared from the vector definitions: uv run tools/render_icons.py."""

from io import BytesIO
from pathlib import Path

from PIL import Image
from resvg_py import svg_to_bytes

OUT = Path(__file__).resolve().parents[1] / "platform" / "shared"
TRAY = (16, 20, 24, 28, 32, 40, 48, 64)

# A continuous corner with short straight sides on a 16-unit grid.
CAP = ("M6 0H10C14.5 0 16 1.5 16 6V10C16 14.5 14.5 16 10 16"
       "H6C1.5 16 0 14.5 0 10V6C0 1.5 1.5 0 6 0Z")
# A slightly wider lower bowl balances the open terminals at small sizes.
S = ("M10.85 4.96C10.27 4.12 9.22 3.72 8 3.72"
     "C6.18 3.72 5.02 4.58 5.02 5.82"
     "C5.02 8.82 11.18 7.03 11.18 10.14"
     "C11.18 11.44 9.87 12.28 8 12.28"
     "C6.55 12.28 5.35 11.74 4.8 10.74")


def glyph(mark, size, ink):
    # Align horizontal bars and vertical stems to the Windows pixel grid.
    def snap(x):
        return int(x * size / 16 + 0.5) * 16 / size

    if mark == "s":
        path, width = S, 2.42
    elif mark == "v":
        path, width = "M4 4.45L8 11.98 12 4.45", 2.85
    elif mark == "off":
        width = snap(7) - snap(4)
        x = snap(4) + width / 2
        y = snap(3) + width / 2
        path = f"M{x} {y}V{16-y}M{16-x} {y}V{16-y}"
    else:  # E
        width = 2
        x = snap(4) + width / 2
        y = snap(3) + width / 2
        path = f"M{16-x} {y}H{x}V{16-y}H{16-x}M{x} 8H{15-x}"
    return (f'<path fill="none" stroke="{ink}" stroke-width="{width}" '
            f'stroke-linecap="round" stroke-linejoin="round" d="{path}"/>')


def glass(mark, size):
    # A low silver reflection follows the inside of the glass, opposite the
    # upper-left light source. Keep the small tray glyphs free of bloom.
    rim = 0.18 if mark == "s" else 0.65
    glow = ""
    if mark == "s":
        glow = f'<g opacity=".25" filter="url(#bloom)">{glyph(mark, size, "#B6F4FF")}</g>'
    return f"""<defs>
    <linearGradient id="face" x2="0" y2="1">
      <stop stop-color="#1C1F26" stop-opacity=".96"/>
      <stop offset="1" stop-color="#0E1117" stop-opacity=".98"/>
    </linearGradient>
    <radialGradient id="sheen" cx=".34" cy="0" r=".74" gradientTransform="matrix(1 0 0 .64 0 0)">
      <stop stop-color="#F6FCFF" stop-opacity=".35"/>
      <stop offset=".27" stop-color="#BFCDE9" stop-opacity=".17"/>
      <stop offset="1" stop-color="#869DFF" stop-opacity="0"/>
    </radialGradient>
    <radialGradient id="depth" cx=".72" cy="1" r=".67" gradientTransform="matrix(1 0 0 .59 0 .41)">
      <stop stop-color="#96E8FF" stop-opacity=".33"/>
      <stop offset=".35" stop-color="#759DFF" stop-opacity=".14"/>
      <stop offset="1" stop-color="#737CFE" stop-opacity="0"/>
    </radialGradient>
    <linearGradient id="rim" x1=".3" y1="0" x2=".7" y2="1">
      <stop stop-color="#FFF" stop-opacity=".8"/>
      <stop offset=".14" stop-color="#FFF" stop-opacity=".28"/>
      <stop offset=".58" stop-color="#FFF" stop-opacity=".1"/>
      <stop offset="1" stop-color="#B0F3FF" stop-opacity=".55"/>
    </linearGradient>
    <filter id="bloom" x="-60%" y="-60%" width="220%" height="220%">
      <feGaussianBlur stdDeviation=".55"/>
    </filter>
  </defs>
  <path fill="url(#face)" d="{CAP}"/>
  <path fill="url(#sheen)" d="{CAP}"/>
  <path fill="url(#depth)" d="{CAP}"/>
  <path fill="none" stroke="url(#rim)" stroke-width="{rim}" transform="translate({rim/2} {rim/2}) scale({1-rim/16})" d="{CAP}"/>
  {glow}
  {glyph(mark, size, "#FFF")}"""


def svg(mark, size):
    if mark == "e":
        # Invert the contrast for English so V/E are distinct at tray size.
        art = (f'<path fill="#E2EBF5" stroke="#364458" stroke-width="1.66" '
               f'transform="translate(.75 .75) scale(.90625)" d="{CAP}"/>\n'
               f'  {glyph(mark, size, "#1C1F26")}')
    elif mark == "off":
        art = f"""<defs>
    <linearGradient id="face" x2="0" y2="1">
      <stop stop-color="#ADB5C0"/>
      <stop offset=".52" stop-color="#9CA3AF"/>
      <stop offset="1" stop-color="#848C99"/>
    </linearGradient>
    <linearGradient id="rim" x2="0" y2="1">
      <stop stop-color="#fff" stop-opacity=".42"/>
      <stop offset=".4" stop-color="#fff" stop-opacity="0"/>
      <stop offset="1" stop-color="#210810" stop-opacity=".22"/>
    </linearGradient>
  </defs>
  <path fill="url(#face)" d="{CAP}"/>
  <path fill="none" stroke="url(#rim)" stroke-width=".32" transform="translate(.16 .16) scale(.98)" d="{CAP}"/>
  {glyph(mark, size, "#303846")}"""
    else:
        art = glass(mark, size)
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{size}" height="{size}" '
            f'viewBox="0 0 16 16">\n  {art}\n</svg>\n')


def render(source, pixels):
    scale = min(8, 4096 // pixels)
    png = svg_to_bytes(svg_string=source, width=pixels * scale, skip_system_fonts=True)
    with Image.open(BytesIO(png)) as image:
        return image.resize((pixels, pixels), Image.Resampling.BOX)


def main():
    for mark in ("v", "e", "off", "s"):
        name = "SKey" if mark == "s" else f"tray-{mark}"
        sizes = TRAY + (128, 256) if mark == "s" else TRAY
        frames = [render(svg(mark, n), n) for n in sizes]
        frames[-1].save(OUT / f"{name}.ico", sizes=[im.size for im in frames],
                        append_images=frames[:-1])

    logo = svg("s", 1024)
    (OUT / "logo.svg").write_text(logo, encoding="utf-8", newline="\n")
    render(logo, 1024).save(OUT / "logo.png")


if __name__ == "__main__":
    main()
