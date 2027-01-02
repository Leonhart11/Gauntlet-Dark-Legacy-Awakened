"""Build the native PC version of Gauntlet Dark Legacy (64-bit Windows) from this repository's source.

The GameCube build (configure.py, ninja) is not touched: this compiles the game's own source with clang for
x86_64-w64-mingw32, defines PLATFORM_PC (and NON_MATCHING), leaves out the Nintendo SDK and CodeWarrior runtime
sources and links port/sdk in their place.

usage: python port/build_pc.py [--toolchain <llvm-mingw folder>] [-j N] [--clean] [--need-lobby]
  --toolchain  llvm-mingw (with the x86_64 target); default: $GDL_LLVM_MINGW
  --need-lobby stop when the match list's address and key are not there (for a release).
Stored pointers take 8 bytes (PC_PTR8), where the GameCube's took 4.
The three pictures and fonts of main.dol are not built in: port/host/host.c reads them at the start from the player's own copy,
so the program holds no game data. The match list's address and key are built in, from a file outside the repository (lobby_header).
Output: build/pc/gauntlet_dl.exe; objects in build/pc/obj (only changed files are rebuilt); errors in
build/pc/build.log."""
import argparse, concurrent.futures, hashlib, json, os, re, shutil, subprocess, sys, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))   # setup.ps1 runs this with python -I, which leaves it out
import var_order

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
OUT = os.path.join(ROOT, "build", "pc")
GAME_DIRS = ["src/code", "src/gc", "src/shell3d", "src/zlib"]
PORT_DIRS = ["port/sdk", "port/host"]
CXX_AS_C = {"src/code/mb/mb_blit.c", "src/code/mb/mb_stats.c"}   # .c units the original compiled as C++ (configure.py)

DEFINES = ["-DPLATFORM_PC", "-DNON_MATCHING", "-DBUILD_VERSION=0", "-DVERSION_GUNE5D", "-DNDEBUG=1", "-DPC_PTR8"]
# close to CodeWarrior's behaviour: signed char (-char signed), no strict aliasing, wrapping ints, no fused multiply-add
FLAGS = ["-O1", "-g", "-fno-omit-frame-pointer", "-fsigned-char", "-fno-strict-aliasing", "-fwrapv", "-ffp-contract=off", "-fms-extensions",
         "-ferror-limit=20",
         # CodeWarrior accepted these mismatches; newer clang makes them errors
         "-Wno-error=incompatible-pointer-types", "-Wno-error=incompatible-function-pointer-types", "-Wno-error=int-conversion", "-include", "pc_prelude.h"]

# these go over every corner of every model, often several times a frame: worth more of the compiler's time. The flags above keep
# the results the same to the last bit
FAST = {"src/code/mb/pb_objregs.cpp", "port/sdk/gx.c", "port/sdk/mtx.c", "port/host/gfx_gl.c",
        # and these for every node of the scene, or every sample of the sound (compared with -O1 bit for bit)
        "src/code/fakeps2/fakelib.c", "src/code/game/mathfunc.c", "src/code/mb/ml_fmath.c", "port/sdk/audio.c"}


def warnings(src):
    """our own files are compiled with warnings; the original game's code is the way its first compiler took it"""
    return ["-Wall"] if src.startswith("port/") else ["-w"]


def level(src):
    return "-O2" if src in FAST else "-O1"


def sources():
    out = []
    for d in GAME_DIRS + PORT_DIRS:
        full = os.path.join(ROOT, d)
        for base, _, files in os.walk(full):
            for f in files:
                if f.endswith((".c", ".cpp")):
                    out.append(os.path.relpath(os.path.join(base, f), ROOT).replace("\\", "/"))
    return sorted(out)


def tool(tc, name):
    p = os.path.join(tc, "bin", "x86_64-w64-mingw32-" + name)
    return p + ".exe" if os.name == "nt" else p


def needs_build(src, obj, dep):
    if not os.path.exists(obj) or not os.path.exists(dep):
        return True
    t = os.path.getmtime(obj)
    if max(os.path.getmtime(f) for f in (__file__, var_order.__file__)) > t:   # the flags and defines are in this file
        return True
    with open(dep) as f:
        text = f.read().replace("\\\n", " ")
    if ": " not in text:   # ": " so a drive letter (C:) is not taken for the end of the target
        return True
    for path in re.split(r"(?<!\\)\s+", text.split(": ", 1)[1].strip()):   # a space in a path is written "\ "
        path = os.path.join(ROOT, path.replace("\\ ", " "))
        if not os.path.exists(path) or os.path.getmtime(path) > t:
            return True
    return False


def lobby_header(inc):
    """include/lobby_secret.h: the match list's address and this game's access key, masked (port/host/lobby_game.h undoes it). They
    come from the file named in GDL_LOBBY_KEYS, else recomp-online/keys/gdl.json beside the repository, and must never be in the
    repository. Without the file the header is empty and the game has no match list (LobbyUrl in online.ini still sets one). For a
    lobby of your own (recomp-online's server) the file is {"url": "https://..."}, with "use" and "keys" when that lobby has access
    keys. Returns the key's number, 0 without one."""
    path = os.environ.get("GDL_LOBBY_KEYS") or os.path.join(ROOT, "..", "recomp-online", "keys", "gdl.json")
    text, use = "/* no match list in this build */\n", 0
    if os.path.exists(path):
        with open(path, encoding="utf-8-sig") as f:
            d = json.load(f)
        use = int(d.get("use", 0))
        plain = bytes.fromhex(d["keys"][str(use)]) if use else bytes(32)
        if len(plain) != 32 or use < 0:
            sys.exit("the access key in %s is not 32 bytes" % os.path.basename(path))
        plain += d["url"].encode("ascii") + b"\0" + d.get("reports", "").encode("ascii") + b"\0"      # reports: the crash reports' server, once there is one
        x = seed = int.from_bytes(hashlib.sha256(b"mask" + plain).digest()[:4], "little") | 1
        masked = []
        for b in plain:
            x ^= x << 13 & 0xFFFFFFFF
            x ^= x >> 17
            x ^= x << 5 & 0xFFFFFFFF
            masked.append(b ^ x >> 11 & 255)
        text = ("#define LOBBY_SECRET_ID %d\n#define LOBBY_SECRET_N %d\n#define LOBBY_SECRET_SEED 0x%08Xu\nstatic const unsigned char s_lobby_secret[] = {%s};\n"
                % (use, len(masked), seed, ",".join(map(str, masked))))
    header = os.path.join(inc, "lobby_secret.h")
    if not os.path.exists(header) or open(header).read() != text:   # left alone when it is the same
        with open(header, "w") as f:
            f.write(text)
    return use


def icon(tc):
    """the program's icon as something to link (gfx_gl.c takes number 1 for the window), or None: a game without its icon is
    better than a setup that stops there"""
    if not os.path.exists(os.path.join(ROOT, "port", "assets", "gauntlet_dl.ico")):
        print("no icon: port/assets/gauntlet_dl.ico is missing")
        return None
    out = os.path.relpath(OUT, ROOT).replace("\\", "/")     # relative names: see the link below
    with open(os.path.join(OUT, "icon.rc"), "w") as f:
        f.write('1 ICON "port/assets/gauntlet_dl.ico"\n')
    try:
        r = subprocess.run([tool(tc, "windres"), "-O", "coff", "-o", out + "/icon.o", out + "/icon.rc"], cwd=ROOT, capture_output=True, text=True)
        error = r.stderr.strip() or "windres stopped with %d" % r.returncode if r.returncode else None
    except OSError as e:
        error = str(e)
    if error:
        print("no icon: " + error.splitlines()[0])
        return None
    return out + "/icon.o"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--toolchain", default=os.environ.get("GDL_LLVM_MINGW"))
    ap.add_argument("--need-lobby", action="store_true")
    ap.add_argument("--dol", help=argparse.SUPPRESS)       # not needed any more; setups and scripts from before still give it
    ap.add_argument("-j", type=int, default=os.cpu_count() or 4)
    ap.add_argument("--clean", action="store_true")
    a = ap.parse_args()
    if not a.toolchain or not os.path.exists(tool(a.toolchain, "clang")):
        sys.exit("llvm-mingw with the x86_64 target not found: pass --toolchain or set GDL_LLVM_MINGW")
    if a.clean and os.path.exists(OUT):
        shutil.rmtree(OUT)
    inc = os.path.join(OUT, "include")
    os.makedirs(os.path.join(inc, "assets"), exist_ok=True)
    for asset in ("static_model", "static_anim", "default_font"):        # filled in at the start (host.c)
        path = os.path.join(inc, "assets", asset + ".inc")
        if not os.path.exists(path) or os.path.getsize(path):            # (builds before held the disc's bytes here)
            open(path, "w").close()
    lobby = lobby_header(inc)
    if a.need_lobby and not lobby:
        sys.exit("the match list's address and key are missing (recomp-online/keys/gdl.json or GDL_LOBBY_KEYS)")
    with open(os.path.join(ROOT, "port", "version.txt")) as f:
        text = '#define GAME_VERSION "%s"\n' % re.sub(r"[^\w.+-]", "", f.read())
    header = os.path.join(inc, "game_version.h")
    if not os.path.exists(header) or open(header).read() != text:   # left alone when it is the same, so nothing is rebuilt
        with open(header, "w") as f:
            f.write(text)
    objdir = os.path.join(OUT, "obj")
    os.makedirs(objdir, exist_ok=True)
    kind = os.path.join(objdir, "pointers-8")
    if not os.path.exists(kind):       # build/pc held objects of the older programs before
        shutil.rmtree(objdir)
        os.makedirs(objdir)
        open(kind, "w").close()
    # objects from before the header lists included include/ (-MMD left it out) are all rebuilt once
    stamp = os.path.join(objdir, "deps-v2")
    if not os.path.exists(stamp):
        for f in os.listdir(objdir):
            if f.endswith(".d"):
                os.remove(os.path.join(objdir, f))
        open(stamp, "w").close()
    cc, cxx = tool(a.toolchain, "clang"), tool(a.toolchain, "clang++")
    incs = ["-I" + os.path.join(ROOT, "port", "include"), "-I" + inc, "-idirafter", os.path.join(ROOT, "include"),
            "-idirafter", ROOT]        # launcher/src/hdpack.c: the downloads, shared with the launcher (port/host/download.c)

    def job(src):
        obj = os.path.join(objdir, src.replace("/", "_") + ".o")
        dep = obj[:-2] + ".d"
        if not needs_build(os.path.join(ROOT, src), obj, dep):
            return src, obj, None, ""
        cpp = src.endswith(".cpp") or src in CXX_AS_C
        cmd = ([cxx, "-std=gnu++11", "-fno-exceptions", "-fno-rtti"] + (["-x", "c++"] if src.endswith(".c") else [])
               if cpp else [cc, "-std=gnu99"])
        ir = obj[:-2] + ".ll"      # by way of clang's own text form, where var_order can sort out the game's variables
        r = subprocess.run(cmd + ["-S", "-emit-llvm", "-Xclang", "-disable-llvm-passes", "-fno-discard-value-names", "-MD", "-MF", dep, "-MT", "obj"] + FLAGS + warnings(src) + DEFINES + incs + [src, "-o", ir],
                           cwd=ROOT, capture_output=True, text=True)
        said = r.stderr
        if r.returncode == 0:
            if src.startswith("src/"):
                with open(ir, encoding="utf-8", newline="") as h:
                    text = var_order.natural_order(h.read())
                with open(ir, "w", encoding="utf-8", newline="") as h:
                    h.write(text)
            r = subprocess.run([cc, "-c", level(src), "-w", ir, "-o", obj], cwd=ROOT, capture_output=True, text=True)
            os.remove(ir)
        return src, obj, (r.stderr or "failed") if r.returncode else None, said

    t0 = time.time()
    srcs = sources()
    with concurrent.futures.ThreadPoolExecutor(a.j) as ex:
        results = list(ex.map(job, srcs))
    failed = [(s, e) for s, _, e, _ in results if e]
    warned = [(s, w) for s, _, e, w in results if w and not e]
    log = open(os.path.join(OUT, "build.log"), "w")
    for s, e in failed:
        log.write("== %s\n%s\n" % (s, e))
    for s, w in warned:
        log.write("== %s (warnings)\n%s\n" % (s, w))
    if failed:
        log.close()
        print("compile failed: %d of %d files (details in %s/build.log)" % (len(failed), len(srcs), os.path.relpath(OUT, ROOT)))
        for s, e in failed[:5]:
            first = next((l for l in e.splitlines() if "error" in l), e.splitlines()[0] if e else "")
            print("  " + first[:200])
        sys.exit(1)
    exe = os.path.join(OUT, "gauntlet_dl.exe")
    # relative names: Windows takes 32767 characters in all, and in a deep folder 170 full ones are more
    res = icon(a.toolchain)
    r = subprocess.run([cxx, "-o", exe] + [os.path.relpath(o, ROOT) for _, o, _, _ in results] + ([res] if res else []) + ["-static", "-mwindows", "-lwinmm", "-lopengl32", "-lgdi32", "-lole32", "-lshell32", "-luuid", "-lwindowscodecs", "-lws2_32", "-lwinhttp",
                        # CodeWarrior kept string literals writable and the game writes into some (psx2.c fed_upper)
                        "-Xlinker", "-Xlink=-section:.rdata,RW", "-Wl,-Map=" + exe[:-4] + ".map"],
                       cwd=ROOT, capture_output=True, text=True)
    log.write(r.stderr)
    log.close()
    if r.returncode:
        print("link failed (details in %s/build.log)" % os.path.relpath(OUT, ROOT))
        print("\n".join(r.stderr.splitlines()[:5]))
        sys.exit(1)
    if warned:
        print("warnings in %s (details in %s/build.log)" % (", ".join(s for s, _ in warned), os.path.relpath(OUT, ROOT)))
    # the button prompt pictures (port/tools/gen_prompt_art.py) go beside the program
    art = os.path.join(ROOT, "port", "assets", "prompts.png")
    if os.path.exists(art):
        shutil.copyfile(art, os.path.join(OUT, "prompts.png"))
    print("built %s (%d files, %.1f s), %s" % (os.path.relpath(exe, ROOT), len(srcs), time.time() - t0, "match list with key %d" % lobby if lobby else "no key for the match list"))


if __name__ == "__main__":
    main()
