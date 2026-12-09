"""Thumbnails of the secondary screens of the status display, for the Display tab.

Compiles scripts/display_thumbnails/render_thumbnails.cpp with the host C++ compiler against
lib/DisplayCore, so the pictures come from the firmware layouts, and writes them as 1-bit PNG
data URIs into a marked block of data/www/bundle.css (.display-thumb-<screen>).

Run from the project root after a layout change, then python scripts/embed_web.py:
    python scripts/display_thumbnails.py
"""
import base64
import glob
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CORE = os.path.join(ROOT, "lib", "DisplayCore", "src")
RENDERER = os.path.join(ROOT, "scripts", "display_thumbnails", "render_thumbnails.cpp")
CSS = os.path.join(ROOT, "data", "www", "bundle.css")
BEGIN = "/* display-thumbs:begin */\n"
END = "/* display-thumbs:end */\n"
WIDTH, HEIGHT = 128, 64
ON_COLOUR = (220, 236, 255)  # lit OLED pixel


def _chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)


def png_1bit(rows):
    """PNG of 64 rows of 16 bytes (1 bit a pixel, high bit first): black and the lit colour."""
    header = struct.pack(">IIBBBBB", WIDTH, HEIGHT, 1, 3, 0, 0, 0)
    palette = bytes((0, 0, 0)) + bytes(ON_COLOUR)
    raw = b"".join(b"\x00" + row for row in rows)
    return (b"\x89PNG\r\n\x1a\n" + _chunk(b"IHDR", header) + _chunk(b"PLTE", palette) +
            _chunk(b"IDAT", zlib.compress(raw, 9)) + _chunk(b"IEND", b""))


def parse_frames(text):
    """Frames printed by the renderer: a name line, then 64 hex rows."""
    lines = [line.strip() for line in text.splitlines() if line.strip()]
    frames = {}
    for start in range(0, len(lines), HEIGHT + 1):
        frames[lines[start]] = [bytes.fromhex(row) for row in lines[start + 1:start + 1 + HEIGHT]]
    return frames


def css_rules(frames):
    out = []
    for name, rows in frames.items():
        data = base64.b64encode(png_1bit(rows)).decode("ascii")
        out.append(".display-thumb-%s { background-image: url(data:image/png;base64,%s); }\n" % (name, data))
    return "".join(out)


def replace_block(css, rules):
    block = BEGIN + rules + END
    if BEGIN in css and END in css:
        head, rest = css.split(BEGIN, 1)
        return head + block + rest.split(END, 1)[1]
    return css + block


def _compiler():
    for name in (os.environ.get("CXX"), "c++", "g++", "clang++"):
        if name and shutil.which(name):
            return name
    sys.exit("No C++ compiler found: install GCC or Clang (README, \"Native unit tests\")")


def render():
    sources = [RENDERER] + sorted(glob.glob(os.path.join(CORE, "*.cpp")))
    with tempfile.TemporaryDirectory() as tmp:
        exe = os.path.join(tmp, "render_thumbnails")
        subprocess.check_call([_compiler(), "-std=c++17", "-O1", "-I", CORE, "-o", exe] + sources)
        return subprocess.check_output([exe]).decode("ascii")


def main():
    rules = css_rules(parse_frames(render()))
    with open(CSS, encoding="utf-8", newline="") as f:
        css = f.read()
    with open(CSS, "w", encoding="utf-8", newline="") as f:
        f.write(replace_block(css, rules))
    print("Wrote %d thumbnails to %s" % (rules.count("\n"), os.path.relpath(CSS, ROOT)))


if __name__ == "__main__":
    main()
