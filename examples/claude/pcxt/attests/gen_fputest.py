#!/usr/bin/env python3
"""Generates the 287 tests: the same x87 instruction sequences, with the
same operands, as a DOS program (fputest.s, for the emulator) and as an
x86-64 Linux program (fpuhost.s + fpuhost.c, for the host's own x87).
Both write every test's results to a file (FPU.OUT, host.out), and
fpucmp.py compares them. Given the host's results (EXPECTED, host.out),
the DOS program has them inside and compares too: it prints
"FPUTEST n tests, k failed" and the first failing tests' numbers.

    python3 gen_fputest.py OUTDIR [SEED [EXPECTED]]

A test: fninit, fldcw CW, fld A, fld B (ST(0)=B, ST(1)=A), the
instructions, fnstsw, fstp R0, fstp R1. A record of 28 bytes: R0, R1 (the
two registers on top, as doubles), the status word, and 10 bytes the
instructions may store to (M). Exceptions are all masked. The precision
control is 53 bits (24 in some), so the host's 80 bit registers hold what
the emulator's doubles do; the arithmetic is rounded to nearest (the
emulator's host arithmetic always is), the rounding control is tried
where the emulator applies it (FRNDINT, FIST, FBSTP, 32 bit stores).
"""
import math
import random
import struct
import sys

out = sys.argv[1]
rnd = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 287)
expected = open(sys.argv[3], 'rb').read() if len(sys.argv) > 3 else None

INF = float('inf')
PI = math.pi


def r_any(lo=-20, hi=20):
    m = rnd.getrandbits(52) / 2**52 + 1
    return rnd.choice((-1, 1)) * m * 2.0**rnd.randint(lo, hi)


def r_pos(lo=-20, hi=20):
    return abs(r_any(lo, hi))


def r_int(bits):
    return float(rnd.randint(-2**(bits - 1), 2**(bits - 1) - 1))


def r_half():
    return rnd.choice((rnd.randint(-40, 40) + 0.5, rnd.randint(-40, 40) + 0.25, rnd.randint(-40, 40) - 0.75))


TESTS = []      # (code, A, B, CW, kind)


def T(code, A, B, cw=0x27F, kind='x'):
    TESTS.append((code, A, B, cw, kind))


ARITH = ['fadd st,st(1)', 'fsub st,st(1)', 'fsubr st,st(1)', 'fmul st,st(1)',
         'fdiv st,st(1)', 'fdivr st,st(1)',
         'faddp st(1),st', 'fsubp st(1),st', 'fsubrp st(1),st', 'fmulp st(1),st',
         'fdivp st(1),st', 'fdivrp st(1),st',
         'fadd st(1),st', 'fsub st(1),st', 'fsubr st(1),st', 'fmul st(1),st',
         'fdiv st(1),st', 'fdivr st(1),st',
         'fadd qword ptr {A}', 'fsub qword ptr {A}', 'fsubr qword ptr {A}',
         'fmul qword ptr {A}', 'fdiv qword ptr {A}', 'fdivr qword ptr {A}',
         'fst dword ptr {M}\n fadd dword ptr {M}', 'fst dword ptr {M}\n fdivr dword ptr {M}',
         'fist dword ptr {M}\n fimul dword ptr {M}', 'fist word ptr {M}\n fisub word ptr {M}',
         'fist word ptr {M}\n fidivr word ptr {M}', 'fist dword ptr {M}\n fisubr dword ptr {M}']
for c in ARITH:
    for _ in range(4):
        T(c, r_any(), r_any())
    T(c, r_any(), r_any(-3, 3))
    T(c, float(rnd.randint(-99, 99)), float(rnd.randint(-99, 99)))
for c in ('fadd st,st(1)', 'fsub st,st(1)', 'fmul st,st(1)', 'fdiv st,st(1)', 'fdivr st,st(1)'):
    T(c, INF, r_any())
    T(c, -INF, INF)
    T(c, 0.0, r_any())
    T(c, r_any(), 0.0)
    T(c, 0.0, 0.0)
    T(c, -0.0, 0.0)
    T(c, INF, 0.0)
# the 24 bit precision control
for c in ('fadd st,st(1)', 'fmul st,st(1)', 'fdiv st,st(1)', 'fsqrt'):
    for _ in range(4):
        T(c, r_any(), r_pos(), 0x07F)

for c in ('fcom st(1)', 'fcomp st(1)', 'fcompp', 'fcom qword ptr {A}', 'fcomp st(2)',
          'fist word ptr {M}\n ficom word ptr {M}'):
    for _ in range(3):
        T(c, r_any(), r_any())
    a = r_any()
    T(c, a, a)
    T(c, -0.0, 0.0)
    T(c, INF, r_any())
for _ in range(4):
    T('ftst', 0.0, r_any())
T('ftst', 0.0, 0.0)
T('ftst', 0.0, -INF)
for b in (0.0, -0.0, 1.5, -2.25, INF, -INF):
    T('fxam', 1.0, b, kind='c1')
T('fstp st(0)\n fstp st(0)\n fxam', 1.0, 2.0, kind='c1')
T('fsqrt\n fchs\n fsqrt', 1.0, 4.0)      # invalid: the indefinite

for _ in range(6):
    T('fsqrt', 1.0, r_pos(-30, 30))
T('fsqrt', 1.0, -2.0)
T('fsqrt', 1.0, -0.0)
T('fsqrt', 1.0, INF)
for c in ('fabs', 'fchs'):
    for b in (r_any(), -0.0, 0.0, -INF):
        T(c, 1.0, b)
for rc in range(4):
    cw = 0x27F | (rc << 10)
    for b in (r_half(), r_half(), r_any(-3, 30), -0.25, 0.5, -0.5, 2.5, r_any(-3, 3)):
        T('frndint', 1.0, b, cw)
    for c in ('fist word ptr {M}', 'fistp dword ptr {M}', 'fistp qword ptr {M}',
              'fbstp tbyte ptr {M}'):
        for b in (r_half(), r_any(-2, 14), -r_any(-2, 14)):
            T(c, 1.0, b, cw)
    for c in ('fst dword ptr {M}', 'fstp dword ptr {M}\n fld dword ptr {M}'):
        for _ in range(3):
            T(c, 1.0, r_any(-100, 100), cw)
for c, lim in (('fist word ptr {M}', 2**15), ('fistp dword ptr {M}', 2**31),
               ('fistp qword ptr {M}', 2**63)):
    T(c, 1.0, float(lim))
    T(c, 1.0, float(-lim))
    T(c, 1.0, float(lim - 1))
    T(c, 1.0, -INF)
    T(c, 1.0, float(lim) * 3)
for _ in range(3):
    T('fbstp tbyte ptr {M}', 1.0, r_int(60))
T('fbstp tbyte ptr {M}', 1.0, 1e18)
T('fbstp tbyte ptr {M}', 1.0, -999999999999999999.0)
T('fbstp tbyte ptr {M}', 1.0, -0.0)
for c in ('fbstp tbyte ptr {M}\n fbld tbyte ptr {M}', 'fistp qword ptr {M}\n fild qword ptr {M}',
          'fist dword ptr {M}\n fild dword ptr {M}', 'fist word ptr {M}\n fild word ptr {M}',
          'fstp tbyte ptr {M}\n fld tbyte ptr {M}', 'fst qword ptr {M}\n fld qword ptr {M}',
          'fst dword ptr {M}\n fld dword ptr {M}'):
    for b in (r_int(14), r_int(40), r_any(), -0.0):
        T(c, 1.0, b)
for b in (r_any(), 0.0, -INF, INF, r_any(-1000, 1000)):
    T('fstp tbyte ptr {M}', 1.0, b)
    T('fst qword ptr {M}', 1.0, b)
for c in ('fld st(1)', 'fstp st(1)', 'fst st(1)', 'ffree st(0)', 'fdecstp', 'fincstp',
          'fxch st(1)', 'fldpi', 'fldl2t', 'fldl2e', 'fldlg2', 'fldln2', 'fld1', 'fldz',
          'ffree st(1)\n fadd st,st(1)', 'fincstp\n fincstp\n fld st(0)',
          'fld1\n fld1\n fld1\n fld1\n fld1\n fld1\n fld1', 'fnop', 'fnclex'):
    T(c, r_any(), r_any())

for _ in range(8):
    T('fscale', float(rnd.randint(-30, 30)) + rnd.random() * rnd.choice((0, 1)), r_any())
T('fscale', -2.5, r_any())
for b in (r_any(), r_any(-300, 300), 0.0, -0.0, INF, -2.0):
    T('fxtract', 1.0, b)
for _ in range(10):
    a = r_any(-5, 5)
    b = r_any(-10, 40)
    T('fxch st(1)\n fprem', b, a, kind='c1')
T('fxch st(1)\n fprem', 0.0, 3.0, kind='c1')
T('fxch st(1)\n fprem', 3.0, 0.0, kind='c1')
T('fxch st(1)\n fprem', 7.0, -7.0, kind='c1')
for _ in range(10):
    T('f2xm1', 1.0, rnd.uniform(-0.5, 0.5), kind='t')
T('f2xm1', 1.0, 2.0**-40, kind='t')
T('f2xm1', 1.0, 0.0, kind='t')
for _ in range(10):
    T('fyl2x', r_any(-4, 4), r_pos(-30, 30), kind='t')
T('fyl2x', 3.0, 1.0, kind='t')
T('fyl2x', 3.0, 1.0 + 2**-30, kind='t')
T('fyl2x', 3.0, 0.0)
T('fyl2x', 3.0, -1.0)
for _ in range(10):
    T('fyl2xp1', r_any(-4, 4), rnd.uniform(-0.29, 0.29), kind='t')
T('fyl2xp1', 2.0, 2.0**-40, kind='t')
for _ in range(10):
    T('fptan', 1.0, rnd.uniform(0, PI / 4), kind='t')
T('fptan', 1.0, 0.0, kind='t')
for _ in range(10):
    b = r_pos(-5, 5)
    T('fpatan', rnd.uniform(0, b), b, kind='t')
T('fpatan', 1.0, -1.0, kind='t')
T('fpatan', 0.0, 1.0, kind='t')
# the stack: overflow (masked: the indefinite)
T('fld1\n fld1\n fld1\n fld1\n fld1\n fld1\n fld1', 1.0, 2.0)


# the DOS side's comparison: each record against the host's
CMP = ''' mov word ptr [cur], 0
 mov word ptr [pa], offset out
 mov word ptr [pb], offset expd
cmp_next:
 mov si, [pa]
 mov di, [pb]
 mov bx, [cur]
 xor bp, bp
 # the status word's compared bits (C1 too for kind 2)
 mov ax, [si+16]
 xor ax, [di+16]
 mov dx, 0x7D0D
 cmp byte ptr [kinds+bx], 2
 jne 1f
 or dx, 0x0200
1: and ax, dx
 jz 1f
 inc bp
 # the 10 bytes stored
1: add si, 18
 add di, 18
 mov cx, 5
 repe cmpsw
 je 1f
 inc bp
1: mov si, [pa]
 mov di, [pb]
 call cmp_r
 mov si, [pa]
 mov di, [pb]
 add si, 8
 add di, 8
 call cmp_r
 or bp, bp
 jz 2f
 # a failure: its number in the list (the first 12)
 mov ax, [fails]
 inc word ptr [fails]
 cmp ax, 12
 jae 2f
 mov dx, 5
 mul dx
 mov di, offset s_list
 add di, ax
 mov ax, [cur]
 call hex4
2: add word ptr [pa], 28
 add word ptr [pb], 28
 inc word ptr [cur]
 cmp word ptr [cur], %d
 jb cmp_next
 mov ax, [fails]
 mov di, offset s_num
 call hex4
 jmp cmp_done
# the doubles at si, di: equal; or (kind 1) the same sign and within 4
# units in the last place
cmp_r:
 mov ax, [si]
 sub ax, [di]
 mov dx, [si+2]
 sbb dx, [di+2]
 mov cx, [si+4]
 sbb cx, [di+4]
 mov bx, [si+6]
 sbb bx, [di+6]
 push ax
 or ax, dx
 or ax, cx
 or ax, bx
 pop ax
 jz 9f
 push bx
 mov bx, [cur]
 cmp byte ptr [kinds+bx], 1
 pop bx
 jne 8f
 push ax
 mov al, [si+7]
 xor al, [di+7]
 test al, 0x80
 pop ax
 jnz 8f
 test bx, 0x8000
 jz 1f
 not ax
 not dx
 not cx
 not bx
 add ax, 1
 adc dx, 0
 adc cx, 0
 adc bx, 0
1: or bx, cx
 or bx, dx
 jnz 8f
 cmp ax, 4
 jbe 9f
8: inc bp
9: ret
# ax as 4 hex digits at di
hex4:
 mov cx, 4
1: rol ax, 4
 push ax
 and al, 15
 add al, 0x30
 cmp al, 0x39
 jbe 2f
 add al, 7
2: mov [di], al
 inc di
 pop ax
 loop 1b
 ret
cur: .word 0
pa: .word 0
pb: .word 0
cmp_done:
'''


def esc(code, mem):
    s = code.replace('{A}', mem('A')).replace('{M}', mem('M'))
    return '\n'.join(' ' + l.strip() for l in s.split('\n'))


def emit(dos):
    L = []
    w = L.append
    if dos:
        w('# fputest.s - GENERATED by gen_fputest.py: the 287 against the host\'s x87')
        w('.code16\n.intel_syntax noprefix\n.arch i286\n.arch .287\n.text\n.globl _start\n_start:')
    else:
        w('# fpuhost.s - GENERATED by gen_fputest.py')
        w('.intel_syntax noprefix\n.text\n.globl fputests\nfputests:')
    for i, (code, A, B, cw, kind) in enumerate(TESTS):
        if dos:
            def mem(k, i=i):
                if k == 'M':
                    return '[out+%d]' % (i * 28 + 18)
                return '[t%d_%s]' % (i, k)
        else:
            def mem(k, i=i):
                if k == 'M':
                    return '[rip+out+%d]' % (i * 28 + 18)
                return '[rip+t%d_%s]' % (i, k)
        w(' fninit')
        w(' fldcw word ptr %s' % mem('C'))
        w(' fld qword ptr %s' % mem('A'))
        w(' fld qword ptr %s' % mem('B'))
        w(esc(code, mem))
        o = '[out+%d]' % (i * 28) if dos else '[rip+out+%d]' % (i * 28)
        w(' fnstsw word ptr %s' % o.replace(']', '+16]'))
        w(' fstp qword ptr %s' % o)
        w(' fstp qword ptr %s' % o.replace(']', '+8]'))
    w(' fninit')
    if dos and expected:
        w(CMP % len(TESTS))
    if dos:
        w(''' mov ah, 0x3C
 xor cx, cx
 mov dx, offset fname
 int 0x21
 jc 1f
 mov bx, ax
 mov ah, 0x40
 mov cx, %d
 mov dx, offset out
 int 0x21
 mov ah, 0x3E
 int 0x21
 mov dx, offset s_ok
 mov ah, 9
 int 0x21
 cmp word ptr [nexp], 0
 je 1f
 mov dx, offset s_res
 mov ah, 9
 int 0x21
1: mov ax, 0x4C00
 int 0x21
fname: .asciz "FPU.OUT"
s_ok: .ascii "FPUTEST %d tests written to FPU.OUT\\r\\n$"''' % (len(TESTS) * 28, len(TESTS)))
        w('''.align 2
nexp: .word %d
fails: .word 0
s_res: .ascii "FPUTEST %d tests, "
s_num: .ascii "0000 failed (hex) "
s_list: .space 64, 32
 .ascii "\\r\\n$"''' % (1 if expected else 0, len(TESTS)))
        if expected:
            w('kinds: .byte %s' % ','.join(str({'x': 0, 't': 1, 'c1': 2}[t[4]]) for t in TESTS))
            w('expd: .byte %s' % ','.join(str(b) for b in expected))
    else:
        w(' ret\n.data')
    w('.align 2')
    for i, (code, A, B, cw, kind) in enumerate(TESTS):
        w('t%d_A: .byte %s' % (i, ','.join(str(b) for b in struct.pack('<d', A))))
        w('t%d_B: .byte %s' % (i, ','.join(str(b) for b in struct.pack('<d', B))))
        w('t%d_C: .word %d' % (i, cw))
    if dos:
        w('out: .space %d' % (len(TESTS) * 28))
    else:
        w('.globl out\n.bss\nout: .space %d' % (len(TESTS) * 28))
    return '\n'.join(L) + '\n'


open(out + '/fputest.s', 'w').write(emit(True))
open(out + '/fpuhost.s', 'w').write(emit(False))
open(out + '/fpuhost.c', 'w').write('''// fpuhost.c - GENERATED by gen_fputest.py: runs the tests on the host
#include <stdio.h>
extern unsigned char out[];
void fputests(void);
int main(int argc, char** argv)
{
    fputests();
    FILE* f=fopen(argc>1?argv[1]:"host.out","wb");
    fwrite(out,1,%d,f);
    fclose(f);
    return 0;
}
''' % (len(TESTS) * 28))
with open(out + '/fputests.txt', 'w') as f:
    for code, A, B, cw, kind in TESTS:
        f.write('%s\t%r\t%r\t%04x\t%s\n' % (kind, A, B, cw, code.replace('\n', ';')))
print(len(TESTS), 'tests')
