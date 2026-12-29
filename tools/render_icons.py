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
# Small, taskbar and large shell icons at 100, 125, 150 and 200 percent.
APP = (16, 20, 24, 30, 32, 36, 40, 48, 64, 256)

# A continuous corner with short straight sides on a 16-unit grid.
CAP = ("M6 0H10C14.5 0 16 1.5 16 6V10C16 14.5 14.5 16 10 16"
       "H6C1.5 16 0 14.5 0 10V6C0 1.5 1.5 0 6 0Z")
# The app tile, close to the shape macOS gives its icons.
TILE = ("M5.5 0H10.5C15 0 16 1 16 5.5V10.5C16 15 15 16 10.5 16"
        "H5.5C1 16 0 15 0 10.5V5.5C0 1 1 0 5.5 0Z")
# The blue of the tray's E runs into the red of its V. Lights are x, y, radius,
# colour and strength on the same grid; Paint::logo repeats them.
BASE = ("#1F7BFF", "#6A4DF5", "#F0407A")
LIGHTS = ((1.5, 0, 10, "#27C8FF", 1), (15, 1, 8, "#7C5CFF", .85), (1, 15.5, 8.5, "#5236EE", .85),
          (15.2, 15.6, 10.5, "#FF5A46", 1), (9.5, 9, 5, "#D94DFF", .4))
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

    if mark in ("s", "off"):
        path, width = S, 2.42
    elif mark == "v":
        path, width = "M4 4.45L8 11.98 12 4.45", 2.85
    else:  # E — balanced bold rounded proportions matching V's optical weight
        width = 2.45
        path = "M11.15 4.35H4.95V11.65H11.15M4.95 8H10.35"
    return (f'<path fill="none" stroke="{ink}" stroke-width="{width}" '
            f'stroke-linecap="round" stroke-linejoin="round" d="{path}"/>')


def brand(size, tile):
    # Without a tile the art fills the square: macOS cuts its own shape and
    # frames any icon that brings another one.
    lights = "".join(
        f'<radialGradient id="l{i}" gradientUnits="userSpaceOnUse" cx="{x}" cy="{y}" r="{r}">'
        f'<stop stop-color="{ink}" stop-opacity="{a}"/><stop offset=".5" stop-color="{ink}" stop-opacity="{a * .42:.3f}"/>'
        f'<stop offset="1" stop-color="{ink}" stop-opacity="0"/></radialGradient>'
        for i, (x, y, r, ink, a) in enumerate(LIGHTS))
    shape = f'd="{TILE}"' if tile else 'd="M0 0H16V16H0Z"'
    fills = "".join(f'<path fill="url(#l{i})" {shape}/>' for i in range(len(LIGHTS)))
    rim = max(.07, 16 / size)
    edge = (f'<path fill="none" stroke="url(#rim)" stroke-width="{rim}" '
            f'transform="translate({rim/2} {rim/2}) scale({1-rim/16})" d="{TILE}"/>') if tile else ""
    # The volume of the letter needs room; small sizes keep it flat and wide.
    if size >= 64:
        letter = (f'<g filter="url(#cast)" opacity=".5">{glyph("s", size, "#2B0F86")}</g>'
                  f'<g filter="url(#round)">{glyph("s", size, "url(#letter)")}</g>')
    else:
        letter = (f'<g transform="translate(0 .5)" opacity=".26">{glyph("s", size, "#2B0F86")}</g>'
                  + glyph("s", size, "#FFF"))
    return f"""<defs>
    <linearGradient id="base" x2="1" y2="1">
      <stop stop-color="{BASE[0]}"/><stop offset=".5" stop-color="{BASE[1]}"/><stop offset="1" stop-color="{BASE[2]}"/>
    </linearGradient>
    {lights}
    <linearGradient id="rim" x1=".2" y1="0" x2=".8" y2="1">
      <stop stop-color="#FFF" stop-opacity=".7"/>
      <stop offset=".3" stop-color="#FFF" stop-opacity=".18"/>
      <stop offset=".7" stop-color="#FFF" stop-opacity=".08"/>
      <stop offset="1" stop-color="#FFF" stop-opacity=".36"/>
    </linearGradient>
    <linearGradient id="letter" gradientUnits="userSpaceOnUse" x1="5" y1="3" x2="11" y2="13.4">
      <stop offset=".45" stop-color="#FFF"/><stop offset="1" stop-color="#FFE9F3"/>
    </linearGradient>
    <filter id="cast" x="-60%" y="-60%" width="220%" height="220%">
      <feOffset dy=".55"/><feGaussianBlur stdDeviation=".62"/>
    </filter>
    <filter id="round" x="-30%" y="-30%" width="160%" height="160%">
      <feFlood flood-color="#B06BFF" flood-opacity=".85"/>
      <feComposite in2="SourceAlpha" operator="out"/>
      <feGaussianBlur stdDeviation=".34"/>
      <feOffset dx="-.16" dy="-.3"/>
      <feComposite in2="SourceAlpha" operator="in" result="shade"/>
      <feMerge><feMergeNode in="SourceGraphic"/><feMergeNode in="shade"/></feMerge>
    </filter>
  </defs>
  <path fill="url(#base)" {shape}/>
  {fills}{edge}
  {letter}"""


def tray(mark, size):
    # Bright top edge on dark taskbars, shaded lower lip on light ones.
    top, mid, base, ink = {
        "v": ("#FF5E6C", "#E31E3A", "#9E0B28", "#FFFFFF"),
        "e": ("#29C7FF", "#0A74F0", "#1E3BC4", "#FFFFFF"),
        "off": ("#E1EAF4", "#B9C6D8", "#899AAF", "#3B4B63"),
    }[mark]
    rim = max(.32, 10 / size)
    return f"""<defs>
    <linearGradient id="face" x1=".24" y1="0" x2=".76" y2="1">
      <stop stop-color="{top}"/>
      <stop offset=".48" stop-color="{mid}"/>
      <stop offset="1" stop-color="{base}"/>
    </linearGradient>
    <radialGradient id="light" cx=".3" cy="0" r=".67" gradientTransform="scale(1 .48)">
      <stop stop-color="#FFF" stop-opacity=".45"/>
      <stop offset="1" stop-color="#FFF" stop-opacity="0"/>
    </radialGradient>
    <linearGradient id="rim" x2="0" y2="1">
      <stop stop-color="#FFF" stop-opacity=".78"/>
      <stop offset=".56" stop-color="#CEE4FF" stop-opacity=".24"/>
      <stop offset="1" stop-color="#0D193A" stop-opacity=".34"/>
    </linearGradient>
  </defs>
  <path fill="url(#face)" d="{CAP}"/>
  <path fill="url(#light)" d="{CAP}"/>
  <path fill="none" stroke="url(#rim)" stroke-width="{rim}" transform="translate({rim/2} {rim/2}) scale({1-rim/16})" d="{CAP}"/>
  {glyph(mark, size, ink)}"""


def svg(mark, size, tile=True):
    art = brand(size, tile) if mark == "s" else tray(mark, size)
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
        sizes = APP if mark == "s" else TRAY
        frames = [render(svg(mark, n), n) for n in sizes]
        if mark == "s":
            # The large frame is most of the icon's weight in the exe. Without the
            # last colour bit, which does not show, it packs a third smaller.
            even = [min(255, v + 1 & ~1) for v in range(256)]
            frames[-1] = frames[-1].point(even * 3 + list(range(256)))
        frames[-1].save(OUT / f"{name}.ico", sizes=[im.size for im in frames],
                        append_images=frames[:-1])

    # macOS builds its icon from this square.
    logo = svg("s", 1024, tile=False)
    (OUT / "logo.svg").write_text(logo, encoding="utf-8", newline="\n")
    render(logo, 1024).convert("RGB").save(OUT / "logo.png", optimize=True)


if __name__ == "__main__":
    main()
