"""The order of the game's variables in the 64-bit program (build_pc.py, build_unix.py)."""
import re


def natural_order(t):
    """t: a file in clang's own text form. Some of the game's code reaches one global from another, side by side as declared. For x86-64
    clang starts every array of 16 bytes and more at a multiple of 16; here every global starts at a multiple of what its largest member
    needs, as in the structs that describe several globals as one block. The first of a GC_ORDERED group starts at a multiple of 16, so the
    whole group lies as its struct does."""
    types = {q.group(1): q.group(2) for q in re.finditer(r"^(%[\w.$]+|%\"[^\"]*\") = type (.*)$", t, re.M)}
    known = {}

    def need(ty):
        if ty not in known:
            known[ty] = 1           # a struct holds itself only through a pointer
            names = re.findall(r"%[\w.$]+|%\"[^\"]*\"", ty)
            plain = re.sub(r"%[\w.$]+|%\"[^\"]*\"", " ", ty)
            if plain.strip().startswith("<{"):      # packed: a start value whose parts clang laid out itself
                known[ty] = 8 if re.search(r"\b(?:ptr|i64|double)\b", plain) else 4
            else:
                own = [{"ptr": 8, "i64": 8, "double": 8, "i32": 4, "float": 4, "i16": 2, "i8": 1}[x]
                       for x in re.findall(r"\b(ptr|i64|double|i32|float|i16|i8)\b", plain)]
                known[ty] = max(own + [need(types.get(x, "ptr")) for x in names] + [1])
        return known[ty]

    out = []
    for line in t.split("\n"):
        if line.startswith("@") and re.search(r", align \d+", line):
            g = re.search(r" (?:global|constant) ((?:\[\d+ x )*(?:%[\w.$]+|%\"[^\"]*\"|<?\{.*?\}>?|\w+))", line)
            group = re.search(r'section "\.(?:bss|data)\$\w*?(\d\d)"', line)
            old = int(re.search(r", align (\d+)", line).group(1))
            n = min(old, need(g.group(1))) if g and old == 16 else old
            if group:
                n = 16 if group.group(1) == "01" else max(n, 4)
            line = re.sub(r", align \d+", ", align %d" % n, line)
        elif " align 16" in line and " alloca " not in line and not line.startswith("@"):
            line = re.sub(r"\balign 16\b", "align 1", line)
        out.append(line)
    return "\n".join(out)
