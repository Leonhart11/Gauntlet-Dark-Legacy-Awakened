"""Before a Windows program goes into a release: nothing of the disc in it, no readable key or address of the match list, no name of
this PC. package.ps1 runs it.
usage: python port/tools/check_exe.py <program> [more programs]"""
import json, os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "port"))
import extract_static


def main():
    with open(os.path.join(ROOT, "orig", "GUNE5D", "sys", "main.dol"), "rb") as f:
        dol = f.read()
    parts = {}
    for name, (at, size) in extract_static.symbols().items():
        data = extract_static.dol_read(dol, at, size)
        parts[name] = [p for p in (data[i:i + 32] for i in range(0, size - 32, 32)) if len(set(p)) > 8]
    if sum(map(len, parts.values())) < 10000:
        sys.exit("the disc's data to compare with is missing")
    with open(os.environ.get("GDL_LOBBY_KEYS") or os.path.join(ROOT, "..", "recomp-online", "keys", "gdl.json"), encoding="utf-8-sig") as f:
        lobby = json.load(f)
    host = lobby["url"].split("://")[1].split("/")[0]
    words = {"the match list's address": host.encode(), "the match list's address (wide)": host.encode("utf-16le")}
    if lobby.get("reports"):
        host = lobby["reports"].split("://")[1].split("/")[0]
        words.update({"the crash reports' address": host.encode(), "the crash reports' address (wide)": host.encode("utf-16le")})
    for key in lobby["keys"].values():
        words.update({"an access key": bytes.fromhex(key), "an access key as text": key.encode()})
    for n, w in (("this PC's name", os.environ.get("COMPUTERNAME")), ("a user folder", ":\\Users\\"), ("a user folder", ":/Users/"), ("the repository's folder", ROOT)):
        if w:
            words.update({n + " " + w: w.encode(), n + " (wide) " + w: w.encode("utf-16le")})
    bad = []
    for path in sys.argv[1:]:
        with open(path, "rb") as f:
            exe = f.read()
        bad += ["%s holds %s" % (os.path.basename(path), n) for n, w in words.items() if w in exe]
        bad += ["%s holds %s of the disc" % (os.path.basename(path), n) for n, pieces in parts.items() if any(p in exe for p in pieces)]
    if bad:
        sys.exit("must not be in a release: " + "; ".join(bad))
    print("clean: " + ", ".join(map(os.path.basename, sys.argv[1:])))


if __name__ == "__main__":
    main()
