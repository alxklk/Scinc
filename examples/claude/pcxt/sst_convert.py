#!/usr/bin/env python3
# sst_convert.py - downloads the 8088 single-step tests (SingleStepTests/8088,
# v2: https://github.com/SingleStepTests/8088) and writes N tests of every
# opcode in the text form cputest.cpp reads:
#
#   python3 sst_convert.py [N] [cache folder] > cputests.txt
#
# N defaults to 300 per opcode file (each has 10000); the downloads (about
# 330 files, 1.5 GB unpacked) are kept in the cache folder (default sst/) as
# the converted text, so a second run is quick. Every test is five lines:
#   T <file> <idx> <flags mask> <name>
#   I ax bx cx dx cs ss ds es sp bp si di ip flags      (registers before)
#   R n addr val ...                                     (memory before)
#   F ax ... flags                                       (registers after)
#   W n addr val ...                                     (memory after)
# The flags mask (from the suite's metadata.json) leaves out the flags the
# instruction leaves undefined. Prefixes, undefined opcodes and FPU escapes
# are skipped.
import gzip, json, os, sys, urllib.error, urllib.request

BASE = "https://raw.githubusercontent.com/SingleStepTests/8088/main/v2/"
N = int(sys.argv[1]) if len(sys.argv) > 1 else 300
CACHE = sys.argv[2] if len(sys.argv) > 2 else "sst"
REGS = ["ax", "bx", "cx", "dx", "cs", "ss", "ds", "es", "sp", "bp", "si", "di", "ip", "flags"]
SKIP = ("prefix", "undefined", "fpu")

os.makedirs(CACHE, exist_ok=True)
mpath = os.path.join(CACHE, "metadata.json")
if not os.path.exists(mpath):
    with urllib.request.urlopen(BASE + "metadata.json") as r:
        open(mpath, "wb").write(r.read())
meta = json.load(open(mpath))["opcodes"]

# the test files: one per opcode, or one per reg field of a group opcode
files = []
for op, m in sorted(meta.items()):
    if "reg" in m:
        for reg, mr in sorted(m["reg"].items()):
            files.append((op + "." + reg, mr))
    else:
        files.append((op, m))

def fetch(name):
    with urllib.request.urlopen(BASE + name + ".json.gz") as r:
        return json.loads(gzip.decompress(r.read()))

for name, m in files:
    if m.get("status") in SKIP:
        continue
    dst = os.path.join(CACHE, name + ".txt")
    if not os.path.exists(dst):
        print("downloading", name, file=sys.stderr, flush=True)
        try:
            data = fetch(name)
        except urllib.error.HTTPError as e:
            data = None
            # 8F, C6 and C7 (one valid reg) have a file for the whole
            # opcode, kept as the .0 one; no tests for 0F (POP CS), 9B (WAIT)
            # and F4 (HLT)
            if name.endswith(".0"):
                try:
                    data = fetch(name[:-2])
                except urllib.error.HTTPError:
                    pass
            if data is None:
                print("  no tests:", e, file=sys.stderr)
                continue
        mask = m.get("flags-mask", 65535)
        step = max(1, len(data) // N)
        out = []
        for t in data[::step][:N]:
            i = t["initial"]
            f = t["final"]
            fr = dict(i["regs"])
            fr.update(f["regs"])
            out.append("T %s %d %d %s" % (name, t["idx"], mask, t["name"]))
            out.append("I " + " ".join(str(i["regs"][r]) for r in REGS))
            out.append("R %d " % len(i["ram"]) + " ".join("%d %d" % (a, v) for a, v in i["ram"]))
            out.append("F " + " ".join(str(fr[r]) for r in REGS))
            out.append("W %d " % len(f["ram"]) + " ".join("%d %d" % (a, v) for a, v in f["ram"]))
        open(dst, "w").write("\n".join(out) + "\n")
    sys.stdout.write(open(dst).read())
