"""The match list's address and key for a Mac package that was built elsewhere (GitHub's Macs), so that they never leave this PC.
The Mac builds with a stand-in of a fixed size; here its bytes are replaced and the checksums of the app's ad-hoc signature that
cover them are written anew. No Mac is needed for that, and nothing else in the package changes.

usage: python3 port/tools/mac_key.py --stand-in FILE            before the build: writes the file for GDL_LOBBY_KEYS
       python  port/tools/mac_key.py IN.zip OUT.zip [--keys FILE]     puts the real ones in (else recomp-online/keys/gdl.json)
       python  port/tools/mac_key.py --check IN.zip             only looks: every checksum of the signature, stand-in or not"""
import argparse, base64, hashlib, json, os, struct, sys, zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SIZE = 160                                  # key, address, 0, the crash reports' address, 0, then zeros
STAND_IN = {"url": "https://" + "x" * 118, "use": 1, "keys": {"1": hashlib.sha256(b"stand-in").hexdigest()}}
GAME, LAUNCHER = "Contents/Resources/program/gauntlet_dl", "Contents/MacOS/GauntletLauncher"
SEAL = "Contents/_CodeSignature/CodeResources"
HASHES = {1: (hashlib.sha1, 20), 2: (hashlib.sha256, 32), 3: (hashlib.sha256, 20)}


def plain(d):
    """as build_pc.py's lobby_header puts them together"""
    p = bytes.fromhex(d["keys"][str(d["use"])]) + d["url"].encode("ascii") + b"\0" + d.get("reports", "").encode("ascii") + b"\0"
    if len(p) > SIZE:
        sys.exit("the addresses are too long for the stand-in's %d bytes" % SIZE)
    return p + bytes(SIZE - len(p))


def mask(p):
    """the bytes that lobby_header's mask gives for the stand-in: its seed is in the program and stays"""
    x, out = int.from_bytes(hashlib.sha256(b"mask" + p).digest()[:4], "little") | 1, bytearray()
    for _ in p:
        x ^= x << 13 & 0xFFFFFFFF
        x ^= x >> 17
        x ^= x << 5 & 0xFFFFFFFF
        out.append(x >> 11 & 255)
    return bytes(out)


def xor(a, b):
    return bytes(x ^ y for x, y in zip(a, b))


def find(d, what, at, end):
    found, p = [], d.find(what, at, end)
    while p >= 0:
        found.append(p)
        p = d.find(what, p + 1, end)
    return found


def slices(d):
    if d[:4] != b"\xca\xfe\xba\xbe":
        sys.exit("not a program for both kinds of Mac")
    return [struct.unpack(">IIIII", d[8 + 20 * i:28 + 20 * i])[2:4] for i in range(struct.unpack(">I", d[4:8])[0])]


def directories(d, at):
    """the signature's lists of checksums of one part: where, kind of checksum, first one, how many, bytes covered, page size"""
    if d[at:at + 4] != b"\xcf\xfa\xed\xfe":
        sys.exit("not a 64-bit Mac program")
    found, p = [], at + 32
    for _ in range(struct.unpack("<I", d[at + 16:at + 20])[0]):
        cmd, size, off = struct.unpack("<III", d[p:p + 12])
        if cmd == 0x1D:
            blob = at + off
            if d[blob:blob + 4] != b"\xfa\xde\x0c\xc0":
                sys.exit("the signature is not what it should be")
            for i in range(struct.unpack(">I", d[blob + 8:blob + 12])[0]):
                c = blob + struct.unpack(">I", d[blob + 16 + 8 * i:blob + 20 + 8 * i])[0]
                if d[c:c + 4] == b"\xfa\xde\x0c\x02":
                    first, _, special, count, limit = struct.unpack(">IIIII", d[c + 16:c + 36])
                    found.append((c, d[c + 37], c + first, special, count, limit, 1 << d[c + 39]))
        p += size
    if not found:
        sys.exit("a program without a signature")
    return found


def pages(d, write):
    """every page's checksum in the signature: compared, or written anew. How many differed"""
    wrong = 0
    for at, _ in slices(d):
        for _, kind, first, _, count, limit, page in directories(d, at):
            make, size = HASHES[kind]
            for n in range(count):
                h = make(d[at + n * page:at + min(limit, (n + 1) * page)]).digest()[:size]
                if d[first + n * size:first + (n + 1) * size] != h:
                    wrong += 1
                    if write:
                        d[first + n * size:first + (n + 1) * size] = h
    return wrong


def seal(d, data, write):
    """the launcher's signature also holds the checksum of the list of the app's files (its special place 3)"""
    wrong = 0
    for at, _ in slices(d):
        for _, kind, first, special, _, _, _ in directories(d, at):
            make, size = HASHES[kind]
            if special < 3:
                sys.exit("the launcher's signature doesn't cover the app's files")
            h, p = make(data).digest()[:size], first - 3 * size
            if d[p:p + size] != h:
                wrong += 1
                if write:
                    d[p:p + size] = h
    return wrong


def listed(text, before, after):
    """the game program's two checksums in the list of the app's files"""
    n = 0
    for make in (hashlib.sha1, hashlib.sha256):
        old, new = (base64.b64encode(make(x).digest()) for x in (before, after))
        n += text.count(old)
        text = text.replace(old, new)
    return text, n


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--stand-in")
    ap.add_argument("--check")
    ap.add_argument("--keys", default=os.environ.get("GDL_LOBBY_KEYS") or os.path.join(ROOT, "..", "recomp-online", "keys", "gdl.json"))
    ap.add_argument("zips", nargs="*")
    a = ap.parse_args()
    if a.stand_in:
        with open(a.stand_in, "w") as f:
            json.dump(STAND_IN, f)
        return
    if bool(a.check) == (len(a.zips) == 2):
        ap.error("IN.zip OUT.zip, or --check IN.zip")
    with zipfile.ZipFile(a.check or a.zips[0]) as z:
        entries = [(i, z.read(i)) for i in z.infolist()]

    def index(end):
        at = [n for n, (i, _) in enumerate(entries) if i.filename.endswith(".app/" + end)]
        if len(at) != 1:
            sys.exit("the package has no " + end)
        return at[0]
    ig, il, ic = index(GAME), index(LAUNCHER), index(SEAL)
    before, text = entries[ig][1], entries[ic][1]
    game, launcher = bytearray(before), bytearray(entries[il][1])
    if pages(game, False) or pages(launcher, False) or seal(launcher, text, False) or not listed(text, before, before)[1]:
        sys.exit("the package's signature is not whole")
    old = plain(STAND_IN)
    m = mask(old)
    places = [find(before, xor(old, m), at, at + size) for at, size in slices(before)]
    if a.check:
        print("signature whole; stand-in for the match list: %s" % ", ".join(str(len(p)) for p in places))
        return
    if not all(places):
        sys.exit("not every part of the game program has the stand-in: was it built with GDL_LOBBY_KEYS from --stand-in?")
    with open(a.keys, encoding="utf-8-sig") as f:
        real = json.load(f)
    if real["use"] != STAND_IN["use"]:
        sys.exit("the key in use has another number than the stand-in: change it there and build again")
    new = xor(plain(real), m)
    for p in sum(places, []):
        game[p:p + SIZE] = new
    pages(game, True)
    text, n = listed(text, before, bytes(game))
    seal(launcher, text, True)
    if pages(game, False) or pages(launcher, False) or seal(launcher, text, False) or not n:
        sys.exit("the signature could not be written")
    for at, data in ((ig, bytes(game)), (il, bytes(launcher)), (ic, text)):
        entries[at] = (entries[at][0], data)
    if os.path.exists(a.zips[1]):
        sys.exit(a.zips[1] + " already exists")
    with zipfile.ZipFile(a.zips[1], "w", zipfile.ZIP_DEFLATED) as z:
        for i, data in entries:
            i.flag_bits &= ~8
            z.writestr(i, data, compress_type=i.compress_type)
    print("%s: match list put in at %d places, signature whole" % (os.path.basename(a.zips[1]), len(sum(places, []))))


if __name__ == "__main__":
    main()
