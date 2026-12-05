#!/usr/bin/env python3
# sst286_convert.py - downloads the 80286 single-step tests (SingleStepTests/
# 80286, real mode: https://github.com/SingleStepTests/80286) and writes N
# tests of every instruction form in the text form cputest.cpp reads:
#
#   python3 sst286_convert.py [N] [cache folder] > cputests286.txt
#   Scinc cputest.cpp -286 cputests286.txt
#
# N defaults to 300 per file (each has 1000 to 5000, the first 1000 are
# kept); the downloads (326 files, about 600 MB) are kept in the cache
# folder (default sst286/) as converted text, so a second run is quick.
#
# The files are in the suite's binary MOO format (chunks of a 4 letter id
# and a 32 bit length; see https://github.com/dbalsom/moo). The text form is
# sst_convert.py's, with one more line when the instruction raised an
# exception or interrupt: "E addr", where it pushed the flags (masked like
# the flags register, as they may hold undefined flags).
#
# Each test is the instruction and a HLT after it (or at the place a jump or
# an interrupt went), so the final IP is one past that HLT. Tests on the
# suite's revocation list are left out.
import gzip, json, os, struct, sys, urllib.error, urllib.request

BASE = "https://raw.githubusercontent.com/SingleStepTests/80286/main/"
DIR = BASE + "v1_real_mode/"
N = int(sys.argv[1]) if len(sys.argv) > 1 else 300
CACHE = sys.argv[2] if len(sys.argv) > 2 else "sst286"
KEEP = max(N, 1000)
REGS = ["ax", "bx", "cx", "dx", "cs", "ss", "ds", "es", "sp", "bp", "si", "di", "ip", "flags"]
SKIP = ("prefix", "undefined", "fpu", "extension")

os.makedirs(CACHE, exist_ok=True)


def cached(name, url):
    path = os.path.join(CACHE, name)
    if not os.path.exists(path):
        with urllib.request.urlopen(url) as r:
            open(path, "wb").write(r.read())
    return path


meta = json.load(open(cached("metadata.json", DIR + "metadata.json")))["opcodes"]
revoked = set(l.strip().lower() for l in open(cached("revocation_list.txt", BASE + "revocation_list.txt")) if l.strip())

files = []
for op, m in sorted(meta.items()):
    if "reg" in m:
        for reg, mr in sorted(m["reg"].items()):
            files.append((op + "." + reg, mr))
    else:
        files.append((op, m))


def chunks(b, p, end):
    while p + 8 <= end:
        t = b[p:p + 4].decode("ascii")
        n = struct.unpack_from("<I", b, p + 4)[0]
        yield t, p + 8, p + 8 + n
        p = p + 8 + n


def regs(b, p):
    m = struct.unpack_from("<H", b, p)[0]
    p += 2
    r = {}
    for i in range(14):
        if (m >> i) & 1:
            r[REGS[i]] = struct.unpack_from("<H", b, p)[0]
            p += 2
    return r


def ram(b, p):
    n = struct.unpack_from("<I", b, p)[0]
    return [struct.unpack_from("<IB", b, p + 4 + 5 * i) for i in range(n)]


def state(b, p, e):
    s = {"regs": {}, "ram": [], "rmsk": {}}
    for t, q, qe in chunks(b, p, e):
        if t == "REGS":
            s["regs"] = regs(b, q)
        elif t == "RMSK":
            s["rmsk"] = regs(b, q)
        elif t == "RAM ":
            s["ram"] = ram(b, q)
    return s


def fetch(name):
    with urllib.request.urlopen(DIR + name + ".MOO.gz") as r:
        return gzip.decompress(r.read())


def convert(name, m):
    """the first KEEP tests of a file, as text"""
    try:
        b = fetch(name)
    except urllib.error.HTTPError:
        # 8F, C6 and C7 (one valid reg) have a file for the whole opcode,
        # kept as the .0 one; the 0F opcodes have no real mode tests
        if not name.endswith(".0"):
            raise
        b = fetch(name[:-2])
    out = []
    fmask = m.get("flags-mask", 65535)
    kept = 0
    for t, p, e in chunks(b, 0, len(b)):
        if t == "RMSK":
            fmask &= regs(b, p).get("flags", 65535)
        if t != "TEST" or kept >= KEEP:
            continue
        idx = struct.unpack_from("<I", b, p)[0]
        d = {}
        for u, q, qe in chunks(b, p + 4, e):
            if u == "NAME":
                n = struct.unpack_from("<I", b, q)[0]
                d["name"] = b[q + 4:q + 4 + n].decode("ascii", "replace")
            elif u in ("INIT", "FINA"):
                d[u] = state(b, q, qe)
            elif u == "EXCP":
                d["excp"] = struct.unpack_from("<BI", b, q)
            elif u == "HASH":
                d["hash"] = b[q:q + 20].hex()
        if d.get("hash") in revoked:
            continue
        ini = d["INIT"]["regs"]
        fin = dict(ini)
        fin.update(d["FINA"]["regs"])
        mask = fmask & d["FINA"]["rmsk"].get("flags", 65535)
        tname = d["name"]
        if "excp" in d:
            tname += "  (int %d)" % d["excp"][0]
        out.append("T %s %d %d %s" % (name, idx, mask, tname))
        if "excp" in d:
            out.append("E %d" % d["excp"][1])
        out.append("I " + " ".join(str(ini[r]) for r in REGS))
        out.append("R %d " % len(d["INIT"]["ram"]) + " ".join("%d %d" % x for x in d["INIT"]["ram"]))
        out.append("F " + " ".join(str(fin[r]) for r in REGS))
        out.append("W %d " % len(d["FINA"]["ram"]) + " ".join("%d %d" % x for x in d["FINA"]["ram"]))
        kept += 1
    return out


for name, m in files:
    if m.get("status") in SKIP:
        continue
    dst = os.path.join(CACHE, name + ".txt")
    if not os.path.exists(dst):
        print("downloading", name, file=sys.stderr, flush=True)
        try:
            lines = convert(name, m)
        except urllib.error.HTTPError:
            print("  no tests for", name, file=sys.stderr)
            lines = []
        open(dst, "w").write("\n".join(lines) + ("\n" if lines else ""))
    lines = open(dst).read().split("\n")
    # N tests: a test is the lines from one T to the next
    n = 0
    for l in lines:
        if l.startswith("T "):
            n += 1
            if n > N:
                break
        if l:
            print(l)
