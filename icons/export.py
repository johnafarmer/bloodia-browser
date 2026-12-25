#!/usr/bin/env python3
"""Run icons/export.py with resvg and FFmpeg on PATH to rebuild both platforms.

Edit small.svg for 16–24 px, medium.svg for 32–64 px and the scalable Linux
SVG for 128 px and above. The symbolic icon is a separate single-color SVG.
"""

from pathlib import Path
from struct import pack
from subprocess import check_output

ROOT = Path(__file__).resolve().parent
THEME = ROOT / "linux/hicolor"
LARGE = THEME / "scalable/apps/bloodia.svg"


def render(size, face):
    # The 16px drawing includes one transparent pixel on every side.
    # Downsample the small curves for even strokes and keep the fine engraving at 128px.
    if size <= 24:
        source, width = ROOT / "small.svg", size * 8
    elif size <= 64:
        source, width = ROOT / "medium.svg", face * 8
    else:
        source, width = LARGE, 1024

    png = check_output(["resvg", "--width", str(width), source, "-c"])
    filters = f"scale={face}:{face}:flags=area,pad={size}:{size}:(ow-iw)/2:(oh-ih)/2:black@0"
    return check_output([
        "ffmpeg", "-v", "error", "-i", "pipe:0", "-vf", filters,
        "-f", "image2pipe", "-c:v", "png", "pipe:1",
    ], input=png)


def chunk(tag, data):
    # ICNS lengths include the four-byte type and four-byte length.
    return pack(">4sI", tag, len(data) + 8) + data


def argb(png):
    # The two small 1x slots use planar ARGB. Both sizes fit whole 128-byte
    # literal runs, so they need no compressor. Each count is stored minus one.
    raw = check_output([
        "ffmpeg", "-v", "error", "-i", "pipe:0", "-pix_fmt", "argb",
        "-f", "rawvideo", "pipe:1",
    ], input=png)
    # Core Graphics unpremultiplies these slots on decode.
    alpha = raw[0::4]
    planes = alpha + bytes(
        (component * a + 127) // 255
        for channel in (1, 2, 3)
        for component, a in zip(raw[channel::4], alpha)
    )
    return b"ARGB" + b"".join(b"\x7f" + planes[i:i + 128] for i in range(0, len(planes), 128))


def export():
    for size in (16, 24, 32, 48, 64, 128, 256, 512):
        folder = THEME / f"{size}x{size}/apps"
        folder.mkdir(parents=True, exist_ok=True)
        (folder / "bloodia.png").write_bytes(render(size, size))

    # A standalone ICNS includes transparent margins around its rounded face.
    # Align both edges to whole pixels on each canvas.
    faces = {16: 16, 32: 26, 64: 52, 128: 104, 256: 206, 512: 412, 1024: 824}
    icons = {size: render(size, face) for size, face in faces.items()}
    entries = []
    for points, regular, retina in [
        (16, b"ic04", b"ic11"),
        (32, b"ic05", b"ic12"),
        (128, b"ic07", b"ic13"),
        (256, b"ic08", b"ic14"),
        (512, b"ic09", b"ic10"),
    ]:
        image = icons[points]
        entries.append(chunk(regular, argb(image) if points <= 32 else image))
        entries.append(chunk(retina, icons[points * 2]))

    (ROOT / "mac").mkdir(exist_ok=True)
    (ROOT / "mac/Bloodia.icns").write_bytes(chunk(b"icns", b"".join(entries)))


if __name__ == "__main__":
    export()
