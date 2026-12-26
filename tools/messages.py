"""Draws the port's own messages (gyroscope, photos) into vita/messages.bin, which recomp/gl_renderer.cpp shows.

Usage: python tools/messages.py [font.ttf]   (needs Pillow; Arial Rounded MT Bold from Windows by default)
Only needed to change a text: the file is already in the repository.
"""
import pathlib, sys
from PIL import Image, ImageDraw, ImageFont

# One under the other. Same order as Message in recomp/gl_renderer.h.
MESSAGES = ["Gyroscope : désactivé", "Gyroscope : pendant le zoom", "Gyroscope : toujours actif", "Photo ajoutée à la galerie",
            "Aucune photo à enregistrer ici", "La photo n’a pas pu être enregistrée",
            *("Select   Gyroscope : " + mode for mode in ("désactivé", "pendant le zoom", "toujours actif"))]

font = ImageFont.truetype(sys.argv[1] if len(sys.argv) > 1 else "C:/Windows/Fonts/ARLRDBD.TTF", 24)
texts = Image.new("RGB", (640, 56 * len(MESSAGES)), "#22262a")
draw = ImageDraw.Draw(texts)
for i, message in enumerate(MESSAGES):
    draw.rectangle((0, i * 56, 639, i * 56 + 55), outline="white", width=3)
    draw.text((320, i * 56 + 28), message, font=font, fill="white", anchor="mm")
texts = texts.quantize(palette=texts.quantize(256, kmeans=2), dither=Image.Dither.FLOYDSTEINBERG)
# 256 colours (RGBA), then a byte per pixel.
colours = (texts.getpalette("RGB") + [0] * 768)[:768]
data = bytes(v for i in range(256) for v in (*colours[i * 3:i * 3 + 3], 255)) + texts.tobytes()
(pathlib.Path(__file__).resolve().parent.parent / "vita/messages.bin").write_bytes(data)
