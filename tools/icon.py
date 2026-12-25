"""The Track Edit icon: the profile in a clay circle with a white arrow pointing right. Run after make_tile.py."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter

import art

S = 8
n = 64 * S
tile = art.tile_art()
head = tile.crop((0, 0, 190, 280))
head = head.resize((int(190 * n / 280 * 0.92), int(n * 0.92)), Image.LANCZOS)
im = Image.new("RGB", (n, n), (150, 88, 70))
im.paste(head, (0, int(n * 0.04)))
arrow = [(x * S, y * S) for x, y in ((17, 28), (34, 28), (34, 19), (50, 32), (34, 45), (34, 36), (17, 36))]
glow = Image.new("L", (n, n), 0)
ImageDraw.Draw(glow).polygon(arrow, fill=230)
ImageDraw.Draw(glow).line(arrow + arrow[:1], fill=230, width=4 * S)
im.paste((40, 20, 16), (0, 0), glow.filter(ImageFilter.GaussianBlur(2 * S)))
ImageDraw.Draw(im).polygon(arrow, fill=(255, 255, 255))
mask = Image.new("L", (n, n), 0)
ImageDraw.Draw(mask).ellipse([0, 0, n - 1, n - 1], fill=255)
im.putalpha(mask)
im.resize((64, 64), Image.LANCZOS).save(Path(__file__).resolve().parents[1] / "browser_images/trackedit.png")
