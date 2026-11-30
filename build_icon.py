from pathlib import Path

from PIL import Image, ImageDraw


ROOT = Path(__file__).resolve().parent
ASSET_DIR = ROOT / "assets"
ASSET_DIR.mkdir(parents=True, exist_ok=True)

SCALE = 4
SIZE = 256
canvas = Image.new("RGBA", (SIZE * SCALE, SIZE * SCALE), (0, 0, 0, 0))
draw = ImageDraw.Draw(canvas)


def point(value):
    return int(round(value * SCALE))


def box(values):
    return tuple(point(value) for value in values)


draw.rounded_rectangle(box((8, 8, 248, 248)), radius=point(57), fill="#0d1117", outline="#30363d", width=point(5))
line = "#e6edf3"
green = "#3fb950"
draw.line([(point(89), point(67)), (point(89), point(189))], fill=line, width=point(17))\ndraw.line([(point(89), point(126)), (point(165), point(75))], fill=line, width=point(17))
draw.ellipse(box((67, 45, 111, 89)), fill=green, outline="#0d1117", width=point(5))
draw.ellipse(box((67, 167, 111, 211)), fill=line, outline="#0d1117", width=point(5))
draw.ellipse(box((143, 53, 187, 97)), fill=green, outline="#0d1117", width=point(5))
draw.ellipse(box((80, 117, 98, 135)), fill="#0d1117")

image = canvas.resize((SIZE, SIZE), Image.Resampling.LANCZOS)
image.save(ASSET_DIR / "app.png")
image.save(
    ASSET_DIR / "app.ico",
    format="ICO",
    sizes=[(256, 256), (128, 128), (64, 64), (48, 48), (32, 32), (16, 16)]
)
