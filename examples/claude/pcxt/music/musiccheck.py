#!/usr/bin/env python3
# musiccheck.py - checks a recording (pcxt's -wav: raw 16 bit stereo at
# 48 kHz) of one piece of the music disk against what gen_music.py made:
#   python3 music/musiccheck.py rec.raw lantern|tworooms|rain8|rain8s|rain16|midi-lantern|midi-tworooms [music/out]
# The piece is the longest sound in the recording (the boot's beep and the
# like are shorter).
#   lantern   its length, and the pitches of the lead's first 8 notes (it
#             plays alone)
#   tworooms  its length, left and right apart (the arpeggio goes from side
#             to side), the first notes' pitches on their sides
#   rain*     the sound itself: the .WAV, at the rate the card played it
#             (from the length), against the recording (correlation)
#   midi-*    its length (DOSMid's tempo)
import sys
import os
import json
import wave
import numpy as np

RATE = 48000
W = 480                     # 10 ms


def load(path):
    d = np.frombuffer(open(path, 'rb').read(), dtype='<i2').astype(float)
    return d[0::2], d[1::2]


def span(L, R):
    """the longest stretch of sound (gaps under 0.4 s inside it)"""
    n = len(L) // W
    e = np.array([max(np.std(L[i * W:(i + 1) * W]), np.std(R[i * W:(i + 1) * W])) for i in range(n)])
    on = e > 40
    best = (0, 0)
    i = 0
    while i < n:
        if not on[i]:
            i += 1
            continue
        j = i
        gap = 0
        k = i
        while k < n and gap < 40:
            if on[k]:
                j = k + 1
                gap = 0
            else:
                gap += 1
            k += 1
        if j - i > best[1] - best[0]:
            best = (i, j)
        i = k
    return best[0] * W, best[1] * W


def pitch_ok(x, f, tol=0.03):
    """the strongest frequency is f or a harmonic of it (to the 6th)"""
    x = x - x.mean()
    n = len(x)
    sp = np.abs(np.fft.rfft(x * np.hanning(n), 8 * n))
    fr = np.fft.rfftfreq(8 * n, 1 / RATE)
    sp[fr < 60] = 0
    pk = fr[np.argmax(sp)]
    h = pk / f
    k = round(h)
    return 1 <= k <= 6 and abs(h - k) / k < tol, pk


def check_len(s0, s1, want, tol):
    got = (s1 - s0) / RATE
    ok = abs(got - want) <= tol
    print("length %.2f s (%.2f s expected): %s" % (got, want, "ok" if ok else "WRONG"))
    return ok


def main():
    L, R = load(sys.argv[1])
    piece = sys.argv[2]
    out = sys.argv[3] if len(sys.argv) > 3 else os.path.join(os.path.dirname(__file__), 'out')
    info = json.load(open(os.path.join(out, 'notes.json')))
    s0, s1 = span(L, R)
    print("sound at %.2f s .. %.2f s" % (s0 / RATE, s1 / RATE))
    ok = True
    if piece in ('lantern', 'midi-lantern', 'midi-tworooms', 'tworooms'):
        key = piece.replace('midi-', '')
        want = info[key]['seconds']
        ok &= check_len(s0, s1, want, 2.5 if piece.startswith('midi') else 1.0)
    if piece == 'lantern':
        for t, d, f in info['lantern']['intro']:
            a = s0 + int((t + d * 0.25) * RATE)
            b = s0 + int((t + d * 0.75) * RATE)
            good, pk = pitch_ok(L[a:b], f)
            print("  note %6.1f Hz at %5.2f s: peak %7.1f Hz %s" % (f, t, pk, "ok" if good else "WRONG"))
            ok &= good
    if piece == 'tworooms':
        c = np.corrcoef(L[s0:s1], R[s0:s1])[0, 1]
        sep = c < 0.9 and np.std(L[s0:s1]) > 100 and np.std(R[s0:s1]) > 100
        print("left/right correlation %.2f: %s" % (c, "stereo" if sep else "WRONG"))
        ok &= sep
        # the first notes: the left's on the left, the right's on the right
        # (the pad sounds on both; the attack of each pluck stands out)
        e8 = info['tworooms']['left'][1][0] - info['tworooms']['left'][0][0]
        for side, X, Y in (('left', L, R), ('right', R, L)):
            hits = 0
            for t, f in info['tworooms'][side][:6]:
                a = s0 + int((t + 0.02) * RATE)
                b = a + int(e8 / 2 * 0.8 * RATE)
                good, _ = pitch_ok(X[a:b], f, 0.03)
                hits += good
            g = hits >= 4
            print("  %s arpeggio: %d of 6 notes found on its side: %s" % (side, hits, "ok" if g else "WRONG"))
            ok &= g
    if piece.startswith('rain'):
        w = wave.open(os.path.join(out, piece.upper() + '.WAV'))
        ch, sw, fr, n = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()
        raw = w.readframes(n)
        if sw == 2:
            x = np.frombuffer(raw, dtype='<i2').astype(float)
        else:
            x = np.frombuffer(raw, dtype='u1').astype(float) - 128
        src = [x[k::ch] for k in range(ch)]
        rec = [L[s0:s1], R[s0:s1]]
        # the card's rate: the file's (a 16), or what the Pro's time
        # constant (256 - 1000000/(rate*channels), rounded) gives
        played = (s1 - s0) / RATE
        tc = round(1e6 / (fr * ch))
        rates = [fr, 1e6 / tc / ch]
        print("played %.2f s (the file: %.2f s)" % (played, n / fr))
        ok &= abs(played - n / fr) < 0.35

        def corr_at(rate, k, lags):
            s = src[min(k, ch - 1)]
            t = np.arange(len(rec[k])) * rate / RATE
            y = np.interp(t, np.arange(len(s)), s, right=0)

            def corr(lag):
                a = rec[k][max(0, lag):len(y) + min(0, lag)]
                b = y[max(0, -lag):len(y) - max(0, lag)]
                m = min(len(a), len(b))
                return np.corrcoef(a[:m], b[:m])[0, 1]
            best = max((corr(lag), lag) for lag in lags)
            return max((corr(lag), lag) for lag in range(best[1] - 24, best[1] + 25))
        coarse = range(-960, 961, 24)
        rate = max(rates, key=lambda r: corr_at(r, 0, coarse)[0])
        print("at %.0f Hz:" % rate)
        for k in range(2):
            c = corr_at(rate, k, coarse)[0]
            g = c > 0.85
            print("  %s: correlation %.3f with the file: %s" % ("left " if k == 0 else "right", c, "ok" if g else "WRONG"))
            ok &= g
    print("OK" if ok else "FAILED")
    return 0 if ok else 1


sys.exit(main())
