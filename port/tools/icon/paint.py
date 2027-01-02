"""python paint.py <render> <lines> <out>: the render as a painting: brush-sized patches, deep blacks, ink lines (numpy, scipy, Pillow)"""
import sys, numpy as np
from PIL import Image
from scipy import ndimage as nd

def kuwahara(rgb, r):
    """every point takes the calmest of the eight patches around it"""
    lum = rgb @ np.array([.3, .59, .11]); y, x = np.mgrid[-r:r + 1, -r:r + 1]; ang = np.arctan2(y, x); d = np.hypot(x, y)
    num = np.zeros_like(rgb); den = np.zeros(lum.shape)
    for k in range(8):
        a = (ang - k * np.pi / 4 + np.pi) % (2 * np.pi) - np.pi
        w = np.exp(-d ** 2 / (2 * (r / 2) ** 2)) * (np.abs(a) < np.pi / 5) * (d <= r); w[r, r] = 1; w /= w.sum()
        f = lambda im: nd.convolve(im, w, mode='nearest')
        m = f(lum); v = np.maximum(f(lum ** 2) - m * m, 0); q = 1 / (1e-4 + v) ** 2
        num += np.dstack([f(rgb[..., c]) for c in range(3)]) * q[..., None]; den += q
    return num / den[..., None]

def painting(render, lines, brush=5, ink=1.0, width=3.0):
    im = np.asarray(Image.open(render).convert('RGBA')).astype(float) / 255; a = im[..., 3]
    k = im.shape[0] / 1024
    rgb = im[..., :3] * a[..., None] + (1 - a[..., None]) * .02
    rgb = kuwahara(rgb, max(2, round(brush * k)))
    l = rgb @ np.array([.3, .59, .11]); rgb = l[..., None] + (rgb - l[..., None]) * 1.22                  # richer colours
    rgb = np.clip(rgb, 0, 1); rgb = rgb * .55 + (rgb * rgb * (3 - 2 * rgb)) * .50                          # dark falls to black, light stays
    n = np.asarray(Image.open(lines).convert('RGBA')).astype(float) / 255
    n = np.dstack([nd.gaussian_filter(n[..., c] * (n[..., 3] if c < 3 else 1), .8 * k) for c in range(4)])
    g = sum(np.hypot(nd.sobel(n[..., c], 0), nd.sobel(n[..., c], 1)) for c in range(3))
    e = nd.grey_dilation(np.clip((g - .55) / .9, 0, 1), size=max(1, round(width * k))); e = nd.gaussian_filter(e, .9 * k)
    rgb = rgb * (1 - ink * .88 * np.clip(e, 0, 1))[..., None]
    return Image.fromarray((np.dstack([np.clip(rgb, 0, 1), a]) * 255).round().astype('uint8'), 'RGBA')

if __name__ == '__main__': painting(*sys.argv[1:3]).save(sys.argv[3])
