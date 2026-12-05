#!/usr/bin/env python3
"""Prototype: rewrite Scinc's generated JS (one function per basic block,
called through code[reg_ip]()) into one function per region (the blocks of
a Scinc function), each a for(;;) switch(ip) loop with ip, memint32 and
reg_sp4 in locals. Sequential flow falls through to the next case.
Mechanical only: no analysis of stack slots, calls still go through the
dispatcher. See report_js_backend.md.

Usage: js_regions_proto.py prog.cpp.js prog.R.js   (then: node prog.R.js)

Function starts are guessed from CALL targets, start_addr and nret_addr,
so a region may hold more than one Scinc function, or a function called
only through a pointer may share its caller's region; every block can
still be entered through code[], so this costs speed, not correctness.
It is a measuring tool, not a backend: the real change belongs in
DoJS (scinc-lang/JSGen.h), which knows where functions start."""
import re
import sys

src = open(sys.argv[1]).read()
start = src.index("var code=[]\n")
end = src.index("var SC_progName=")
pre, codepart, post = src[:start], src[start:end], src[end:]

blocks = []  # (index, body)
for m in re.finditer(r"code\[(\d+)\]=function\(\)\{\n(.*?)\n\}\n", codepart, re.S):
    blocks.append((int(m.group(1)), m.group(2)))
n = len(blocks)
assert [b[0] for b in blocks] == list(range(n)), "blocks not consecutive"

entries = {0, n}
for _, body in blocks:
    for m in re.finditer(r"regs\.push\((\d+)\);reg_ip=(\d+);", body):
        entries.add(int(m.group(2)))
m = re.search(r"let start_addr=(\d+)", post)
entries.add(int(m.group(1)))
m = re.search(r"let nret_addr=(\d+)", post)
entries.add(int(m.group(1)))
entries = sorted(e for e in entries if e <= n)

BUDGET = 1024


def rewrite(body):
    b = body.replace("memint32[", "m[")
    b = b.replace("reg_sp4=reg_sp>>2", "sp4=reg_sp4=reg_sp>>2")
    b = re.sub(r"\breg_sp4\b(?!=reg_sp)", "sp4", b)
    b = re.sub(r"\breg_ip=", "ip=", b)
    assert "reg_ip" not in b, b
    # natives: the runtime may read reg_ip (to resume after a suspend) and grow memory
    b = re.sub(r"(SC_N\d+\(\);)", r"reg_ip=ip;\1m=memint32;", b)
    b = b.replace("SC_nativePtrs[-funcPtr]();", "reg_ip=ip;SC_nativePtrs[-funcPtr]();m=memint32;")
    return b


out = ["var code=[]\n"]
for r in range(len(entries) - 1):
    lo, hi = entries[r], entries[r + 1] - 1
    if lo > hi:
        continue
    f = [f"function R{lo}(){{\n let m=memint32, sp4=reg_sp4, ip=reg_ip, budget={BUDGET};\n for(;;){{\n  switch(ip){{"]
    for k in range(lo, hi + 1):
        body = rewrite(blocks[k][1])
        f.append(f"  case {k}:\n{body}")
        # leave the loop when ip left the region or the runtime must look
        if k < hi:
            f.append(f"  if(ip!=={k+1}||interrupt||SC_nret){{if(ip<{lo}||ip>{hi}||interrupt||SC_nret||--budget<0){{reg_ip=ip;return;}}continue;}}")
        else:
            f.append(f"  if(ip<{lo}||ip>{hi}||interrupt||SC_nret||--budget<0){{reg_ip=ip;return;}}continue;")
    f.append(f"  default: reg_ip=ip; throw new Error('bad ip '+ip);\n  }}\n }}\n}}")
    out.append("\n".join(x for x in f if x))
    out.append("".join(f"code[{k}]=" for k in range(lo, hi + 1)) + f"R{lo};\n")

open(sys.argv[2], "w").write(pre + "\n".join(out) + "\n" + post)
print(f"{n} blocks, {len(entries)-1} regions", file=sys.stderr)
