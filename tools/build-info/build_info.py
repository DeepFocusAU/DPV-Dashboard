"""Run by PlatformIO before each build. Two jobs:

1. Writes dpv_build.h: the board, build and version for lib/DpvWifi, and the default Wi-Fi network from
   secrets.ini, which git ignores. See secrets.example.ini.
2. Adds the ota target, which loads the firmware over Wi-Fi once Wi-Fi is on:
       pio run -e adafruit_20_lora -t ota
       pio run -d sender -e cuda_12s -t ota --upload-port 192.168.1.57
"""
import configparser
import subprocess
import sys
import urllib.error
import urllib.request
from pathlib import Path

Import("env")  # noqa: F821

project = Path(env["PROJECT_DIR"])  # noqa: F821
root = next(p for p in (project, *project.parents) if (p / "lib/DpvWifi").is_dir())
KEYS = ("wifi_ssid", "wifi_password", "page_password")


def secrets():
    for path in (root / "secrets.ini", Path.home() / "dpv-secrets.ini"):
        if path.exists():
            parser = configparser.ConfigParser(interpolation=None, inline_comment_prefixes=None)
            parser.read(path, encoding="utf-8")
            return [parser.get("secrets", key, fallback="").strip() for key in KEYS], path
    return [""] * len(KEYS), None


def version():
    try:
        run = subprocess.run(["git", "describe", "--always", "--dirty=+", "--exclude=*"], cwd=root, capture_output=True, text=True)
        return run.stdout.strip() or "unknown"
    except OSError:
        return "unknown"


def c_text(text):  # In octal, so any character is safe in the source
    return '"' + "".join(chr(b) if chr(b).isalnum() and b < 128 else f"\\{b:03o}" for b in text.encode()) + '"'


(ssid, password, page), source = secrets()
if page and not 8 <= len(page) <= 16:
    sys.exit(f"{source}: page_password must be 8 to 16 characters")
values = {
    "DPV_BOARD": env.GetProjectOption("custom_board_name"),  # noqa: F821
    "DPV_BUILD": env["PIOENV"],  # noqa: F821
    "DPV_VERSION": version(),
}
lines = ["// Made by tools/build-info/build_info.py. May hold a Wi-Fi password: don't share it."]
lines += [f'#define {name} "{value}"' for name, value in values.items()]
lines += [f"#define {name} {c_text(value)}" for name, value in
          (("DPV_WIFI_SSID", ssid), ("DPV_WIFI_PASSWORD", password), ("DPV_PAGE_PASSWORD", page))]
text = "\n".join(lines) + "\n"
folder = Path(env.subst("$BUILD_DIR"))  # noqa: F821
folder.mkdir(parents=True, exist_ok=True)
target = folder / "dpv_build.h"
if not target.exists() or target.read_text(encoding="ascii") != text:  # Unchanged, nothing is compiled again
    target.write_text(text, encoding="ascii")
env.Append(CPPPATH=[str(folder)])  # noqa: F821
print(f"Firmware {values['DPV_BUILD']} {values['DPV_VERSION']} for {values['DPV_BOARD']}. "
      + (f"Default Wi-Fi from {source.name}" if ssid else "No default Wi-Fi: see secrets.example.ini"))


def load(target, source, env):
    address = env.subst("$UPLOAD_PORT")
    if not address and values["DPV_BOARD"].startswith("handset"):
        address = "dpv-handset.local"
    if not address:
        sys.exit("Add --upload-port with the address on the sender's screen")
    if not page:
        sys.exit("Put the page password shown on the board's screen in secrets.ini, as page_password")
    data = Path(str(source[0])).read_bytes()
    print(f"Sending {len(data)} bytes to {address}")
    request = urllib.request.Request(f"http://{address}/api/firmware", data, {
        "X-DPV-Password": page, "Content-Type": "application/octet-stream"}, method="POST")
    try:
        # Straight to the board, never through a proxy
        with urllib.request.build_opener(urllib.request.ProxyHandler({})).open(request, timeout=60) as reply:
            print(reply.read().decode())
    except urllib.error.HTTPError as error:
        sys.exit(f"Not loaded: {error.read().decode()}")
    except OSError as error:
        sys.exit(f"Not loaded: {error}. Is Wi-Fi on, and is {address} its address?")


env.AddCustomTarget("ota", "$BUILD_DIR/firmware.bin", load, title="Load over Wi-Fi",  # noqa: F821
                    description="Load the firmware over Wi-Fi", always_build=True)
