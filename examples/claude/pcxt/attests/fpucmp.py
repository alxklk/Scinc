#!/usr/bin/env python3
"""Compares the emulator's 287 (FPU.OUT) with the host's x87 (host.out),
test by test (fputests.txt says what each one was).

    python3 fpucmp.py fputests.txt host.out FPU.OUT [-v]

Exact: R0, R1, the 10 bytes stored, and the status word's C3 C2 C0, TOP,
and the invalid, divide by zero and overflow flags (C1 too for FXAM and FPREM; the
387's C1 says which way it rounded, the 287's means nothing). The
transcendental instructions (kind t) may differ by 4 units in the last
place: the host computes them in 80 bits, the emulator in doubles.
"""
import struct
import sys

tests = [l.rstrip('\n').split('\t') for l in open(sys.argv[1])]
host = open(sys.argv[2], 'rb').read()
emu = open(sys.argv[3], 'rb').read()
verbose = '-v' in sys.argv
assert len(host) == len(emu) == len(tests) * 28, (len(host), len(emu), len(tests))


def ulps(a, b):
    if a == b:
        return 0
    ia = struct.unpack('<q', struct.pack('<d', a))[0]
    ib = struct.unpack('<q', struct.pack('<d', b))[0]
    if (ia < 0) != (ib < 0):
        return abs(ia) + abs(ib) + 1
    return abs(ia - ib)


fails = 0
for i, (kind, A, B, cw, code) in enumerate(tests):
    h = host[i * 28:i * 28 + 28]
    e = emu[i * 28:i * 28 + 28]
    mask = 0x7D0D | (0x0200 if kind == 'c1' else 0)
    hs = struct.unpack('<H', h[16:18])[0] & mask
    es = struct.unpack('<H', e[16:18])[0] & mask
    bad = []
    if hs != es:
        bad.append('sw %04x/%04x' % (es, hs))
    for k in (0, 8):
        if h[k:k + 8] == e[k:k + 8]:
            continue
        hv = struct.unpack('<d', h[k:k + 8])[0]
        ev = struct.unpack('<d', e[k:k + 8])[0]
        if kind == 't' and ulps(hv, ev) <= 4:
            continue
        bad.append('R%d %r/%r' % (k // 8, ev, hv))
    if h[18:28] != e[18:28]:
        bad.append('M %s/%s' % (e[18:28].hex(), h[18:28].hex()))
    if bad:
        fails += 1
        if verbose or fails <= 40:
            print('%3d %-40s A=%s B=%s cw=%s: %s (emulator/host)' % (i, code, A, B, cw, ', '.join(bad)))
print('%d tests, %d failed' % (len(tests), fails))
sys.exit(1 if fails else 0)
