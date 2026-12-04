#!/usr/bin/env python3
"""Turns a Sinclair BASIC listing (plain text) into a .tap tape file.

    python3 mktap.py prog.bas prog.tap [name] [autostart-line]
    python3 mktap.py --tzx prog.bas prog.tzx ...   (the same as a TZX file)

Keywords are written in full ("GO TO", "GOTO", "PRINT", "PLAY" for the 128K),
case does not matter. Numbers get their hidden 5-byte form. Lines without a
line number are skipped, so # comments work.
"""
import sys
import math

KEYWORDS = {
    0xA3: 'SPECTRUM', 0xA4: 'PLAY',
    0xA5: 'RND', 0xA6: 'INKEY$', 0xA7: 'PI', 0xA8: 'FN', 0xA9: 'POINT',
    0xAA: 'SCREEN$', 0xAB: 'ATTR', 0xAC: 'AT', 0xAD: 'TAB', 0xAE: 'VAL$',
    0xAF: 'CODE', 0xB0: 'VAL', 0xB1: 'LEN', 0xB2: 'SIN', 0xB3: 'COS',
    0xB4: 'TAN', 0xB5: 'ASN', 0xB6: 'ACS', 0xB7: 'ATN', 0xB8: 'LN',
    0xB9: 'EXP', 0xBA: 'INT', 0xBB: 'SQR', 0xBC: 'SGN', 0xBD: 'ABS',
    0xBE: 'PEEK', 0xBF: 'IN', 0xC0: 'USR', 0xC1: 'STR$', 0xC2: 'CHR$',
    0xC3: 'NOT', 0xC4: 'BIN', 0xC5: 'OR', 0xC6: 'AND', 0xC7: '<=',
    0xC8: '>=', 0xC9: '<>', 0xCA: 'LINE', 0xCB: 'THEN', 0xCC: 'TO',
    0xCD: 'STEP', 0xCE: 'DEF FN', 0xCF: 'CAT', 0xD0: 'FORMAT', 0xD1: 'MOVE',
    0xD2: 'ERASE', 0xD3: 'OPEN #', 0xD4: 'CLOSE #', 0xD5: 'MERGE',
    0xD6: 'VERIFY', 0xD7: 'BEEP', 0xD8: 'CIRCLE', 0xD9: 'INK', 0xDA: 'PAPER',
    0xDB: 'FLASH', 0xDC: 'BRIGHT', 0xDD: 'INVERSE', 0xDE: 'OVER', 0xDF: 'OUT',
    0xE0: 'LPRINT', 0xE1: 'LLIST', 0xE2: 'STOP', 0xE3: 'READ', 0xE4: 'DATA',
    0xE5: 'RESTORE', 0xE6: 'NEW', 0xE7: 'BORDER', 0xE8: 'CONTINUE',
    0xE9: 'DIM', 0xEA: 'REM', 0xEB: 'FOR', 0xEC: 'GO TO', 0xED: 'GO SUB',
    0xEE: 'INPUT', 0xEF: 'LOAD', 0xF0: 'LIST', 0xF1: 'LET', 0xF2: 'PAUSE',
    0xF3: 'NEXT', 0xF4: 'POKE', 0xF5: 'PRINT', 0xF6: 'PLOT', 0xF7: 'RUN',
    0xF8: 'SAVE', 0xF9: 'RANDOMIZE', 0xFA: 'IF', 0xFB: 'CLS', 0xFC: 'DRAW',
    0xFD: 'CLEAR', 0xFE: 'RETURN', 0xFF: 'COPY',
}
# also accept the spellings without a space
ALIASES = {'GOTO': 0xEC, 'GOSUB': 0xED, 'DEFFN': 0xCE, 'OPEN#': 0xD3,
           'CLOSE#': 0xD4}
WORDS = sorted([(v, k) for k, v in KEYWORDS.items()] + list(ALIASES.items()),
               key=lambda x: -len(x[0]))


def number5(v):
    """Spectrum 5-byte form of a number."""
    if v == int(v) and -65535 <= v <= 65535:
        n = int(v)
        sign = 0xFF if n < 0 else 0
        n &= 0xFFFF
        return bytes([0, sign, n & 255, n >> 8, 0])
    sign = 0x80 if v < 0 else 0
    v = abs(v)
    e = math.floor(math.log2(v)) + 1
    m = v / 2 ** e                      # 0.5 <= m < 1
    mi = int(round(m * 2 ** 32))
    if mi >= 2 ** 32:
        mi >>= 1
        e += 1
    mi = (mi & 0x7FFFFFFF) | (sign << 24)
    return bytes([e + 128, (mi >> 24) & 255, (mi >> 16) & 255,
                  (mi >> 8) & 255, mi & 255])


def tokenize(text):
    out = bytearray()
    i = 0
    up = text.upper()
    prev_alpha = False
    while i < len(text):
        c = text[i]
        if c == '"':
            j = text.index('"', i + 1)
            out += text[i:j + 1].encode('latin-1')
            i = j + 1
            prev_alpha = False
            continue
        if c == ' ':
            i += 1
            continue
        hit = None
        for word, tok in WORDS:
            if up.startswith(word, i):
                if word[0].isalpha() and prev_alpha:
                    continue
                end = i + len(word)
                if word[-1].isalpha() and end < len(up) and up[end].isalpha() \
                        and word not in ('FN',):
                    continue
                hit = (word, tok)
                break
        if hit:
            out.append(hit[1])
            i += len(hit[0])
            prev_alpha = False
            if hit[1] == 0xEA:          # REM: the rest as it is
                out += text[i:].lstrip().encode('latin-1')
                break
            if hit[1] == 0xC4:          # BIN digits
                j = i
                while j < len(text) and text[j] in '01 ':
                    j += 1
                digits = text[i:j].replace(' ', '')
                out += digits.encode()
                out += b'\x0e' + number5(int(digits or '0', 2))
                i = j
            continue
        if (c.isdigit() or (c == '.' and i + 1 < len(text) and text[i + 1].isdigit())) \
                and not prev_alpha:
            j = i
            while j < len(text) and (text[j].isdigit() or text[j] == '.'):
                j += 1
            if j < len(text) and text[j] in 'eE':
                k = j + 1
                if k < len(text) and text[k] in '+-':
                    k += 1
                if k < len(text) and text[k].isdigit():
                    j = k
                    while j < len(text) and text[j].isdigit():
                        j += 1
            s = text[i:j]
            out += s.encode()
            out += b'\x0e' + number5(float(s))
            i = j
            prev_alpha = False
            continue
        out += c.encode('latin-1')
        prev_alpha = c.isalnum() or c == '$'
        i += 1
    return bytes(out)


def program(src):
    data = bytearray()
    for raw in src.split('\n'):
        line = raw.strip()
        if not line or not line[0].isdigit():
            continue
        k = 0
        while line[k].isdigit():
            k += 1
        num = int(line[:k])
        body = tokenize(line[k:].strip()) + b'\x0d'
        data += bytes([num >> 8, num & 255, len(body) & 255, len(body) >> 8]) + body
    return bytes(data)


def block(flag, data):
    b = bytes([flag]) + data
    x = 0
    for v in b:
        x ^= v
    b += bytes([x])
    return len(b).to_bytes(2, 'little') + b


def tap(name, prog, autostart):
    hdr = bytes([0]) + name.ljust(10)[:10].encode() + \
        len(prog).to_bytes(2, 'little') + autostart.to_bytes(2, 'little') + \
        len(prog).to_bytes(2, 'little')
    return block(0, hdr) + block(255, prog)


def tzx(tapdata):
    out = bytearray(b'ZXTape!\x1a\x01\x14')
    p = 0
    while p < len(tapdata):
        n = int.from_bytes(tapdata[p:p + 2], 'little')
        out += bytes([0x10]) + (1000).to_bytes(2, 'little') + tapdata[p:p + 2 + n]
        p += 2 + n
    return bytes(out)


def main():
    args = sys.argv[1:]
    as_tzx = False
    if args and args[0] == '--tzx':
        as_tzx = True
        args = args[1:]
    src = open(args[0]).read()
    name = args[2] if len(args) > 2 else args[0].rsplit('/', 1)[-1].split('.')[0]
    auto = int(args[3]) if len(args) > 3 else 1
    data = tap(name, program(src), auto)
    if as_tzx:
        data = tzx(data)
    open(args[1], 'wb').write(data)


main()
