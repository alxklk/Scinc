#!/usr/bin/env python3
"""Converts the FUSE Z80 test suite (z80/tests/tests.in and tests.expected
from the FUSE emulator's source) into z80tests.txt for z80test.cpp.

    python3 fuse_tests.py path/to/fuse/z80/tests > z80tests.txt

Each test becomes two lines: its name, then numbers: 13 register pairs,
I R IFF1 IFF2 IM halted tstates, the memory blocks (count, then address,
length, bytes), the same again for the expected state, then the expected
contention events (count, then time, kind 0 = memory 1 = port, address)."""
import sys, os

def blocks(lines):
    out = []
    for ln in lines:
        v = ln.split()
        if v == ['-1']:
            break
        addr = int(v[0], 16)
        data = [int(x, 16) for x in v[1:] if x != '-1']
        out.append((addr, data))
    return out

def flat(regs, misc, mem):
    n = [int(x, 16) for x in regs.split()]
    m = misc.split()
    n += [int(m[0], 16), int(m[1], 16)] + [int(x) for x in m[2:7]]
    n.append(len(mem))
    for a, d in mem:
        n += [a, len(d)] + d
    return n

d = sys.argv[1]
tin = open(os.path.join(d, 'tests.in')).read().split('\n')
tex = open(os.path.join(d, 'tests.expected')).read().split('\n')
exp = {}
i = 0
while i < len(tex):
    if not tex[i].strip():
        i += 1
        continue
    name = tex[i].strip(); i += 1
    events = []
    while tex[i].startswith(' '):
        v = tex[i].split()
        if v[1] in ('MC', 'PC'):
            events += [int(v[0]), 0 if v[1] == 'MC' else 1, int(v[2], 16)]
        i += 1
    regs = tex[i]; misc = tex[i + 1]; i += 2
    mem = []
    while i < len(tex) and tex[i].strip():
        v = tex[i].split()
        mem.append((int(v[0], 16), [int(x, 16) for x in v[1:] if x != '-1']))
        i += 1
    exp[name] = flat(regs, misc, mem) + [len(events) // 3] + events
i = 0
while i < len(tin):
    if not tin[i].strip():
        i += 1
        continue
    name = tin[i].strip()
    regs = tin[i + 1]; misc = tin[i + 2]; i += 3
    mem = []
    while tin[i].strip() != '-1':
        v = tin[i].split()
        mem.append((int(v[0], 16), [int(x, 16) for x in v[1:] if x != '-1']))
        i += 1
    i += 1
    print(name)
    print(' '.join(map(str, flat(regs, misc, mem) + exp[name])))
