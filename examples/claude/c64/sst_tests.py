#!/usr/bin/env python3
# sst_tests.py - converts the SingleStepTests 6502 suite
# (https://github.com/SingleStepTests/65x02, folder 6502/v1, MIT licence)
# into the plain number format cputest.cpp reads:
#
#   python3 sst_tests.py <folder with 00.json..ff.json> [tests per opcode] > cputests.txt
#
# Partial files (the start of a .json, as curl -r gives) are fine: the
# tests that are complete are used.
import json, os, sys

def tests(path, n):
    s = open(path).read()
    d = json.JSONDecoder()
    i = s.index('{')
    out = []
    while len(out) < n:
        try:
            t, j = d.raw_decode(s, i)
        except ValueError:
            break
        out.append(t)
        i = s.find('{', j)
        if i < 0:
            break
    return out

def state(st):
    r = [st['pc'], st['s'], st['a'], st['x'], st['y'], st['p'], len(st['ram'])]
    for a, v in st['ram']:
        r += [a, v]
    return ' '.join(map(str, r))

folder = sys.argv[1]
per = int(sys.argv[2]) if len(sys.argv) > 2 else 200
for op in range(256):
    for ext in ('.json', '.part'):
        p = os.path.join(folder, '%02x%s' % (op, ext))
        if os.path.exists(p):
            break
    else:
        continue
    for t in tests(p, per):
        print(op, state(t['initial']))
        print(state(t['final']))
        c = t['cycles']
        print(len(c), ' '.join('%d %d %d' % (a, v, 1 if k == 'write' else 0) for a, v, k in c))
