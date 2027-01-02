#!/usr/bin/env python3
"""Draws the letters of the word "Awakened" into port/host/awakened_letters.inc: python gen_awakened.py <capitals font .ttf> <out>
Only needed again to change the letters. Each one is a picture of its own, CAP lines from its top to its foot and PAD more on each side,
in 16 steps, packed as bytes: the step in the high half, how many pixels less one in the low half."""
import sys
from PIL import Image, ImageDraw, ImageFont
CAP, PAD, SS = 112, 6, 4
f = ImageFont.truetype(sys.argv[1], 1000)
f = ImageFont.truetype(sys.argv[1], round(CAP * SS * 1000 / -f.getbbox("E", anchor="ls")[1]))
out = ["/* made by port/tools/gen_awakened.py */", "#define AWK_CAP %d" % CAP, "#define AWK_PAD %d" % PAD]
table = []
for c in "AWKEND":
    adv = f.getlength(c) / SS
    w, h = int(adv + .999) + 2 * PAD, CAP + 2 * PAD
    im = Image.new("L", (w * SS, h * SS))
    ImageDraw.Draw(im).text((PAD * SS, (PAD + CAP) * SS), c, font=f, fill=255, anchor="ls")
    px = [min(15, (v + 8) // 17) for v in im.resize((w, h), Image.BOX).tobytes()]
    b, i = [], 0
    while i < len(px):
        n = 1
        while n < 16 and i + n < len(px) and px[i + n] == px[i]: n += 1
        b.append(px[i] << 4 | n - 1); i += n
    out.append("static const unsigned char awk_%s[] = {" % c.lower())
    out += ["    " + ",".join(map(str, b[k:k + 40])) + "," for k in range(0, len(b), 40)] + ["};"]
    table.append('    {awk_%s, %d, %.3ff},' % (c.lower(), w, adv))
out += ["static const struct { const unsigned char* data; int w; float advance; } awk_letter[6] = {   /* A W K E N D */"] + table + ["};"]
open(sys.argv[2], "w", newline="\n").write("\n".join(out) + "\n")
