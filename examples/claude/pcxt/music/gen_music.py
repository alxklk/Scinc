#!/usr/bin/env python3
# gen_music.py - the music disk's pieces (original music, written for these
# tests), each as what its player plays:
#   LANTERN.FM   "Lantern Road": the OPL2 (an AdLib): six melodic voices
#                and the rhythm mode's drums, for FMPLAY.COM
#   TWOROOMS.FM  "Two Rooms": the OPL3: stereo, a four operator lead, the
#                OPL3's waveforms, for FMPLAY.COM
#   LANTERN.MID, TWOROOMS.MID  the same as General MIDI files (DOSMid)
#   RAIN8.WAV    "Rain Machine", synthesized: 8 bit mono 22050 Hz (any
#                Sound Blaster)
#   RAIN8S.WAV   the same, 8 bit stereo (a Pro: 44K a second, as fast as
#                the XT reads a floppy)
#   RAIN16.WAV   the same, 16 bit stereo (a 16; 88K a second, from a
#                hard disk or the AT's floppy) - all for PLAYWAV.COM
#   notes.json   what musiccheck.py checks the recordings against
#
#   python3 gen_music.py outdir
#
# An .FM file: "SCFM", version 1, flags (1: needs an OPL3), the tick rate
# (a word), the title (24 bytes, ending in '$'), then 4 byte events: the
# register, its value, and the ticks to wait after it (a word; its bit 15:
# the register is in the OPL3's second bank).
import sys
import os
import json
import math
import struct
import numpy as np

OUT = sys.argv[1] if len(sys.argv) > 1 else 'out'
os.makedirs(OUT, exist_ok=True)

TICKS = 700                 # the players' tick rate (Hz)
NAMES = {'C': 0, 'D': 2, 'E': 4, 'F': 5, 'G': 7, 'A': 9, 'B': 11}


def midi_note(name):
    n = NAMES[name[0]]
    i = 1
    while i < len(name) and name[i] in '#b':
        n += 1 if name[i] == '#' else -1
        i += 1
    return n + 12 * (int(name[i:]) + 1)


def hz(m):
    return 440.0 * 2 ** ((m - 69) / 12)


def part(text, start=0.0, vel=100):
    """'E5:3 D5:1 r:2 A3+C4+E4:8' (lengths in eighths) -> notes
    (start, length, midi note, velocity), times in eighths"""
    notes = []
    t = start
    for tok in text.split():
        p, d = tok.split(':')
        d = float(d)
        if p != 'r':
            for n in p.split('+'):
                notes.append((t, d, midi_note(n), vel))
        t += d
    return notes, t


# ---------------------------------------------------------------- Lantern Road
# A minor, 112 beats a minute. Two bars of the lead alone (the checks find
# its notes), then A (8 bars), B (8), A again, and the last chord.
LR_BPM = 112
LR_INTRO = 'A4:2 C5:2 E5:2 D5:1 C5:1 B4:2 G4:2 E4:4'
LR_A = ('E5:3 D5:1 C5:2 B4:2  A4:3 C5:1 F5:4  E5:2 G5:2 E5:2 C5:2  D5:6 r:2 '
        'E5:3 D5:1 C5:2 E5:2  A5:3 G5:1 F5:2 E5:2  D5:2 B4:2 G4:2 B4:2 ')
LR_A_END1 = 'G#4:6 r:2 '
LR_A_END2 = 'A4:8 '
LR_B = ('C5:2 A4:2 C5:2 F5:2  D5:2 B4:2 D5:2 G5:2  E5:2 G5:2 B5:3 A5:1  A5:6 E5:2 '
        'F5:3 E5:1 D5:2 A4:2  B4:2 D5:2 G5:2 F5:2  E5:2 C5:2 G4:2 C5:2  B4:4 G#4:4 ')
LR_CHORDS = {
    'Am': ('A2', ['A3', 'C4', 'E4'], 'E3'), 'F': ('F2', ['F3', 'A3', 'C4'], 'C3'),
    'C': ('C3', ['G3', 'C4', 'E4'], 'G2'), 'G': ('G2', ['G3', 'B3', 'D4'], 'D3'),
    'E': ('E2', ['G#3', 'B3', 'E4'], 'B2'), 'Dm': ('D3', ['F3', 'A3', 'D4'], 'A2'),
    'Em': ('E2', ['G3', 'B3', 'E4'], 'B2'),
}
LR_PROG_A = 'Am F C G Am F G E'.split()
LR_PROG_B = 'F G Em Am Dm G C E'.split()


def lantern():
    lead, t = part(LR_INTRO, 0, 110)
    a1, t = part(LR_A + LR_A_END1, t, 105)
    b, t = part(LR_B, t, 110)
    a2, t = part(LR_A + LR_A_END2, t, 105)
    lead += a1 + b + a2
    prog = LR_PROG_A + LR_PROG_B + LR_PROG_A[:-1] + ['Am']
    bass, pad, arp, drums = [], [], [], []
    for i, ch in enumerate(prog):
        t0 = 16 + 8 * i
        root, triad, fifth = LR_CHORDS[ch]
        r, f = midi_note(root), midi_note(fifth)
        last = i == len(prog) - 1
        if last:
            bass.append((t0, 8, r, 110))
        else:
            for dt, d, n in ((0, 2, r), (2, 1, r + 12), (3, 1, r), (4, 2, f), (6, 2, r + 12)):
                bass.append((t0 + dt, d, n, 110 if dt == 0 else 95))
        for n in triad:
            pad.append((t0, 8, midi_note(n), 80))
        if 8 <= i < 24 and not last:
            ns = [midi_note(n) + 12 for n in triad]
            for k, j in enumerate((0, 1, 2, 1, 0, 1, 2, 1)):
                arp.append((t0 + k, 1, ns[j] + (12 if k >= 4 and j == 2 else 0), 70 + (10 if k % 2 == 0 else 0)))
        if last:
            drums += [(t0, 'BD', 120), (t0, 'CY', 110)]
            continue
        for k in range(8):
            drums.append((t0 + k, 'HH', 100 if k % 2 == 0 else 75))
        drums += [(t0, 'BD', 120), (t0 + 4, 'BD', 110), (t0 + 2, 'SD', 110), (t0 + 6, 'SD', 115)]
        if i % 4 == 3:
            drums += [(t0 + 5, 'BD', 95), (t0 + 7, 'SD', 80)]
        if i % 8 == 0:
            drums.append((t0, 'CY', 100))
    end = 16 + 8 * len(prog) + 8
    return dict(bpm=LR_BPM, lead=lead, bass=bass, pad=pad, arp=arp, drums=drums, end=end)


# ---------------------------------------------------------------- Two Rooms
# D dorian, 100 beats a minute: ping-pong arpeggios (left, right), a wide
# pad (two detuned voices a side), the bass in the middle; the second half
# has the four operator lead.
TR_BPM = 100
TR_CHORDS = {
    'Dm': ('D2', ['D4', 'F4', 'A4', 'C5']), 'G': ('G2', ['D4', 'G4', 'B4', 'D5']),
    'Bb': ('A#1', ['D4', 'F4', 'A#4', 'D5']), 'C': ('C2', ['E4', 'G4', 'C5', 'E5']),
    'A': ('A1', ['C#4', 'E4', 'A4', 'C#5']),
}
TR_PROG = 'Dm G Dm G Bb C Dm A'.split()
TR_LEAD = ('D5:2 F5:2 A5:3 G5:1  G5:2 F5:2 D5:4  A4:2 D5:2 F5:2 E5:2  D5:6 r:2 '
           'F5:2 D5:2 A#4:2 D5:2  E5:2 G5:2 C6:3 A#5:1  A5:4 F5:2 D5:2  C#5:4 E5:4  D5:8')


def tworooms():
    prog = TR_PROG + TR_PROG + ['Dm']
    bass, padl, padr, arpl, arpr = [], [], [], [], []
    for i, ch in enumerate(prog):
        t0 = 8 * i
        root, tones = TR_CHORDS[ch]
        r = midi_note(root)
        ns = [midi_note(n) + 12 for n in tones]
        last = i == len(prog) - 1
        bass.append((t0, 3, r, 110))
        if not last:
            bass += [(t0 + 3, 1, r + 12, 90), (t0 + 4, 4, r + 7, 100)]
        else:
            bass[-1] = (t0, 8, r, 110)
        padl += [(t0, 8, midi_note(n), 75) for n in tones[:3]]
        padr += [(t0, 8, midi_note(n), 75) for n in tones[1:]]
        if last:
            continue
        for k in range(8):
            n = ns[(0, 2, 1, 3, 2, 1, 3, 2)[k]]
            (arpl if k % 2 == 0 else arpr).append((t0 + k, 1, n, 85 if k % 2 == 0 else 80))
    lead, _ = part(TR_LEAD, 64, 110)
    end = 8 * len(prog) + 8
    return dict(bpm=TR_BPM, lead=lead, bass=bass, padl=padl, padr=padr, arpl=arpl, arpr=arpr, end=end)


# ---------------------------------------------------------------- OPL
# a two operator patch: each operator (am vib egt ksr mult, ksl tl,
# ar dr, sl rr, wave), and feedback/connection
def op(mult, tl, ar, dr, sl, rr, wave=0, egt=1, vib=0, am=0, ksr=0, ksl=0):
    return dict(r20=(am << 7) | (vib << 6) | (egt << 5) | (ksr << 4) | mult,
                r40=(ksl << 6) | tl, r60=(ar << 4) | dr, r80=(sl << 4) | rr, rE0=wave)


PATCHES = {
    # a vibrato lead: a half sine modulator with feedback
    'lead': (op(1, 22, 15, 2, 3, 6, wave=1, vib=1), op(1, 0, 13, 2, 2, 6, vib=1), 5, 0),
    # bass: a bright attack that settles
    'bass': (op(0, 16, 15, 5, 6, 8, egt=1), op(0, 0, 15, 3, 3, 8), 4, 0),
    # strings: slow attack, vibrato and tremolo
    'pad': (op(1, 32, 6, 1, 2, 5, vib=1), op(1, 8, 5, 1, 2, 5, vib=1, am=1), 6, 0),
    # a celesta: a quickly decaying pluck
    'arp': (op(4, 22, 15, 6, 15, 6, egt=0), op(1, 3, 15, 4, 15, 5, egt=0), 3, 0),
    # Two Rooms: a pulse-like OPL3 pluck (waveform 4, the alternating sine)
    'pluck3': (op(2, 26, 15, 5, 15, 6, wave=4, egt=0), op(1, 2, 15, 4, 15, 6, wave=0, egt=0), 4, 0),
    # its pad: OPL3 waveform 6 (a square) softened by a slow attack
    'pad3': (op(1, 40, 5, 1, 2, 5, wave=6, vib=1), op(1, 14, 4, 1, 2, 5, wave=0, vib=1), 3, 0),
    'bass3': (op(0, 14, 15, 5, 6, 8, wave=5), op(0, 0, 15, 3, 3, 8), 3, 0),
}
# the four operator lead: operators 1-4 and the two connections (0, 1:
# two FM pairs added, 1 into 2 and 3 into 4): the note, and above it a
# quieter octave with a bright modulator
LEAD4 = ([op(1, 26, 15, 2, 3, 6, vib=1), op(1, 4, 13, 2, 2, 6, vib=1),
          op(4, 34, 15, 3, 4, 6, vib=1), op(2, 14, 13, 3, 3, 6, vib=1)], 6, (0, 1))

SLOT = [0, 1, 2, 8, 9, 10, 16, 17, 18]


def fnum(f):
    for block in range(8):
        fn = round(f * (1 << (20 - block)) / 49716)
        if fn < 1024:
            return fn, block
    return 1023, 7


class Fm:
    def __init__(self, bpm):
        self.ev = []        # (time in ticks, order, bank, reg, value)
        self.k = 0
        self.tpe = TICKS * 60.0 / bpm / 2   # ticks an eighth

    def w(self, t, reg, val, bank=0):
        self.ev.append((t, self.k, bank, reg, val))
        self.k += 1

    def patch(self, t, ch, p, bank=0, pan=0x30):
        m, c, fb, con = p
        for o, s in ((SLOT[ch], m), (SLOT[ch] + 3, c)):
            for r in ('20', '40', '60', '80', 'E0'):
                self.w(t, int(r, 16) + o, s['r' + r], bank)
        self.w(t, 0xC0 + ch, pan | (fb << 1) | con, bank)

    def note(self, ch, n, p, bank=0, detune=0, tl_reg=None):
        t, d, m, v = n
        t0 = round(t * self.tpe)
        t1 = round((t + d) * self.tpe) - 2
        fn, bl = fnum(hz(m))
        fn = min(1023, fn + detune)
        # the velocity on the carrier's level
        car = p[1]
        tl = min(63, (car['r40'] & 63) + (127 - v) // 8)
        o = SLOT[ch] + 3
        self.w(t0, 0x40 + o, (car['r40'] & 0xC0) | tl, bank)
        self.w(t0, 0xA0 + ch, fn & 255, bank)
        self.w(t0, 0xB0 + ch, 0x20 | (bl << 2) | (fn >> 8), bank)
        self.w(t1, 0xB0 + ch, (bl << 2) | (fn >> 8), bank)

    def save(self, path, title, opl3):
        ev = sorted(self.ev)
        out = bytearray(b'SCFM' + bytes([1, 1 if opl3 else 0]) + struct.pack('<H', TICKS))
        tt = (title + '$').encode().ljust(24, b'\0')
        out += tt
        for i, (t, _, bank, reg, val) in enumerate(ev):
            nxt = ev[i + 1][0] if i + 1 < len(ev) else t + TICKS // 2
            d = nxt - t
            while d > 0x7FFF:   # a long wait: writes of nothing (register 0)
                out += struct.pack('<BBH', 0, 0, 0x7FFF)
                d -= 0x7FFF
            out += struct.pack('<BBH', reg, val, d | (0x8000 if bank else 0))
        open(path, 'wb').write(out)
        return len(ev), ev[-1][0] / TICKS


def fm_lantern(s):
    f = Fm(s['bpm'])
    f.w(0, 0x01, 0x20)              # waveforms on
    f.w(0, 0x08, 0x00)
    f.w(0, 0xBD, 0xE0)              # deep tremolo and vibrato, rhythm mode
    voices = {'lead': [0], 'arp': [1], 'pad': [2, 3, 4], 'bass': [5]}
    for name, chs in voices.items():
        for ch in chs:
            f.patch(0, ch, PATCHES[name])
    # the drums: bass drum (channel 6), hi-hat and snare (7), tom and cymbal (8)
    for o, sp in ((SLOT[6], op(0, 12, 15, 6, 15, 7, egt=0)), (SLOT[6] + 3, op(0, 0, 15, 6, 15, 6, egt=0)),
                 (SLOT[7], op(1, 4, 15, 8, 15, 8, egt=0)), (SLOT[7] + 3, op(1, 0, 15, 7, 15, 7, egt=0)),
                 (SLOT[8], op(2, 63, 15, 6, 15, 6, egt=0)), (SLOT[8] + 3, op(1, 6, 15, 4, 15, 4, egt=0))):
        for r in ('20', '40', '60', '80', 'E0'):
            f.w(0, int(r, 16) + o, sp['r' + r])
    f.w(0, 0xC6, 0x08)
    f.w(0, 0xC7, 0x00)
    f.w(0, 0xC8, 0x00)
    for ch, hz_ in ((6, 55), (7, 420), (8, 330)):
        fn, bl = fnum(hz_)
        f.w(0, 0xA0 + ch, fn & 255)
        f.w(0, 0xB0 + ch, (bl << 2) | (fn >> 8))
    for name, chs in voices.items():
        notes = sorted(s[name])
        if len(chs) == 1:
            for n in notes:
                f.note(chs[0], n, PATCHES[name])
        else:
            # the pad's chords: a voice each
            by_t = {}
            for n in notes:
                by_t.setdefault(n[0], []).append(n)
            for t in sorted(by_t):
                for ch, n in zip(chs, sorted(by_t[t], key=lambda x: x[2])):
                    f.note(ch, n, PATCHES[name])
    bits = {'BD': 0x10, 'SD': 0x08, 'TT': 0x04, 'CY': 0x02, 'HH': 0x01}
    lvl = {'BD': (SLOT[6] + 3, 0), 'SD': (SLOT[7] + 3, 0), 'HH': (SLOT[7], 4), 'CY': (SLOT[8] + 3, 6)}
    by_t = {}
    for t, d, v in s['drums']:
        by_t.setdefault(t, []).append((d, v))
    for t in sorted(by_t):
        tk = round(t * f.tpe)
        b = 0
        for d, v in by_t[t]:
            o, base = lvl[d]
            f.w(tk, 0x40 + o, min(63, base + (127 - v) // 6))
            b |= bits[d]
        f.w(tk, 0xBD, 0xE0)         # all drums off, then the hits on
        f.w(tk, 0xBD, 0xE0 | b)
    f.w(round(s['end'] * f.tpe), 0xBD, 0x00)
    return f


def fm_tworooms(s):
    f = Fm(s['bpm'])
    f.w(0, 0x05, 0x01, 1)           # OPL3 mode
    f.w(0, 0x04, 0x01, 1)           # channels 0 and 3: one four operator voice
    f.w(0, 0x01, 0x20)
    f.w(0, 0xBD, 0xC0)
    L, R, LR = 0x10, 0x20, 0x30
    # the lead: operators of channels 0 and 3, connections in C0h and C3h
    ops, fb, (c1, c2) = LEAD4
    for o, s_ in zip((SLOT[0], SLOT[0] + 3, SLOT[3], SLOT[3] + 3), ops):
        for r in ('20', '40', '60', '80', 'E0'):
            f.w(0, int(r, 16) + o, s_['r' + r])
    f.w(0, 0xC0, LR | (fb << 1) | c1)
    f.w(0, 0xC3, LR | c2)
    f.patch(0, 1, PATCHES['pluck3'], 0, L)
    f.patch(0, 2, PATCHES['pluck3'], 0, R)
    f.patch(0, 4, PATCHES['bass3'], 0, LR)
    for ch in range(3):
        f.patch(0, ch, PATCHES['pad3'], 1, L)
        f.patch(0, ch + 3, PATCHES['pad3'], 1, R)
    for n in s['arpl']:
        f.note(1, n, PATCHES['pluck3'])
    for n in s['arpr']:
        f.note(2, n, PATCHES['pluck3'])
    for n in s['bass']:
        f.note(4, n, PATCHES['bass3'])
    for side, base, det in (('padl', 0, 0), ('padr', 3, 2)):
        by_t = {}
        for n in s[side]:
            by_t.setdefault(n[0], []).append(n)
        for t in sorted(by_t):
            for k, n in enumerate(sorted(by_t[t], key=lambda x: x[2])):
                f.note(base + k, n, PATCHES['pad3'], 1, det)
    # the lead's level is its last operator's (the added sine: operator 4)
    # and the FM pair's carrier (operator 2)
    lead_p = (ops[0], ops[1], fb, c1)
    for n in s['lead']:
        f.note(0, n, lead_p)
        t, d, m, v = n
        t0 = round(t * f.tpe)
        f.w(t0, 0x40 + SLOT[3] + 3, min(63, (ops[3]['r40'] & 63) + (127 - v) // 8))
    return f


# ---------------------------------------------------------------- MIDI
def vlq(n):
    b = [n & 0x7F]
    n >>= 7
    while n:
        b.insert(0, (n & 0x7F) | 0x80)
        n >>= 7
    return bytes(b)


def midi(path, bpm, tracks):
    """tracks: (channel, program, pan, notes); notes in eighths; drums on
    channel 9 with their note numbers"""
    ppq = 96
    tpe = ppq // 2
    chunks = []
    tempo = round(60000000 / bpm)
    t0 = b'\0\xFF\x51\x03' + tempo.to_bytes(3, 'big') + b'\0\xFF\x2F\0'
    chunks.append(t0)
    for ch, prog, pan, notes in tracks:
        ev = []
        for t, d, m, v in notes:
            ev.append((round(t * tpe), 1, bytes([0x90 | ch, m, v])))
            ev.append((round((t + d) * tpe) - 2, 0, bytes([0x80 | ch, m, 0])))
        ev.sort()
        data = bytearray()
        if prog is not None:
            data += b'\0' + bytes([0xC0 | ch, prog])
        data += b'\0' + bytes([0xB0 | ch, 10, pan]) + b'\0' + bytes([0xB0 | ch, 7, 110])
        last = 0
        for t, _, e in ev:
            data += vlq(t - last) + e
            last = t
        data += b'\0\xFF\x2F\0'
        chunks.append(bytes(data))
    out = b'MThd' + struct.pack('>IHHH', 6, 1, len(chunks), ppq)
    for c in chunks:
        out += b'MTrk' + struct.pack('>I', len(c)) + c
    open(path, 'wb').write(out)


DRUM_NOTE = {'BD': 36, 'SD': 38, 'HH': 42, 'CY': 49, 'TT': 45}


# ---------------------------------------------------------------- Rain Machine
# synthesized: 4 bars at 120 beats a minute (8 s): drums, a bass, a pad,
# and a plucked melody echoed left and right
RM_RATE = 22050
RM_BPM = 120
RM_MELODY = 'E5:1 G5:1 A5:2 G5:1 E5:1 D5:2  C5:1 D5:1 E5:2 r:2 G4:2  A4:1 C5:1 E5:2 D5:1 C5:1 A4:2  B4:2 D5:2 G5:4'
RM_PROG = [('A2', ['A3', 'C4', 'E4']), ('F2', ['F3', 'A3', 'C4']), ('C3', ['G3', 'C4', 'E4']), ('G2', ['G3', 'B3', 'D4'])]


def rain():
    sr = RM_RATE
    e8 = 60.0 / RM_BPM / 2
    n = int(sr * e8 * 32)
    L = np.zeros(n)
    R = np.zeros(n)
    rng = np.random.default_rng(7)

    def add(sig, t, gl, gr):
        i = int(t * sr)
        k = min(len(sig), n - i)
        L[i:i + k] += sig[:k] * gl
        R[i:i + k] += sig[:k] * gr

    def kick():
        t = np.arange(int(0.35 * sr)) / sr
        f = 50 + 90 * np.exp(-t * 30)
        return np.sin(2 * np.pi * np.cumsum(f) / sr) * np.exp(-t * 9)

    def snare():
        t = np.arange(int(0.25 * sr)) / sr
        nz = rng.uniform(-1, 1, len(t))
        nz = nz - np.convolve(nz, np.ones(4) / 4, 'same')
        return (0.7 * nz * np.exp(-t * 18) + 0.4 * np.sin(2 * np.pi * 190 * t) * np.exp(-t * 25))

    def hat(length):
        t = np.arange(int(length * sr)) / sr
        nz = rng.uniform(-1, 1, len(t))
        nz = np.diff(np.concatenate([[0], nz]))
        return nz * np.exp(-t * 60) * 0.5

    def saw(f, d, detune=0.0):
        t = np.arange(int(d * sr)) / sr
        s = np.zeros(len(t))
        for dt in (-detune, detune) if detune else (0,):
            ph = (t * f * (1 + dt)) % 1.0
            s += 2 * ph - 1
        return s / (2 if detune else 1)

    def lowpass(x, a):
        y = np.zeros(len(x))
        acc = 0.0
        for i in range(len(x)):
            acc += a * (x[i] - acc)
            y[i] = acc
        return y

    def pluck(f, d):
        # Karplus-Strong
        m = int(d * sr)
        p = max(2, int(round(sr / f)))
        buf = rng.uniform(-1, 1, p)
        out = np.zeros(m)
        for i in range(m):
            out[i] = buf[i % p]
            buf[i % p] = 0.996 * 0.5 * (buf[i % p] + buf[(i + 1) % p])
        return out

    for bar in range(4):
        tb = bar * 8 * e8
        root, triad = RM_PROG[bar]
        for k in range(8):
            add(hat(0.08), tb + k * e8, 0.25, 0.45)
        for k in (0, 3, 4):
            add(kick(), tb + k * e8, 0.9, 0.9)
        for k in (2, 6):
            add(snare(), tb + k * e8, 0.55, 0.55)
        r = hz(midi_note(root))
        for k, (dt, mul) in enumerate(((0, 1), (2, 2), (3, 1), (4, 1), (6, 2))):
            s = lowpass(saw(r * mul, e8 * 1.6), 0.08) * np.exp(-np.arange(int(e8 * 1.6 * sr)) / sr * 3)
            add(s, tb + dt * e8, 0.5, 0.5)
        pad = sum(saw(hz(midi_note(x)), 8 * e8, 0.004) for x in triad)
        env = np.minimum(1, np.arange(len(pad)) / (0.3 * sr)) * np.minimum(1, (len(pad) - np.arange(len(pad))) / (0.2 * sr))
        pad = lowpass(pad, 0.05) * env * 0.18
        add(pad, tb, 0.8, 0.5)
        add(pad, tb + 0.01, 0.5, 0.8)
    mel, _ = part(RM_MELODY)
    for t, d, m, v in mel:
        s = pluck(hz(m), d * e8 + 0.3) * 0.45
        add(s, t * e8, 0.7, 0.4)
        add(s * 0.5, t * e8 + e8 * 0.75, 0.15, 0.6)   # the echo, on the right
    peak = max(np.abs(L).max(), np.abs(R).max())
    L = L / peak * 0.9
    R = R / peak * 0.9
    return L, R, mel, e8


def wav(path, chans, bits, rate):
    n = len(chans[0])
    if bits == 16:
        x = np.stack([np.round(c * 32767) for c in chans], 1).astype('<i2').tobytes()
    else:
        x = np.stack([np.round(c * 127 + 128) for c in chans], 1).clip(0, 255).astype('u1').tobytes()
    ba = len(chans) * bits // 8
    hdr = b'RIFF' + struct.pack('<I', 36 + len(x)) + b'WAVEfmt ' + struct.pack(
        '<IHHIIHH', 16, 1, len(chans), rate, rate * ba, ba, bits) + b'data' + struct.pack('<I', len(x))
    open(path, 'wb').write(hdr + x)


def main():
    info = {}
    lr = lantern()
    f = fm_lantern(lr)
    ne, dur = f.save(os.path.join(OUT, 'LANTERN.FM'), 'Lantern Road (OPL2)', False)
    e8 = 60.0 / lr['bpm'] / 2
    last = max(t + d for k in ('lead', 'bass', 'pad', 'arp') for t, d, m, v in lr[k])
    info['lantern'] = dict(seconds=last * e8, intro=[(t * e8, d * e8, hz(m)) for t, d, m, v in lr['lead'][:8]])
    print('LANTERN.FM  %5d writes %5.1f s' % (ne, dur))
    tr = tworooms()
    f = fm_tworooms(tr)
    ne, dur = f.save(os.path.join(OUT, 'TWOROOMS.FM'), 'Two Rooms (OPL3)', True)
    e8 = 60.0 / tr['bpm'] / 2
    last = max(t + d for k in ('lead', 'bass', 'padl', 'padr', 'arpl', 'arpr') for t, d, m, v in tr[k])
    info['tworooms'] = dict(seconds=last * e8, left=[(t * e8, hz(m)) for t, d, m, v in tr['arpl'][:8]],
                            right=[(t * e8, hz(m)) for t, d, m, v in tr['arpr'][:8]])
    print('TWOROOMS.FM %5d writes %5.1f s' % (ne, dur))
    dr = [(t, 0.5, DRUM_NOTE[d], v) for t, d, v in lr['drums']]
    midi(os.path.join(OUT, 'LANTERN.MID'), lr['bpm'], [
        (0, 81, 64, lr['lead']), (1, 8, 80, lr['arp']), (2, 48, 50, lr['pad']), (3, 33, 64, lr['bass']), (9, None, 64, dr)])
    midi(os.path.join(OUT, 'TWOROOMS.MID'), tr['bpm'], [
        (0, 80, 64, tr['lead']), (1, 46, 10, tr['arpl']), (2, 46, 117, tr['arpr']), (3, 38, 64, tr['bass']),
        (4, 89, 20, tr['padl']), (5, 89, 107, tr['padr'])])
    L, R, mel, e8 = rain()
    wav(os.path.join(OUT, 'RAIN16.WAV'), [L, R], 16, RM_RATE)
    wav(os.path.join(OUT, 'RAIN8.WAV'), [(L + R) / 2], 8, RM_RATE)
    wav(os.path.join(OUT, 'RAIN8S.WAV'), [L, R], 8, RM_RATE)
    info['rain'] = dict(seconds=len(L) / RM_RATE)
    print('RAIN8.WAV, RAIN8S.WAV, RAIN16.WAV %.1f s' % (len(L) / RM_RATE))
    json.dump(info, open(os.path.join(OUT, 'notes.json'), 'w'), indent=1)


main()
