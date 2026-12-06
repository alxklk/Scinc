#!/usr/bin/env python3
# sbcheck.py - checks the sound SBTEST.COM made, recorded by pcxt's -wav
# (raw 16 bit stereo at 48 kHz):
#   Scinc pcxt.cpp -b attests/out/pm.img -d 2600 -wav xt.raw -k 'b:|sbtest|'
#   python3 attests/sbcheck.py xt.raw pro
#   Scinc pcat286.cpp -b attests/out/pm.img -d 2300 -K 1100 -wav at.raw -k 'b:|sbtest|'
#   python3 attests/sbcheck.py at.raw 16
# Prints the sound's parts (tone, side, length) and whether they are the
# test's, in order.
import sys
import array
import math

RATE = 48000
WIN = 960   # 20 ms


def freq(x):
    c = []
    for i in range(1, len(x)):
        if x[i - 1] < 0 <= x[i]:
            c.append(i - 1 + (-x[i - 1]) / (x[i] - x[i - 1]))
    if len(c) < 3:
        return 0
    return (len(c) - 1) / ((c[-1] - c[0]) / RATE)


def side(x):
    m = sum(x) / len(x)
    y = [v - m for v in x]
    rms = math.sqrt(sum(v * v for v in y) / len(y))
    if rms < 1000:
        return 0, rms
    return freq(y), rms


def parts(path):
    d = array.array('h')
    d.frombytes(open(path, 'rb').read())
    L = d[0::2]
    R = d[1::2]
    # windows of the same tones (within 10 Hz) make a part; a window where
    # one changes (half one, half the other) is let go
    runs = []
    for s in range(0, len(L) - WIN, WIN):
        fl, _ = side(L[s:s + WIN])
        fr, _ = side(R[s:s + WIN])
        if runs:
            k = runs[-1]
            if same(k[0], fl) and same(k[1], fr):
                k[3] += WIN
                continue
        runs.append([fl, fr, s, WIN])
    # parts of the same tones up to 0.1 s apart are one (the program
    # printing between its tests)
    out = []
    for fl, fr, s, n in runs:
        if (fl == 0 and fr == 0) or n < 3 * WIN:
            continue
        if out:
            (pl, pr), ps, pn = out[-1]
            if same(pl, fl) and same(pr, fr) and s - (ps + pn) <= RATE // 10:
                out[-1] = ((pl, pr), ps, s + n - ps)
                continue
        out.append(((fl, fr), s, n))
    return [((round(l), round(r)), s / RATE, n / RATE) for (l, r), s, n in out]


def same(a, b):
    return abs(a - b) <= 10 and (a == 0) == (b == 0)


# the test's parts: (left Hz, right Hz, seconds)
EXPECT = {
    'pro': [(445, 445, 1.1), (435, 0, 0.51), (440, 440, 0.49), (440, 0, 0.49)],
    '16': [(445, 445, 1.1), (440, 0, 0.6), (440, 440, 0.49), (440, 0, 0.49)],
}


def main():
    got = parts(sys.argv[1])
    for (l, r), at, n in got:
        print("%7.2f s  %5.2f s  left %4d Hz  right %4d Hz" % (at, n, l, r))
    want = EXPECT[sys.argv[2]]
    # the tones in order, each within 10 Hz and its length within 0.1 s
    # (parts the boot's beep and edges make are skipped)
    i = 0
    for (l, r), at, n in got:
        if i < len(want):
            wl, wr, wn = want[i]
            if abs(l - wl) <= 10 and abs(r - wr) <= 10 and abs(n - wn) <= 0.1:
                i += 1
    if i == len(want):
        print("all %d parts as expected" % len(want))
        return 0
    print("FAILED: part %d (%s) not found" % (i + 1, want[i]))
    return 1


sys.exit(main())
