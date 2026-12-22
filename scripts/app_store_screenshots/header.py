# scripts/app_store_screenshots/header.py
#
# Purpose:
#   Draws the App Store product-page header illustration: a person checking
#   the app on a phone, linked through the cloud to a LoRaWAN gateway on a
#   house roof, which hears a weather station on a pole over LoRa. The scene
#   is written as SVG (original flat-style artwork, no third-party logos),
#   with the app's real dashboard screenshot on the phone, and rendered to
#   PNG with rsvg-convert at both sizes App Store Connect accepts for a
#   header: 3840 x 1646 and 5244 x 2950. The taller one shows more sky and
#   ground around the same scene rather than cropping it.
#
#   Usage: python3 header.py <screenshots dir>
#   Writes <dir>/header/header-3840x1646.png and header-5244x2950.png (RGB,
#   no alpha); the intermediate .svg files are deleted. Needs rsvg-convert
#   (brew install librsvg) and Pillow.
#
# Copyright (c) 2026 David Mercer
# SPDX-License-Identifier: MIT

import base64
import os
import subprocess
import sys

from PIL import Image

# The scene's own coordinate space: every shape below is placed in a
# 3840 x 1646 frame (the wide header size), so that size renders 1:1.
SCENE_W, SCENE_H = 3840, 1646

# The header sizes to render, as (width, height) in pixels. App Store
# Connect accepts exactly these two for a product-page header.
SIZES = [(3840, 1646), (5244, 2950)]

# The y of the ground line in scene coordinates (0 = top). Everything
# stands on it.
GROUND_Y = 1380

# Palette, as SVG colour strings. Sky and accent blues match the captioned
# screenshots' gradient (caption.py) so the product page reads as one set.
SKY_TOP, SKY_HORIZON = "#8fbbea", "#e4effb"
# Far hill, near hill and ground fills.
HILL_FAR, HILL_NEAR, GROUND = "#bfe0b3", "#9fd08f", "#86c077"
LINK = "#2f6fd6"           # the dotted data links and radio waves
NAVY = "#12264a"           # darkest outline/detail colour (caption text colour)
# The person's skin and hair.
SKIN, HAIR = "#f1c7a5", "#3b2a20"
# Jacket fill and its shaded side.
JACKET, JACKET_SHADE = "#f08a3c", "#d9722a"
# Trousers and shoes.
JEANS, SHOES = "#2b4066", "#1d2a42"
# Device and cloud white, its shading and outlines.
WHITE, SHADE, LINE = "#fbfcfe", "#dfe7f0", "#b9c5d3"
# House roof, wall and door.
ROOF, WALL, DOOR = "#c75a4a", "#f5efe4", "#8a5a3c"
# The weather station's pole and mounts.
POLE = "#8e9aa8"

# The phone screenshot drawn on the phone in the person's hand, relative to
# the screenshots dir.
PHONE_SHOT = os.path.join("iphone-6.3", "1-dashboard.png")


def data_uri(path):
    """Reads a PNG and returns it as a base64 data: URI for an SVG <image>.

    Args:
        path: Path to an existing PNG file.
    Returns:
        The string "data:image/png;base64,..." holding the file's bytes.
    Raises:
        OSError: If the file can't be read.
    """
    with open(path, "rb") as f:
        return "data:image/png;base64," + base64.b64encode(f.read()).decode("ascii")


def arcs(cx, cy, radii, start_deg, end_deg, width, opacity=1.0):
    """Returns SVG for concentric radio-wave arcs around one point.

    Args:
        cx, cy: The arcs' common centre, in scene coordinates.
        radii: Radii of the arcs, in scene pixels (each > 0).
        start_deg, end_deg: The arc's angular span in degrees, measured
            clockwise from the +x axis (SVG's y points down); end > start,
            and the span must be under 180.
        width: Stroke width in scene pixels (> 0).
        opacity: Stroke opacity, 0.0 to 1.0.
    Returns:
        A string of SVG <path> elements.
    """
    import math
    out = []
    for r in radii:
        a0, a1 = math.radians(start_deg), math.radians(end_deg)
        x0, y0 = cx + r * math.cos(a0), cy + r * math.sin(a0)
        x1, y1 = cx + r * math.cos(a1), cy + r * math.sin(a1)
        out.append(
            f'<path d="M{x0:.1f},{y0:.1f} A{r},{r} 0 0 1 {x1:.1f},{y1:.1f}" '
            f'fill="none" stroke="{LINK}" stroke-width="{width}" '
            f'stroke-linecap="round" opacity="{opacity}"/>')
    return "\n".join(out)


def cloud(cx, cy, scale, fill, opacity=1.0):
    """Returns SVG for a puffy cloud: overlapping circles on a rounded base.

    Args:
        cx, cy: Centre of the cloud's base, in scene coordinates.
        scale: Size multiplier; 1.0 is about 600 x 260 scene pixels.
        fill: SVG fill colour.
        opacity: Fill opacity, 0.0 to 1.0.
    Returns:
        A string holding one SVG <g> element.
    """
    puffs = [(-170, -10, 120), (-40, -90, 165), (120, -60, 140), (230, 5, 100)]
    circles = "".join(f'<circle cx="{x}" cy="{y}" r="{r}"/>' for x, y, r in puffs)
    return (f'<g transform="translate({cx},{cy}) scale({scale})" fill="{fill}" '
            f'opacity="{opacity}">{circles}'
            f'<rect x="-290" y="-20" width="620" height="120" rx="60"/></g>')


def person(shot_uri):
    """Returns SVG for the person standing left of centre, looking at a phone
    held up in the right hand, with the app's dashboard on its screen.

    Args:
        shot_uri: data: URI of the dashboard screenshot shown on the phone.
    Returns:
        A string holding one SVG <g> element.
    """
    g = GROUND_Y
    return f'''
<g id="person">
  <ellipse cx="705" cy="{g + 6}" rx="170" ry="22" fill="{NAVY}" opacity="0.12"/>
  <!-- legs and shoes -->
  <rect x="640" y="1050" width="56" height="{g - 1050}" rx="26" fill="{JEANS}"/>
  <rect x="712" y="1050" width="56" height="{g - 1050}" rx="26" fill="{JEANS}"/>
  <ellipse cx="676" cy="{g - 8}" rx="50" ry="22" fill="{SHOES}"/>
  <ellipse cx="752" cy="{g - 8}" rx="50" ry="22" fill="{SHOES}"/>
  <!-- neck, torso -->
  <rect x="688" y="712" width="40" height="50" rx="14" fill="{SKIN}"/>
  <path d="M612,830 Q612,752 690,748 L730,748 Q806,752 806,830 L800,1080
           Q706,1100 618,1080 Z" fill="{JACKET}"/>
  <path d="M708,752 L708,1092" stroke="{JACKET_SHADE}" stroke-width="8"/>
  <!-- back arm, hanging -->
  <path d="M632,800 Q596,930 622,1030" fill="none" stroke="{JACKET_SHADE}"
        stroke-width="54" stroke-linecap="round"/>
  <circle cx="624" cy="1046" r="26" fill="{SKIN}"/>
  <!-- head and hair -->
  <circle cx="712" cy="650" r="74" fill="{SKIN}"/>
  <path d="M640,660 Q622,566 712,560 Q796,558 790,628 Q752,606 712,616
           Q690,640 676,690 Q652,690 640,660 Z" fill="{HAIR}"/>
  <circle cx="758" cy="652" r="8" fill="{NAVY}"/>
  <path d="M752,690 Q766,698 778,690" fill="none" stroke="{NAVY}"
        stroke-width="6" stroke-linecap="round"/>
  <!-- phone, held up in front of the face -->
  <g transform="translate(905,770) rotate(12)">
    <rect x="-80" y="-160" width="160" height="320" rx="28" fill="{NAVY}"/>
    <clipPath id="screen"><rect x="-70" y="-150" width="140" height="300" rx="20"/></clipPath>
    <image href="{shot_uri}" x="-70" y="-150" width="140" height="300"
           preserveAspectRatio="xMidYMid slice" clip-path="url(#screen)"/>
  </g>
  <!-- front arm: shoulder to elbow to the hand on the phone -->
  <path d="M782,800 Q818,930 836,930 Q866,900 878,850" fill="none"
        stroke="{JACKET}" stroke-width="56" stroke-linecap="round"
        stroke-linejoin="round"/>
  <circle cx="884" cy="838" r="30" fill="{SKIN}"/>
</g>'''


def house_and_gateway():
    """Returns SVG for the house right of centre with the LoRaWAN gateway
    (a white box with an antenna, status light lit) on a short mast on its
    roof ridge.

    Returns:
        A string holding one SVG <g> element.
    """
    g = GROUND_Y
    return f'''
<g id="house">
  <ellipse cx="2470" cy="{g + 6}" rx="300" ry="22" fill="{NAVY}" opacity="0.10"/>
  <rect x="2250" y="1120" width="440" height="{g - 1120}" fill="{WALL}"/>
  <rect x="2250" y="1120" width="440" height="22" fill="{SHADE}"/>
  <path d="M2210,1132 L2470,950 L2730,1132 Z" fill="{ROOF}"/>
  <rect x="2420" y="1230" width="100" height="{g - 1230}" rx="10" fill="{DOOR}"/>
  <circle cx="2500" cy="1310" r="7" fill="{WALL}"/>
  <rect x="2290" y="1190" width="96" height="96" rx="10" fill="#bcd8f2"/>
  <rect x="2554" y="1190" width="96" height="96" rx="10" fill="#bcd8f2"/>
  <path d="M2338,1190 V1286 M2290,1238 H2386 M2602,1190 V1286 M2554,1238 H2650"
        stroke="{WALL}" stroke-width="8"/>
  <!-- gateway mast, box and antenna -->
  <rect x="2462" y="840" width="16" height="130" fill="{POLE}"/>
  <rect x="2408" y="720" width="124" height="150" rx="18" fill="{WHITE}"
        stroke="{LINE}" stroke-width="6"/>
  <rect x="2408" y="842" width="124" height="28" rx="10" fill="{SHADE}"/>
  <circle cx="2470" cy="760" r="11" fill="#3cc46a"/>
  <rect x="2500" y="560" width="18" height="170" rx="9" fill="{WHITE}"
        stroke="{LINE}" stroke-width="5"/>
</g>'''


def weather_station():
    """Returns SVG for the weather station on its pole at the right: a
    stacked radiation shield, a rain-gauge cap, wind cups on top and a wind
    vane on a side arm.

    Returns:
        A string holding one SVG <g> element.
    """
    g = GROUND_Y
    x = 3260
    shield = []
    # Five louvred discs, bottom to top: (y of the disc's centre, half width).
    for i, (y, hw) in enumerate([(840, 118), (808, 122), (776, 124), (744, 124), (712, 122)]):
        shield.append(
            f'<path d="M{x - hw},{y} Q{x},{y + 26} {x + hw},{y} L{x + hw - 10},{y - 18} '
            f'Q{x},{y + 4} {x - hw + 10},{y - 18} Z" fill="{WHITE}" stroke="{LINE}" '
            f'stroke-width="5"/>')
    return f'''
<g id="station">
  <ellipse cx="{x}" cy="{g + 6}" rx="120" ry="18" fill="{NAVY}" opacity="0.12"/>
  <rect x="{x - 17}" y="820" width="34" height="{g - 820}" rx="8" fill="{POLE}"/>
  <rect x="{x - 40}" y="{g - 30}" width="80" height="30" rx="8" fill="{POLE}"/>
  <rect x="{x - 30}" y="860" width="60" height="40" rx="8" fill="{SHADE}"
        stroke="{LINE}" stroke-width="5"/>
  {''.join(shield)}
  <!-- rain-gauge cap -->
  <path d="M{x - 128},690 Q{x},640 {x + 128},690 L{x + 120},704 Q{x},672 {x - 120},704 Z"
        fill="{WHITE}" stroke="{LINE}" stroke-width="5"/>
  <ellipse cx="{x}" cy="666" rx="70" ry="10" fill="{SHADE}"/>
  <!-- wind cups -->
  <rect x="{x - 7}" y="560" width="14" height="100" fill="{POLE}"/>
  <path d="M{x - 150},566 H{x + 150}" stroke="{POLE}" stroke-width="10"
        stroke-linecap="round"/>
  <path d="M{x - 150},528 a42,38 0 0 0 0,76 Z" fill="{WHITE}" stroke="{LINE}" stroke-width="5"/>
  <path d="M{x + 150},528 a42,38 0 0 1 0,76 Z" fill="{WHITE}" stroke="{LINE}" stroke-width="5"/>
  <circle cx="{x}" cy="566" r="38" fill="{WHITE}" stroke="{LINE}" stroke-width="5"/>
  <circle cx="{x}" cy="566" r="24" fill="{SHADE}"/>
  <!-- wind vane on a side arm -->
  <path d="M{x + 124},700 H{x + 230} V630" fill="none" stroke="{POLE}"
        stroke-width="10" stroke-linejoin="round"/>
  <path d="M{x + 170},630 H{x + 320}" stroke="{NAVY}" stroke-width="8"
        stroke-linecap="round"/>
  <path d="M{x + 150},630 l34,-20 v40 Z" fill="{NAVY}"/>
  <path d="M{x + 280},630 l50,-40 v80 Z" fill="{WHITE}" stroke="{LINE}" stroke-width="5"/>
</g>'''


def scene(shot_uri):
    """Returns the SVG body for the whole scene, in scene coordinates. The
    sky and ground extend well past the 3840 x 1646 frame so a taller
    viewBox shows more of them instead of empty space.

    Args:
        shot_uri: data: URI of the dashboard screenshot shown on the phone.
    Returns:
        A string of SVG elements (no outer <svg>).
    """
    g = GROUND_Y
    dots = f'fill="none" stroke="{LINK}" stroke-width="16" stroke-linecap="round" stroke-dasharray="1 40"'
    return f'''
<defs>
  <linearGradient id="sky" gradientUnits="userSpaceOnUse" x1="0" y1="-700" x2="0" y2="{g}">
    <stop offset="0" stop-color="{SKY_TOP}"/>
    <stop offset="1" stop-color="{SKY_HORIZON}"/>
  </linearGradient>
  <radialGradient id="sunglow">
    <stop offset="0" stop-color="#fff3c4" stop-opacity="0.9"/>
    <stop offset="1" stop-color="#fff3c4" stop-opacity="0"/>
  </radialGradient>
</defs>
<rect x="-2000" y="-2000" width="{SCENE_W + 4000}" height="{g + 2100}" fill="url(#sky)"/>
<circle cx="330" cy="250" r="260" fill="url(#sunglow)"/>
<circle cx="330" cy="250" r="110" fill="#ffd45c"/>
{cloud(1080, 260, 0.45, WHITE, 0.7)}
{cloud(2950, 300, 0.55, WHITE, 0.6)}
{cloud(3700, 170, 0.35, WHITE, 0.5)}
<path d="M-2000,{g - 20} Q300,{g - 240} 1100,{g - 120} T2600,{g - 150} T3840,{g - 200}
         T6000,{g - 60} V{g + 40} H-2000 Z" fill="{HILL_FAR}"/>
<path d="M-2000,{g + 10} Q900,{g - 70} 1900,{g - 10} T3900,{g - 50} T6000,{g} V3600 H-2000 Z"
      fill="{HILL_NEAR}"/>
<rect x="-2000" y="{g}" width="{SCENE_W + 4000}" height="3000" fill="{GROUND}"/>

<!-- the big cloud the data goes through -->
{cloud(1660, 520, 1.0, "#d2e2f4")}
{cloud(1650, 500, 1.0, WHITE)}

<!-- data links: phone to cloud, cloud to gateway -->
<path d="M990,690 Q1080,520 1340,560" {dots}/>
<path d="M1960,560 Q2300,520 2400,700" {dots}/>

{person(shot_uri)}
{house_and_gateway()}
{weather_station()}

<!-- LoRa radio between the gateway antenna and the station -->
{arcs(2509, 575, [70, 125, 180], -45, 45, 14, 0.9)}
{arcs(3260, 560, [230, 285, 340], 155, 205, 14, 0.9)}
'''


def svg(width, height, body):
    """Wraps the scene body in an <svg> sized width x height that shows the
    whole 3840 x 1646 frame, centred, with extra sky and ground above and
    below when the size is taller than the frame's aspect.

    Args:
        width, height: Output size in pixels (both > 0, and no wider in
            aspect than the scene frame).
        body: The scene's SVG elements, from scene().
    Returns:
        A complete SVG document string.
    """
    view_h = SCENE_W * height / width
    # Taller outputs gain 60% of the extra height as sky and 40% as ground.
    top = -(view_h - SCENE_H) * 0.6
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" '
            f'viewBox="0 {top:.1f} {SCENE_W} {view_h:.1f}">{body}</svg>')


def main(argv):
    """Renders every header size into <screenshots dir>/header/.

    Args:
        argv: The command line; argv[1] is the screenshots directory.
    Returns:
        The process exit status: 0 on success, 2 on a usage error.
    Raises:
        subprocess.CalledProcessError: If rsvg-convert fails.
        OSError: If the screenshot can't be read or an output can't be written.
    """
    if len(argv) != 2:
        print(__doc__ if __doc__ else "Usage: python3 header.py <screenshots dir>")
        return 2
    root = argv[1]
    out_dir = os.path.join(root, "header")
    os.makedirs(out_dir, exist_ok=True)
    body = scene(data_uri(os.path.join(root, PHONE_SHOT)))
    for w, h in SIZES:
        base = os.path.join(out_dir, f"header-{w}x{h}")
        with open(base + ".svg", "w") as f:
            f.write(svg(w, h, body))
        subprocess.run(["rsvg-convert", "-w", str(w), "-h", str(h),
                        "-o", base + ".rgba.png", base + ".svg"], check=True)
        Image.open(base + ".rgba.png").convert("RGB").save(base + ".png", optimize=True)
        os.remove(base + ".rgba.png")
        os.remove(base + ".svg")
        print(base + ".png")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
