# Stand-ins for the button pictures Companion sends, for test_deck: python3 keys.py OUTDIR
import os, sys
from PIL import Image, ImageDraw, ImageFont
out = sys.argv[1]; os.makedirs(out, exist_ok=True)
names = "CAM 1|CAM 2|CAM 3|CAM 4|BLACK|LOWER\nTHIRD|LOGO|REC|STREAM|MUTE\nALL|PLAY|STOP|NEXT|PREV".split("|")
fills = ["#c00000", "#006000", "#202020", "#202020", "#000000", "#0040a0", "#0040a0", "#c00000", "#603090", "#a06000", "#006000", "#202020", "#202020", "#202020"]
font = ImageFont.load_default(20)
for i, name in enumerate(names):
    im = Image.new("RGB", (92, 92), fills[i]); d = ImageDraw.Draw(im)
    d.multiline_text((46, 46), name, fill="white", font=font, anchor="mm", align="center")
    c = (8 * i + 100, 255 - 8 * i, 60)
    for x in (0, 88):
        for y in (0, 88): d.rectangle((x, y, x + 3, y + 3), fill=c)
    # Different kinds of PNG: truecolour, with alpha, with a palette
    im = [im, im.convert("RGBA"), im.convert("P", palette=Image.ADAPTIVE)][i % 3] if i % 3 != 2 else im.quantize(256)
    im.save(f"{out}/{i}.png")
