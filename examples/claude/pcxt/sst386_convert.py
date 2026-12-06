#!/usr/bin/env python3
# sst386_convert.py - downloads the 80386 single-step tests (SingleStepTests/
# 80386, real mode, recorded from a 386EX: https://github.com/SingleStepTests/
# 80386) and writes N tests of every instruction form in the text form
# cputest386.cpp reads:
#
#   python3 sst386_convert.py [N] [cache folder] > cputests386.txt
#   Scinc cputest386.cpp [cputests386.txt]
#
# N defaults to 100 per file (each has 100 to 2500); the downloads (941
# files, about 580 MB) are kept in the cache folder (default sst386/) as
# converted text, so a second run is quick.
#
# The files are in the suite's binary MOO format (chunks of a 4 letter id
# and a 32 bit length; https://github.com/dbalsom/moo, doc/moo_format_v1.md).
# A file is one opcode with its prefixes (6601: ADD with 32 bit operands,
# 676601 also 32 bit addresses, 0FBA.4: 0F BA /4).
#
# Text form, one test:
#   T file index flagmask name
#   E addr                       (when it raised an exception or interrupt:
#                                 where the flags were pushed)
#   I eax ebx ecx edx esi edi ebp esp cs ds es fs gs ss eip eflags
#   R n  addr byte ...           (the memory before)
#   F the same registers after
#   W n  addr byte ...           (the memory after: the bytes written)
# The flag mask is the CSV's f_umask (the flags the instruction leaves
# undefined, cleared) with the test's own RM32 mask. Each test is the
# instruction and a HLT after it (or where it jumped to), so the final EIP
# is one past that HLT. Tests on the suite's revocation list are left out.
import csv, gzip, io, os, struct, sys, urllib.error, urllib.request

BASE = "https://raw.githubusercontent.com/SingleStepTests/80386/main/"
DIR = BASE + "v1_ex_real_mode/"
N = int(sys.argv[1]) if len(sys.argv) > 1 else 100
CACHE = sys.argv[2] if len(sys.argv) > 2 else "sst386"
KEEP = max(N, 500)
# the RG32 order, and the order written here
MOO = ["cr0", "cr3", "eax", "ebx", "ecx", "edx", "esi", "edi", "ebp", "esp",
       "cs", "ds", "es", "fs", "gs", "ss", "eip", "eflags", "dr6", "dr7"]
OUT = ["eax", "ebx", "ecx", "edx", "esi", "edi", "ebp", "esp",
       "cs", "ds", "es", "fs", "gs", "ss", "eip", "eflags"]

os.makedirs(CACHE, exist_ok=True)


def cached(name, url):
    path = os.path.join(CACHE, name)
    if not os.path.exists(path):
        with urllib.request.urlopen(url) as r:
            open(path, "wb").write(r.read())
    return path


# the undefined flags of each opcode (and group extension)
umask = {}
for row in csv.DictReader(open(cached("80386.csv", BASE + "80386.csv"), newline="")):
    key = row["op"].upper()
    if row.get("ex", "") != "":
        key += "." + row["ex"]
    m = row.get("f_umask", "")
    if m:
        umask[key] = int(m, 16)
revoked = set(l.strip().lower() for l in open(cached("revocation_list.txt", BASE + "revocation_list.txt")) if l.strip())


def file_list():
    """the test files, from the repository's listing (kept in the cache)"""
    path = os.path.join(CACHE, "files.txt")
    if not os.path.exists(path):
        import json
        url = "https://api.github.com/repos/SingleStepTests/80386/contents/v1_ex_real_mode"
        with urllib.request.urlopen(url) as r:
            names = [x["name"] for x in json.load(r)]
        open(path, "w").write("\n".join(n[:-len(".MOO.gz")] for n in names if n.endswith(".MOO.gz")) + "\n")
    return [l.strip() for l in open(path) if l.strip()]


def chunks(b, p, end):
    while p + 8 <= end:
        t = b[p:p + 4].decode("ascii")
        n = struct.unpack_from("<I", b, p + 4)[0]
        yield t, p + 8, p + 8 + n
        p = p + 8 + n


def regs32(b, p):
    m = struct.unpack_from("<I", b, p)[0]
    p += 4
    r = {}
    for i in range(len(MOO)):
        if (m >> i) & 1:
            r[MOO[i]] = struct.unpack_from("<I", b, p)[0]
            p += 4
    return r


def ram(b, p):
    n = struct.unpack_from("<I", b, p)[0]
    return [struct.unpack_from("<IB", b, p + 4 + 5 * i) for i in range(n)]


def state(b, p, e):
    s = {"regs": {}, "ram": [], "rmsk": {}}
    for t, q, qe in chunks(b, p, e):
        if t == "RG32":
            s["regs"] = regs32(b, q)
        elif t == "RM32":
            s["rmsk"] = regs32(b, q)
        elif t == "RAM ":
            s["ram"] = ram(b, q)
    return s


def opkey(name):
    """the CSV's key of a file name: the prefixes 66 and 67 dropped"""
    k = name.upper()
    while k[:2] in ("66", "67") and len(k.split(".")[0]) > 2:
        k = k[2:]
    return k


def convert(name):
    """the first KEEP tests of a file, as text"""
    with urllib.request.urlopen(DIR + name + ".MOO.gz") as r:
        b = gzip.decompress(r.read())
    out = []
    # f_umask: the flags to compare (the undefined ones are 0)
    fmask = umask.get(opkey(name), 0xFFFF) | 0xFFFF0000
    kept = 0
    for t, p, e in chunks(b, 0, len(b)):
        if t == "RM32":
            fmask &= regs32(b, p).get("eflags", 0xFFFFFFFF)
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
        mask = fmask & d["FINA"]["rmsk"].get("eflags", 0xFFFFFFFF)
        tname = d["name"]
        if "excp" in d:
            tname += "  (int %d)" % d["excp"][0]
        out.append("T %s %d %d %s" % (name, idx, mask - (1 << 32) if mask >= 1 << 31 else mask, tname))
        if "excp" in d:
            out.append("E %d" % d["excp"][1])

        def s32(v):
            v &= 0xFFFFFFFF
            return v - (1 << 32) if v >= 1 << 31 else v

        out.append("I " + " ".join(str(s32(ini[r])) for r in OUT))
        out.append("R %d " % len(d["INIT"]["ram"]) + " ".join("%d %d" % x for x in d["INIT"]["ram"]))
        out.append("F " + " ".join(str(s32(fin[r])) for r in OUT))
        out.append("W %d " % len(d["FINA"]["ram"]) + " ".join("%d %d" % x for x in d["FINA"]["ram"]))
        kept += 1
    return out


for name in file_list():
    dst = os.path.join(CACHE, name + ".txt")
    if not os.path.exists(dst):
        sys.stderr.write(name + "\n")
        open(dst + ".tmp", "w").write("\n".join(convert(name)) + "\n")
        os.replace(dst + ".tmp", dst)
    tests = open(dst).read().split("\nT ")
    out = []
    for i, t in enumerate(tests[:N]):
        if not t.strip():
            continue
        out.append(t if i == 0 else "T " + t)
    sys.stdout.write("\n".join(x.rstrip("\n") for x in out) + "\n")
