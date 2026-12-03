from pathlib import Path

from PIL import Image
from PySide6.QtCore import QByteArray, QRectF, Qt
from PySide6.QtGui import QColor, QImage, QPainter, QPen
from PySide6.QtSvg import QSvgRenderer

from git_updater.icons import PATHS


ROOT = Path(__file__).resolve().parent
ASSET_DIR = ROOT / "assets"
ASSET_DIR.mkdir(parents=True, exist_ok=True)

SCALE = 4
SIZE = 256
canvas = QImage(SIZE * SCALE, SIZE * SCALE, QImage.Format.Format_ARGB32_Premultiplied)
canvas.fill(Qt.GlobalColor.transparent)

svg = (
    '<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24" '
    'fill="none" stroke="#ffffff" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">'
    + PATHS["github"]
    + "</svg>"
)
renderer = QSvgRenderer(QByteArray(svg.encode("utf-8")))

painter = QPainter(canvas)
painter.setRenderHint(QPainter.RenderHint.Antialiasing)
painter.setRenderHint(QPainter.RenderHint.SmoothPixmapTransform)
painter.setBrush(QColor("#238636"))
painter.setPen(QPen(QColor("#2ea043"), 4 * SCALE))
painter.drawRoundedRect(QRectF(8 * SCALE, 8 * SCALE, 240 * SCALE, 240 * SCALE), 57 * SCALE, 57 * SCALE)
renderer.render(painter, QRectF(52 * SCALE, 52 * SCALE, 152 * SCALE, 152 * SCALE))
painter.end()

png_path = ASSET_DIR / "app.png"
ico_path = ASSET_DIR / "app.ico"
canvas.save(str(png_path), "PNG")
Image.open(png_path).convert("RGBA").save(
    ico_path,
    format="ICO",
    sizes=[(256, 256), (128, 128), (64, 64), (48, 48), (32, 32), (24, 24), (16, 16)],
)
