"""The painted hands with the menu's purple glow in every size, and the pictures as an .ico (used by make.py)"""
import io, os, struct
from PIL import Image, ImageEnhance, ImageFilter
import paint
Q, PURPLE = 1024, (116, 0, 255)

def solid(a, col):
    im = Image.new('RGBA', a.size, col + (0,)); im.putalpha(a); return im

ART = {}
def load(FOLDER): ART.update({s: paint.painting(os.path.join(FOLDER, 'clasp_%s.png' % s), os.path.join(FOLDER, 'lines_%s.png' % s), brush, ink, width) for s, brush, ink, width in (('big', 3, .80, 1.6), ('small', 3, .9, 4), ('bare', 4, .9, 5))})

def draw(n, h=None):
    small = n <= 40 and not h; h = h or ART['bare' if n < 32 else 'small' if small else 'big']
    h = h.crop(h.getchannel('A').point(lambda v: 255 if v > 60 else 0).getbbox())
    k = Q * (.96 if n <= 32 else .92 if small else .86) / max(h.size); h = h.resize((round(h.width * k), round(h.height * k)), Image.LANCZOS)
    if small: a = h.getchannel('A'); h = ImageEnhance.Brightness(h.convert('RGB')).enhance(1.3 if n > 32 else 1.5 if n > 24 else 1.95).convert('RGBA'); h.putalpha(a)
    im = Image.new('RGBA', (Q, Q), (0, 0, 0, 0)); at = ((Q - h.width) // 2, (Q - h.height) // 2); mask = Image.new('L', (Q, Q), 0); mask.paste(h.getchannel('A'), at)
    wide = mask.filter(ImageFilter.MaxFilter(41)).filter(ImageFilter.GaussianBlur(30)); im.alpha_composite(solid(wide.point(lambda v: int(v * .75)), PURPLE))
    near = mask.filter(ImageFilter.MaxFilter(31)).filter(ImageFilter.GaussianBlur(13)); im.alpha_composite(solid(near.point(lambda v: int(v * .92)), PURPLE))
    edge = mask.filter(ImageFilter.GaussianBlur(Q / n * .5 if n < 128 else 6)).point(lambda v: min(255, max(0, v - 30) * 5)); im.alpha_composite(solid(edge, (10, 4, 20)))
    im.alpha_composite(h, at); return im.resize((n, n), Image.LANCZOS)

def ico(pics):
    blobs = []
    for n, p in pics:
        if n == 256: f = io.BytesIO(); p.save(f, 'PNG', optimize=True); blobs.append(f.getvalue()); continue
        r, g, b, a = p.transpose(Image.FLIP_TOP_BOTTOM).split()         # a plain 32-bit bitmap: every Windows tool reads it
        blobs.append(struct.pack('<IiiHHIIiiII', 40, n, 2 * n, 1, 32, 0, 0, 0, 0, 0, 0) + Image.merge('RGBA', (b, g, r, a)).tobytes() + bytes((n + 31) // 32 * 4 * n))
    out, at = struct.pack('<HHH', 0, 1, len(pics)), 6 + 16 * len(pics)
    for (n, _), x in zip(pics, blobs): out += struct.pack('<BBBBHHII', n % 256, n % 256, 0, 0, 1, 32, len(x), at); at += len(x)
    return out + b''.join(blobs)
