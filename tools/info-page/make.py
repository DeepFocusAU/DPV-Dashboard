"""Makes the pictures of the info page (docs/info.md) from the firmware's own screen code.

Usage: python make.py     (needs: pip install ziglang pillow)

Run it again after a change to the handset's pages, and look at the callouts, as they point at fixed places.
"""
import subprocess
import sys
import tempfile
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

root = Path(__file__).resolve().parents[2]
out = root / "docs" / "info"
out.mkdir(parents=True, exist_ok=True)

BACK, WHITE, SOFT, BLUE, AMBER, LINE = "#161b22", "#ffffff", "#b6c2cf", "#68b8ff", "#ffb000", "#8b98a5"


def font(size):
    return ImageFont.load_default(size)


def wrapped(draw, text, width, size):
    lines = [""]
    for word in text.split():
        longer = (lines[-1] + " " + word).strip()
        if draw.textlength(longer, font(size)) <= width or not lines[-1]:
            lines[-1] = longer
        else:
            lines.append(word)
    return lines


def note(draw, x, y, width, title, text, right=False, size=25):
    """A title with an explanation under it. Returns the y below it."""
    for line, colour in [(l, BLUE) for l in wrapped(draw, title, width, size)] + [(l, SOFT) for l in wrapped(draw, text, width, size - 4)]:
        s = size if colour == BLUE else size - 4
        draw.text((x + width - draw.textlength(line, font(s)) if right else x, y), line, colour, font(s))
        y += s + 7
    return y


def annotated(shots, name, picture, left, right, above=(), below=()):
    """Callouts are (x, y on the 320x240 screen, where to put the note, title, text). Where is y beside the screen,
    or x above and below it, on this picture's own scale."""
    scale, side = 3, 360
    top = 135 if above else 40
    bottom = 150 if below else 40
    img = Image.new("RGB", (2 * side + 320 * scale, top + 240 * scale + bottom), BACK)
    draw = ImageDraw.Draw(img)
    screen = Image.open(shots / f"{picture}.png").resize((320 * scale, 240 * scale), Image.NEAREST)
    img.paste(screen, (side, top))
    draw.rectangle((side - 3, top - 3, side + 320 * scale + 2, top + 240 * scale + 2), outline="#3d4854", width=3)

    def pointer(points):
        draw.line(points, BACK, 9)
        draw.line(points, LINE, 3)
        x, y = points[-1]
        draw.ellipse((x - 9, y - 9, x + 9, y + 9), fill=AMBER, outline=BACK, width=3)

    for x, y, at, title, text in left:
        pointer([(side - 22, top + at + 16), (side - 8, top + at + 16), (side + x * scale, top + y * scale)])
        note(draw, 24, top + at, side - 60, title, text, right=True)
    for x, y, at, title, text in right:
        edge = side + 320 * scale
        pointer([(edge + 22, top + at + 16), (edge + 8, top + at + 16), (side + x * scale, top + y * scale)])
        note(draw, edge + 34, top + at, side - 58, title, text)
    for x, y, at, title, text in above:
        pointer([(side + x * scale, top - 22), (side + x * scale, top + y * scale)])
        note(draw, at, 16, 440, title, text)
    for x, y, at, title, text in below:
        pointer([(side + x * scale, top + 240 * scale + 22), (side + x * scale, top + y * scale)])
        note(draw, at, top + 240 * scale + 30, 620, title, text)
    img.save(out / f"{name}.png", optimize=True)


def sheet(shots, name, pictures, columns=3):
    """Screens in a grid, each with a caption. A picture is (file, title, text)."""
    w, h, gap, caption = 480, 360, 28, 122
    rows = (len(pictures) + columns - 1) // columns
    img = Image.new("RGB", (gap + columns * (w + gap), gap + rows * (h + caption)), BACK)
    draw = ImageDraw.Draw(img)
    for i, (picture, title, text) in enumerate(pictures):
        x, y = gap + i % columns * (w + gap), gap + i // columns * (h + caption)
        img.paste(Image.open(shots / f"{picture}.png").resize((w, h), Image.LANCZOS), (x, y))
        draw.rectangle((x - 2, y - 2, x + w + 1, y + h + 1), outline="#3d4854", width=2)
        note(draw, x, y + h + 10, w, title, text, size=24)
    img.save(out / f"{name}.png", optimize=True)


SCENES = {
    "surface": ("Main page, at the surface", "Surface pressure in mbar in place of depth, until 0.9 m."),
    "descent": ("Main page, going down", "Depth and bottom time start. The bar leans with the DPV: red left, green right."),
    "compass": ("Compass page", "The rose turns, and the heading is in the middle."),
    "lock": ("Heading locked", "The arrow shows which way to turn, and how far."),
    "attitude": ("Attitude page", "Roll and pitch as on an aircraft's horizon."),
    "power": ("DPV power page", "Range at cruise, and at full speed (AT MAX)."),
    "surfacing": ("Back at the surface", "Under 0.5 m bottom time stops, and surface time counts in green."),
    "low": ("DPV battery low", "At 10% or less the percentage turns red as well."),
}


def simulated_dive(work):
    exe = work / "simulation.exe"
    libs = [root / "lib" / n for n in ("DpvTelemetry", "DpvSim", "DpvApp", "DpvUi")]
    subprocess.run([sys.executable, "-m", "ziglang", "c++", "-std=c++17", "-O1", *[f"-I{l}" for l in libs],
                    f"-I{root / 'lib' / 'DpvWifi'}", str(root / "tools/info-page/simulation.cpp"),
                    *[str(p) for l in libs for p in l.glob("*.cpp")], "-o", str(exe)], check=True)
    scenes = subprocess.run([str(exe), str(work / "frames.rgb")], check=True, capture_output=True, text=True).stdout.split("\n")[:-1]
    data = (work / "frames.rgb").read_bytes()
    size = 320 * 240 * 3
    frames = []
    for i, line in enumerate(scenes):
        scene, button = line.split()
        title, text = SCENES[scene]
        img = Image.new("RGB", (640, 610), BACK)
        img.paste(Image.frombytes("RGB", (320, 240), data[i * size:(i + 1) * size]).resize((640, 480), Image.NEAREST), (0, 0))
        draw = ImageDraw.Draw(img)
        note(draw, 16, 490, 470, title, text, size=25)
        draw.text((500, 494), "SIMULATED", AMBER, font(20))
        for n, label in enumerate(("NEXT", "SELECT")):
            box = (500, 524 + n * 40, 624, 556 + n * 40)
            on = button == label
            draw.rounded_rectangle(box, 8, fill=AMBER if on else None, outline=AMBER if on else "#3d4854", width=2)
            draw.text((562, box[1] + 16), label, "black" if on else LINE, font(18), anchor="mm")
        frames.append(img)
    # One set of colours for all frames keeps the file small and stops it flickering
    samples = Image.new("RGB", (640 * 4, 610 * 4))
    for n in range(16):
        samples.paste(frames[n * (len(frames) - 1) // 15], (n % 4 * 640, n // 4 * 610))
    palette = samples.quantize(128, dither=Image.Dither.NONE)
    frames = [f.quantize(palette=palette, dither=Image.Dither.NONE) for f in frames]
    frames[0].save(out / "simulated-dive.gif", save_all=True, append_images=frames[1:], duration=120, loop=0, optimize=False)


with tempfile.TemporaryDirectory() as folder:
    work = Path(folder)
    simulated_dive(work)
    if len(sys.argv) > 1:
        shots = Path(sys.argv[1])  # Already made with ui-preview/run.py
    else:
        shots = work
        subprocess.run([sys.executable, str(root / "tools/ui-preview/run.py"), str(shots)], check=True)

    annotated(shots, "main", "p-main-turn-right",
        left=[
            (10, 58, 60, "Depth", "Metres or feet. At the surface it shows air pressure in mbar."),
            (24, 101, 245, "Compass strip", "The red line is where the DPV points."),
            (17, 160, 405, "Motor power", "Percent of the DPV's max watts, worked out from volts and amps."),
            (30, 228, 610, "DPV battery", "Green, amber, then red, by thirds. At 10% the figure turns red too."),
        ],
        right=[
            (312, 62, 60, "Bottom time", "Shearwater's rules: starts at 0.9 m, stops at 0.5 m."),
            (206, 89, 242, "Locked heading", "A yellow mark. An arrow at the end of the strip if out of view."),
            (314, 165, 395, "Heading", "Corrected for tilt. The locked heading is above it."),
            (311, 203, 540, "Way to turn", "Arrow and degrees back to the locked heading."),
        ],
        above=[
            (135, 12, 500, "DPV signal", "Bars, as on a phone. None lit means lost."),
            (206, 12, 965, "Handset battery", "From its own battery input."),
        ],
        below=[(126, 170, 500, "Roll and pitch bar", "Leans with the DPV. White when level, red rolled left, green rolled right. The amber dot is level.")])
    annotated(shots, "compass", "f-compass-turn-right",
        left=[
            (8, 18, 10, "Depth", ""),
            (6, 62, 130, "Locked heading", "SELECT locks where you point now. Press it again to clear."),
            (8, 224, 620, "Handset battery", ""),
        ],
        right=[
            (312, 18, 10, "Bottom time", ""),
            (204, 41, 150, "Locked mark", "The yellow dot on the rose."),
            (247, 148, 380, "Rose", "North is red. The figure in the middle is your heading."),
            (312, 224, 600, "Water temperature", "From the depth sensor."),
        ],
        below=[(171, 184, 560, "Way to turn", "Arrow and degrees. Changes to ON COURSE in green when you are back on it.")])
    annotated(shots, "attitude", "2-attitude",
        left=[
            (104, 24, 10, "Roll pointer", "Against the marks on the dial's edge."),
            (60, 60, 160, "Horizon", "Moves as in an aircraft: blue is up, brown is down."),
            (50, 93, 330, "The DPV", "Amber marks stay still. The horizon moves behind them."),
            (30, 199, 570, "Compass strip", "The same as on the main page."),
        ],
        right=[
            (312, 40, 80, "Depth, time, heading", "The three figures to dive by stay in view."),
        ],
        above=[(137, 55, 760, "Pitch marks", "10 degrees apart.")])
    annotated(shots, "power", "u-power",
        left=[
            (12, 55, 50, "Range left", "At cruise, from the Wh left and Wh per 100 m."),
            (10, 132, 290, "Volts, amps, watts", "Measured by the sender in the DPV."),
            (10, 194, 500, "Wh left and used", "Left needs the battery capacity. Used is counted by the sender."),
        ],
        right=[
            (312, 60, 60, "Water temperature", ""),
            (312, 194, 440, "Range at max", "The same Wh left, but at full speed. Needs cruise and max watts."),
        ])
    sheet(shots, "settings", [
        ("zt-default-3", "Choose a DPV", "36 DPVs by maker and model. Fills in the battery and range figures."),
        ("zt-default-5", "Your own figures", "Wh per 100 m, cruise and max watts, for single and doubles."),
        ("zv-zero-lift", "Attitude zero", "Hold level, then lift the nose. It finds level and forward by itself."),
        ("zr-radio-setting", "Radio range", "Normal or long. The handset tells the sender to change too."),
        ("zr-radio", "LoRa test page", "Signal strength, noise margin, and share of readings heard."),
        ("w-home", "Wi-Fi page address", "Load firmware and change settings from a browser."),
    ])
    sheet(shots, "alarms", [
        ("b-main-no-signal", "DPV signal lost", "Old DPV figures are removed, never left on screen."),
        ("zd-lost-in-dive", "Depth sensor lost", "No made up depth. Bottom time keeps counting."),
        ("6-main-low-battery", "DPV battery low", "At 10% or less the figure is red."),
        ("zf-L", "Pack not connected", "The sensor works, but reads under 10 V."),
        ("zf-E", "Sensor not answering", "The sender is heard, but can't measure."),
        ("zs-main-after", "After a dive", "Surface pressure, and time at the surface in green."),
    ])
