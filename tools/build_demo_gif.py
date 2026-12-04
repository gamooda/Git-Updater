from pathlib import Path
import sys
from PIL import Image

frame_dir = Path(sys.argv[1])
output = Path(sys.argv[2])
paths = sorted(frame_dir.glob("frame-*.png"))
if len(paths) != 6:
    raise SystemExit(f"Expected 6 demo frames, found {len(paths)}")

frames = []
for path in paths:
    image = Image.open(path).convert("RGB")
    width = 1024
    height = round(image.height * width / image.width)
    frames.append(image.resize((width, height), Image.Resampling.LANCZOS))

frames[0].save(
    output,
    format="GIF",
    save_all=True,
    append_images=frames[1:],
    duration=[900, 850, 1050, 950, 950, 1200],
    loop=0,
    optimize=True,
    disposal=2,
)
print(f"Created {output} ({output.stat().st_size} bytes)")
