"""Tests the display interface on a PC and saves screenshots of every page.

Usage: python run.py <output folder>     (needs: pip install ziglang pillow)
"""
import subprocess
import sys
from pathlib import Path
from PIL import Image

root = Path(__file__).resolve().parents[2]
out = Path(sys.argv[1]).resolve()
out.mkdir(parents=True, exist_ok=True)
exe = out / "ui_test.exe"
libs = [root / "lib" / n for n in ("DpvTelemetry", "DpvSim", "DpvApp", "DpvAttitude", "DpvUi", "DpvLora", "DpvWifi")]
sources = [str(p) for lib in libs for p in lib.glob("*.cpp")]
subprocess.run([sys.executable, "-m", "ziglang", "c++", "-std=c++17", "-O1", "-Wall", "-Wextra",
                "-fsanitize=undefined", "-fsanitize-trap=undefined", *[f"-I{l}" for l in libs],
                str(root / "tools/ui-preview/ui_test.cpp"), *sources, "-o", str(exe)], check=True)
result = subprocess.run([str(exe), str(out)])
shots = [Image.open(p) for p in sorted(out.glob("*.ppm"))]
for p, img in zip(sorted(out.glob("*.ppm")), shots):
    img.save(p.with_suffix(".png"))
sheet = Image.new("RGB", (2 * 660 + 10, (len(shots) + 1) // 2 * 490 + 10), (90, 90, 90))
for i, img in enumerate(shots):
    sheet.paste(img.resize((640, 480), Image.NEAREST), (10 + i % 2 * 660, 10 + i // 2 * 490))
sheet.save(out / "all.png")
sys.exit(result.returncode)
