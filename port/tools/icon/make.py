"""Makes the game's icon, two gauntlets clasping hands before a sword, an axe and a morningstar: port/assets/gauntlet_dl.ico. Our own models and painting; nothing comes from the disc.
python make.py <blender program> [folder for the renders, kept]      needs numpy, scipy and Pillow; about a minute"""
import os, subprocess, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__))
PORT = os.path.join(HERE, '..', '..')
sys.path.insert(0, HERE)


def main(blender, folder=None):
    folder = os.path.abspath(folder or tempfile.mkdtemp()); jobs = []
    for name, size, samples, more in (('clasp_big', 1280, 32, ['big']), ('clasp_small', 720, 24, ['small']), ('clasp_bare', 640, 24, ['small', 'bare']),
                                      ('lines_big', 1280, 6, ['big', 'pass=lines']), ('lines_small', 720, 6, ['small', 'pass=lines']), ('lines_bare', 640, 6, ['small', 'bare', 'pass=lines'])):
        f = os.path.join(folder, name + '.png')
        if not os.path.exists(f):
            jobs.append((f, subprocess.Popen([blender, '-b', '-t', '6' if name == 'clasp_big' else '3', '-P', os.path.join(HERE, 'clasp.py'), '--', 'blue', 'teal', f, str(size), str(samples), 'hands=1.22'] + more, stdout=subprocess.DEVNULL)))
    for f, j in jobs:
        if j.wait() or not os.path.exists(f): sys.exit('no ' + f)
    import icon
    icon.load(folder)
    with open(os.path.join(PORT, 'assets', 'gauntlet_dl.ico'), 'wb') as f: f.write(icon.ico([(n, icon.draw(n)) for n in (16, 20, 24, 32, 40, 48, 64, 128, 256)]))
    print('icon made')


if __name__ == '__main__': main(*sys.argv[1:3])
