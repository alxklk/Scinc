#!/usr/bin/env python3
# gen_6502.py - writes cpu6502.h, the NMOS 6502/6510 core of c64.cpp:
#
#   python3 gen_6502.py > cpu6502.h
#   python3 gen_6502.py --drive > cpu1541.h
#
# --drive writes the same core for the 1541's CPU: every global and macro
# renamed (rA -> dA, cy -> dcy, CpuRun -> DrvRun, CPU_READ -> DRV_READ...),
# so both CPUs live in one program.
#
# Every bus cycle is a separate read or write, as on the chip, including
# the dummy reads and writes (indexed addressing before the page is fixed,
# read-modify-write writing the old value back, the stack reads of RTS...),
# so I/O registers see what they see on a real C64. All 256 opcodes: the
# undocumented ones too (ANE and LXA with the constant 0xEE), and NMOS
# decimal mode with its flags. Checked against the SingleStepTests 6502
# suite (cputest.cpp), bus cycle by bus cycle.
#
# The program that includes cpu6502.h defines two statements:
#   CPU_READ(v,a)   read the byte at a (0..65535) into the variable v; the
#                   VIC-II can hold the CPU off the bus here by moving cy on
#   CPU_WRITE(a,v)  write v at a
#   CPU_READZ(v,a)  CPU_READ for zero page and stack addresses (never I/O)
#   CPU_WRITEZ(a,v) CPU_WRITE for zero page addresses
#   CPU_WRITES(a,v) CPU_WRITE for the stack page
# and may define CPU_READV(v,a), CPU_READ for an address that is a plain
# variable (used twice instead of copied), CPU_FETCH(v), the read at rPC,
# and CPU_WRITEV(a,v), CPU_WRITEZV(a,v) for a plain variable address and
# value; they default to CPU_READ and CPU_WRITE(Z).
# and may define CPU_TRAP, a statement before every opcode fetch (traps).
# (Statements, not expressions, from when Scinc's ?: could not hold a call;
# nested ifs, not &&: in Scinc they run faster.)

import re
import sys

MODES = {}
TABLE = """
00 BRK imp|01 ORA izx|02 JAM imp|03 SLO izx|04 NOP zp|05 ORA zp|06 ASL zp|07 SLO zp|08 PHP imp|09 ORA imm|0A ASL acc|0B ANC imm|0C NOP abs|0D ORA abs|0E ASL abs|0F SLO abs
10 BPL rel|11 ORA izy|12 JAM imp|13 SLO izy|14 NOP zpx|15 ORA zpx|16 ASL zpx|17 SLO zpx|18 CLC imp|19 ORA aby|1A NOP imp|1B SLO aby|1C NOP abx|1D ORA abx|1E ASL abx|1F SLO abx
20 JSR abs|21 AND izx|22 JAM imp|23 RLA izx|24 BIT zp|25 AND zp|26 ROL zp|27 RLA zp|28 PLP imp|29 AND imm|2A ROL acc|2B ANC imm|2C BIT abs|2D AND abs|2E ROL abs|2F RLA abs
30 BMI rel|31 AND izy|32 JAM imp|33 RLA izy|34 NOP zpx|35 AND zpx|36 ROL zpx|37 RLA zpx|38 SEC imp|39 AND aby|3A NOP imp|3B RLA aby|3C NOP abx|3D AND abx|3E ROL abx|3F RLA abx
40 RTI imp|41 EOR izx|42 JAM imp|43 SRE izx|44 NOP zp|45 EOR zp|46 LSR zp|47 SRE zp|48 PHA imp|49 EOR imm|4A LSR acc|4B ALR imm|4C JMP abs|4D EOR abs|4E LSR abs|4F SRE abs
50 BVC rel|51 EOR izy|52 JAM imp|53 SRE izy|54 NOP zpx|55 EOR zpx|56 LSR zpx|57 SRE zpx|58 CLI imp|59 EOR aby|5A NOP imp|5B SRE aby|5C NOP abx|5D EOR abx|5E LSR abx|5F SRE abx
60 RTS imp|61 ADC izx|62 JAM imp|63 RRA izx|64 NOP zp|65 ADC zp|66 ROR zp|67 RRA zp|68 PLA imp|69 ADC imm|6A ROR acc|6B ARR imm|6C JMP ind|6D ADC abs|6E ROR abs|6F RRA abs
70 BVS rel|71 ADC izy|72 JAM imp|73 RRA izy|74 NOP zpx|75 ADC zpx|76 ROR zpx|77 RRA zpx|78 SEI imp|79 ADC aby|7A NOP imp|7B RRA aby|7C NOP abx|7D ADC abx|7E ROR abx|7F RRA abx
80 NOP imm|81 STA izx|82 NOP imm|83 SAX izx|84 STY zp|85 STA zp|86 STX zp|87 SAX zp|88 DEY imp|89 NOP imm|8A TXA imp|8B ANE imm|8C STY abs|8D STA abs|8E STX abs|8F SAX abs
90 BCC rel|91 STA izy|92 JAM imp|93 SHA izy|94 STY zpx|95 STA zpx|96 STX zpy|97 SAX zpy|98 TYA imp|99 STA aby|9A TXS imp|9B TAS aby|9C SHY abx|9D STA abx|9E SHX aby|9F SHA aby
A0 LDY imm|A1 LDA izx|A2 LDX imm|A3 LAX izx|A4 LDY zp|A5 LDA zp|A6 LDX zp|A7 LAX zp|A8 TAY imp|A9 LDA imm|AA TAX imp|AB LXA imm|AC LDY abs|AD LDA abs|AE LDX abs|AF LAX abs
B0 BCS rel|B1 LDA izy|B2 JAM imp|B3 LAX izy|B4 LDY zpx|B5 LDA zpx|B6 LDX zpy|B7 LAX zpy|B8 CLV imp|B9 LDA aby|BA TSX imp|BB LAS aby|BC LDY abx|BD LDA abx|BE LDX aby|BF LAX aby
C0 CPY imm|C1 CMP izx|C2 NOP imm|C3 DCP izx|C4 CPY zp|C5 CMP zp|C6 DEC zp|C7 DCP zp|C8 INY imp|C9 CMP imm|CA DEX imp|CB SBX imm|CC CPY abs|CD CMP abs|CE DEC abs|CF DCP abs
D0 BNE rel|D1 CMP izy|D2 JAM imp|D3 DCP izy|D4 NOP zpx|D5 CMP zpx|D6 DEC zpx|D7 DCP zpx|D8 CLD imp|D9 CMP aby|DA NOP imp|DB DCP aby|DC NOP abx|DD CMP abx|DE DEC abx|DF DCP abx
E0 CPX imm|E1 SBC izx|E2 NOP imm|E3 ISC izx|E4 CPX zp|E5 SBC zp|E6 INC zp|E7 ISC zp|E8 INX imp|E9 SBC imm|EA NOP imp|EB SBC imm|EC CPX abs|ED SBC abs|EE INC abs|EF ISC abs
F0 BEQ rel|F1 SBC izy|F2 JAM imp|F3 ISC izy|F4 NOP zpx|F5 SBC zpx|F6 INC zpx|F7 ISC zpx|F8 SED imp|F9 SBC aby|FA NOP imp|FB ISC aby|FC NOP abx|FD SBC abx|FE INC abx|FF ISC abx
"""
for row in TABLE.strip().split('\n'):
    for cell in row.split('|'):
        c, m, mode = cell.split()
        MODES[int(c, 16)] = (m, mode)

READS = {'LDA', 'LDX', 'LDY', 'LAX', 'ORA', 'AND', 'EOR', 'ADC', 'SBC', 'CMP', 'CPX', 'CPY', 'BIT', 'NOP', 'LAS'}
WRITES = {'STA', 'STX', 'STY', 'SAX', 'SHA', 'SHX', 'SHY', 'TAS'}
RMWS = {'ASL', 'LSR', 'ROL', 'ROR', 'INC', 'DEC', 'SLO', 'RLA', 'SRE', 'RRA', 'DCP', 'ISC'}



def rd(var, addr, zp=False):
    # CPU_READV: the address is a plain variable, so the macro may use it
    # twice instead of copying it
    if not zp and addr == 'rPC':
        return 'CPU_FETCH(%s) ++cy;' % var
    if not zp and re.match(r'^[A-Za-z_]\w*$', addr):
        return 'CPU_READV(%s,%s) ++cy;' % (var, addr)
    return 'CPU_READ%s(%s,%s) ++cy;' % ('Z' if zp else '', var, addr)


def wr(addr, val, zp=False):
    # CPU_WRITEV, CPU_WRITEZV: address and value are plain variables
    simple = re.match(r'^[A-Za-z_]\w*$', addr) and re.match(r'^[A-Za-z_]\w*$', val)
    return 'CPU_WRITE%s%s(%s,%s) ++cy;' % ('Z' if zp else '', 'V' if simple else '', addr, val)


def fetch(var):
    return rd(var, 'rPC') + ' rPC=(rPC+1)&65535;'


def push(val):
    return 'CPU_WRITES(256+rS,%s) rS=(rS-1)&255; ++cy;' % val


def pull(var):
    return 'rS=(rS+1)&255; CPU_READZ(%s,256+rS) ++cy;' % var


NZ = lambda r: 'fN=%s; fZ=%s;' % (r, r)

ADC = """if(fD==0){ t=rA+v+fC; fV=(rA^t)&(v^t)&0x80; fC=t>>8; rA=t&255; fN=rA; fZ=rA; }
else { lo=(rA&15)+(v&15)+fC; if(lo>9) lo=lo+6;
  if(lo<=15) t=(lo&15)+(rA&0xf0)+(v&0xf0); else t=(lo&15)+(rA&0xf0)+(v&0xf0)+0x10;
  fZ=(rA+v+fC)&255; fN=t; fV=(rA^t)&(rA^v^0x80)&0x80;
  if((t&0x1f0)>0x90) t=t+0x60;
  fC=0; if((t&0xff0)>0xf0) fC=1;
  rA=t&255; }"""

SBC = """t=rA-v-1+fC;
if(fD==0){ fV=(rA^t)&(rA^v)&0x80; fC=0; if(t>=0) fC=1; rA=t&255; fN=rA; fZ=rA; }
else { lo=(rA&15)-(v&15)-1+fC;
  if((lo&0x10)!=0) hi=((lo-6)&15)|((rA&0xf0)-(v&0xf0)-0x10); else hi=(lo&15)|((rA&0xf0)-(v&0xf0));
  if((hi&0x100)!=0) hi=hi-0x60;
  fV=(rA^t)&(rA^v)&0x80; fC=0; if(t>=0) fC=1; fN=t&255; fZ=t&255;
  rA=hi&255; }"""


def cmp(reg):
    return 't=%s-v; fC=0; if(t>=0) fC=1; fN=t&255; fZ=t&255;' % reg


def read_op(m):
    return {
        'LDA': 'rA=v; ' + NZ('v'),
        'LDX': 'rX=v; ' + NZ('v'),
        'LDY': 'rY=v; ' + NZ('v'),
        'LAX': 'rA=v; rX=v; ' + NZ('v'),
        'ORA': 'rA=rA|v; ' + NZ('rA'),
        'AND': 'rA=rA&v; ' + NZ('rA'),
        'EOR': 'rA=rA^v; ' + NZ('rA'),
        'ADC': ADC,
        'SBC': SBC,
        'CMP': cmp('rA'),
        'CPX': cmp('rX'),
        'CPY': cmp('rY'),
        'BIT': 'fZ=rA&v; fN=v; fV=v&0x40;',
        'NOP': '',
        'LAS': 't=v&rS; rA=t; rX=t; rS=t; ' + NZ('t'),
    }[m]


# read-modify-write: v is the old value, w the new one
def rmw_op(m):
    return {
        'ASL': 'fC=v>>7; w=(v<<1)&255; ' + NZ('w'),
        'LSR': 'fC=v&1; w=v>>1; ' + NZ('w'),
        'ROL': 'w=((v<<1)|fC)&255; fC=v>>7; ' + NZ('w'),
        'ROR': 'w=(v>>1)|(fC<<7); fC=v&1; ' + NZ('w'),
        'INC': 'w=(v+1)&255; ' + NZ('w'),
        'DEC': 'w=(v-1)&255; ' + NZ('w'),
        'SLO': 'fC=v>>7; w=(v<<1)&255; rA=rA|w; ' + NZ('rA'),
        'RLA': 'w=((v<<1)|fC)&255; fC=v>>7; rA=rA&w; ' + NZ('rA'),
        'SRE': 'fC=v&1; w=v>>1; rA=rA^w; ' + NZ('rA'),
        'RRA': 'w=(v>>1)|(fC<<7); fC=v&1; v=w; ' + ADC,
        'DCP': 'w=(v-1)&255; t=rA-w; fC=0; if(t>=0) fC=1; fN=t&255; fZ=t&255;',
        'ISC': 'w=(v+1)&255; v=w; ' + SBC,
    }[m]


def store_val(m):
    return {'STA': 'rA', 'STX': 'rX', 'STY': 'rY', 'SAX': '(rA&rX)'}[m]


# The SH* stores write reg & (high byte of the base address + 1); when the
# index crosses a page, that value also becomes the high byte of the address.
SH = {'SHA': '(rA&rX)', 'SHX': 'rX', 'SHY': 'rY', 'TAS': 'rS'}


def addr_code(mode, kind, m):
    """Code that leaves the effective address in ea, doing the cycles up to
    (not including) the final access. For SH* stores also sets v."""
    L = []
    if mode == 'zp':
        L.append(fetch('ea'))
    elif mode in ('zpx', 'zpy'):
        idx = 'rX' if mode == 'zpx' else 'rY'
        L.append(fetch('t'))
        L.append(rd('v', 't', True))
        L.append('ea=(t+%s)&255;' % idx)
    elif mode == 'abs':
        L.append(fetch('lo'))
        L.append(fetch('hi'))
        L.append('ea=lo|(hi<<8);')
    elif mode in ('abx', 'aby', 'izy'):
        idx = 'rX' if mode == 'abx' else 'rY'
        if mode == 'izy':
            L.append(fetch('t'))
            L.append(rd('lo', 't', True))
            L.append(rd('hi', '(t+1)&255', True))
        else:
            L.append(fetch('lo'))
            L.append(fetch('hi'))
        L.append('lo=lo+%s; ea=(hi<<8)|(lo&255);' % idx)
        if kind == 'read':
            # the read before the page is fixed is the real one if no cross
            L.append(rd('v', 'ea'))
            L.append('if(lo>255){ ea=(ea+256)&65535; ' + rd('v', 'ea') + ' }')
            return L, True
        L.append(rd('v', 'ea'))
        if m in SH:
            if m == 'TAS':
                L.append('rS=rA&rX;')
            L.append('v=%s&(hi+1);' % SH[m])
            L.append('if(lo>255) ea=(v<<8)|(ea&255);')
        else:
            L.append('if(lo>255) ea=(ea+256)&65535;')
    elif mode == 'izx':
        L.append(fetch('t'))
        L.append(rd('v', 't', True))
        L.append('t=(t+rX)&255;')
        L.append(rd('lo', 't', True))
        L.append(rd('hi', '(t+1)&255', True))
        L.append('ea=lo|(hi<<8);')
    return L, False


def gen(op):
    m, mode = MODES[op]
    L = []
    if m == 'JAM':
        # reads the next byte, then the CPU is stuck until a reset
        L.append(rd('v', 'rPC'))
        L.append('jam=1; pend=1; cy=cpuEnd;')
        return L
    if mode == 'rel':
        cond = {'BPL': '(fN&0x80)==0', 'BMI': '(fN&0x80)!=0', 'BVC': 'fV==0', 'BVS': 'fV!=0',
                'BCC': 'fC==0', 'BCS': 'fC!=0', 'BNE': 'fZ!=0', 'BEQ': 'fZ==0'}[m]
        L.append(fetch('t'))
        L.append('if(%s){' % cond)
        L.append('  ' + rd('v', 'rPC'))
        L.append('  if(t>=128) t=t-256;')
        L.append('  ea=(rPC+t)&65535;')
        # a taken branch that stays on its page polls interrupts before its
        # third cycle: one that came during it waits an instruction more
        L.append('  if(((ea^rPC)&0xff00)!=0){ ' + rd('v', '(rPC&0xff00)|(ea&255)') + ' }')
        L.append('  else brPoll=cy;')
        L.append('  rPC=ea;')
        L.append('}')
        return L
    if mode in ('imp', 'acc'):
        if m == 'BRK':
            L.append(rd('v', 'rPC') + ' rPC=(rPC+1)&65535;')
            L.append(push('rPC>>8'))
            L.append(push('rPC&255'))
            L.append('t=PackP()|0x10;')
            L.append(push('t'))
            L.append('fI=1;')
            L.append('t=0xfffe;')
            L.append('CPU_SYNC')
            L.append('if(nmiPend!=0) if(nmiAt<=cy-HIJACK){ nmiPend=0; t=0xfffa; }')
            L.append(rd('lo', 't'))
            L.append(rd('hi', 't+1'))
            L.append('rPC=lo|(hi<<8);')
            L.append('noPoll=1; pend=1;')
            return L
        if m == 'RTI':
            L.append(rd('v', 'rPC'))
            L.append(rd('v', '256+rS', True))
            L.append(pull('t'))
            L.append('UnpackP(t);')
            L.append(pull('lo'))
            L.append(pull('hi'))
            L.append('rPC=lo|(hi<<8);')
            return L
        if m == 'RTS':
            L.append(rd('v', 'rPC'))
            L.append(rd('v', '256+rS', True))
            L.append(pull('lo'))
            L.append(pull('hi'))
            L.append('rPC=lo|(hi<<8);')
            L.append(rd('v', 'rPC') + ' rPC=(rPC+1)&65535;')
            return L
        if m in ('PHA', 'PHP'):
            L.append(rd('v', 'rPC'))
            L.append(push('rA' if m == 'PHA' else '(PackP()|0x10)'))
            return L
        if m in ('PLA', 'PLP'):
            L.append(rd('v', 'rPC'))
            L.append(rd('v', '256+rS', True))
            L.append(pull('t'))
            if m == 'PLA':
                L.append('rA=t; ' + NZ('t'))
            else:
                L.append('iOld=fI; iDelay=1; pend=1; UnpackP(t);')
            return L
        # two-cycle instructions: the second cycle reads the next byte
        L.append(rd('v', 'rPC'))
        body = {
            'CLC': 'fC=0;', 'SEC': 'fC=1;', 'CLV': 'fV=0;', 'CLD': 'fD=0;', 'SED': 'fD=1;',
            'CLI': 'iOld=fI; iDelay=1; pend=1; fI=0;', 'SEI': 'iOld=fI; iDelay=1; pend=1; fI=1;',
            'TAX': 'rX=rA; ' + NZ('rA'), 'TAY': 'rY=rA; ' + NZ('rA'),
            'TXA': 'rA=rX; ' + NZ('rA'), 'TYA': 'rA=rY; ' + NZ('rA'),
            'TSX': 'rX=rS; ' + NZ('rS'), 'TXS': 'rS=rX;',
            'INX': 'rX=(rX+1)&255; ' + NZ('rX'), 'INY': 'rY=(rY+1)&255; ' + NZ('rY'),
            'DEX': 'rX=(rX-1)&255; ' + NZ('rX'), 'DEY': 'rY=(rY-1)&255; ' + NZ('rY'),
            'NOP': '',
        }
        if mode == 'acc':
            L.append('v=rA; ' + rmw_op(m) + ' rA=w;')
        else:
            L.append(body[m])
        return L
    if mode == 'imm':
        L.append(fetch('v'))
        if m == 'ANC':
            L.append('rA=rA&v; ' + NZ('rA') + ' fC=rA>>7;')
        elif m == 'ALR':
            L.append('t=rA&v; fC=t&1; rA=t>>1; ' + NZ('rA'))
        elif m == 'ARR':
            L.append("""t=rA&v;
if(fD==0){ t=(t>>1)|(fC<<7); rA=t; fN=t; fZ=t; fC=(t>>6)&1; fV=(t^(t<<1))&0x40; }
else { hi=t; t=(t>>1)|(fC<<7); fN=t; fZ=t; fV=(t^hi)&0x40;
  if(((hi&15)+(hi&1))>5) t=(t&0xf0)|((t+6)&15);
  if(((hi&0xf0)+(hi&0x10))>0x50){ t=(t&15)|((t+0x60)&0xf0); fC=1; } else fC=0;
  rA=t&255; }""")
        elif m == 'ANE':
            L.append('rA=(rA|0xee)&rX&v; ' + NZ('rA'))
        elif m == 'LXA':
            L.append('rA=(rA|0xee)&v; rX=rA; ' + NZ('rA'))
        elif m == 'SBX':
            L.append('t=(rA&rX)-v; fC=0; if(t>=0) fC=1; rX=t&255; ' + NZ('rX'))
        else:
            L.append(read_op(m))
        return L
    if m == 'JMP':
        if mode == 'abs':
            L.append(fetch('lo'))
            L.append(rd('hi', 'rPC'))
            L.append('rPC=lo|(hi<<8);')
        else:
            L.append(fetch('lo'))
            L.append(fetch('hi'))
            L.append(rd('t', 'lo|(hi<<8)'))
            L.append(rd('v', '((lo+1)&255)|(hi<<8)'))
            L.append('rPC=t|(v<<8);')
        return L
    if m == 'JSR':
        L.append(fetch('lo'))
        L.append(rd('v', '256+rS', True))
        L.append(push('rPC>>8'))
        L.append(push('rPC&255'))
        L.append(rd('hi', 'rPC'))
        L.append('rPC=lo|(hi<<8);')
        return L
    kind = 'read' if m in READS else ('write' if m in WRITES else 'rmw')
    A, done = addr_code(mode, kind, m)
    L += A
    zp = mode in ('zp', 'zpx', 'zpy')
    if kind == 'read':
        if not done:
            L.append(rd('v', 'ea', zp))
        L.append(read_op(m))
    elif kind == 'write':
        if m in SH:
            if mode == 'izy' or mode in ('abx', 'aby'):
                L.append(wr('ea', 'v'))
            else:
                raise Exception(m + mode)
        else:
            L.append(wr('ea', store_val(m), zp))
    else:
        L.append(rd('v', 'ea', zp))
        L.append(wr('ea', 'v', zp))
        L.append(rmw_op(m))
        L.append(wr('ea', 'w', zp))
    return L


def main():
    out = []
    w = out.append
    w('// cpu6502.h - generated by gen_6502.py: do not edit, change the generator.')
    w('// The NMOS 6502/6510 with every bus cycle; see gen_6502.py for the contract.')
    w('#ifndef CPU_FETCH')
    w('#define CPU_FETCH(v) CPU_READV(v,rPC)')
    w('#endif')
    w('#ifndef CPU_WRITEV')
    w('#define CPU_WRITEV(a,v) CPU_WRITE(a,v)')
    w('#define CPU_WRITEZV(a,v) CPU_WRITEZ(a,v)')
    w('#endif')
    w('#ifndef CPU_READV')
    w('#define CPU_READV(v,a) CPU_READ(v,a)')
    w('#endif')
    w('#ifndef CPU_TRAP')
    w('#define CPU_TRAP')
    w('#endif')
    w('')
    w('int rA=0;')
    w('int rX=0;')
    w('int rY=0;')
    w('int rS=0;')
    w('int rPC=0;')
    w('int fN=0;      // N = bit 7')
    w('int fZ=1;      // Z = (fZ==0)')
    w('int fC=0;')
    w('int fV=0;      // V = (fV!=0)')
    w('int fD=0;')
    w('int fI=1;')
    w('int cy=0;      // the cycle counter')
    w('int jam=0;     // a JAM opcode stopped the CPU')
    w('int irqLine=0; // IRQ sources holding the line low (bits)')
    w('int irqAt=0;   // the cycle the line went low')
    w('int nmiPend=0; // an NMI edge waits')
    w('int nmiAt=0;   // the cycle of the edge')
    w('int iDelay=0;  // CLI/SEI/PLP: the interrupt poll still sees the old I')
    w('int iOld=0;')
    w('int brPoll=-1000000; // the cycle a taken branch on its page ended on')
    w('int noPoll=0;  // an interrupt sequence or BRK just ended')
    w('// set when any of jam, noPoll, nmiPend, irqLine or iDelay may have been set')
    w('// (the machine sets it too): only then is the interrupt poll run')
    w('int pend=0;')
    w('#define HIJACK 2')
    w('')
    w('void CpuClear(){')
    w('    rA=0; rX=0; rY=0; rS=0; rPC=0; fN=0; fZ=1; fC=0; fV=0; fD=0; fI=1;')
    w('    cy=0; jam=0; irqLine=0; irqAt=0; nmiPend=0; nmiAt=0; iDelay=0; iOld=0; brPoll=-1000000; noPoll=0; pend=0;')
    w('}')
    w('')
    w('int PackP(){')
    w('    int p=0x20|fC;')
    w('    if((fN&0x80)!=0) p=p|0x80;')
    w('    if(fV!=0) p=p|0x40;')
    w('    if(fD!=0) p=p|8;')
    w('    if(fI!=0) p=p|4;')
    w('    if((fZ&255)==0) p=p|2;')
    w('    return p;')
    w('}')
    w('')
    w('void UnpackP(int p){')
    w('    fN=p; fV=p&0x40; fD=(p>>3)&1; fI=(p>>2)&1; fC=p&1;')
    w('    fZ=1; if((p&2)!=0) fZ=0;')
    w('}')
    w('')
    w('// RESET: the stack pointer goes down by 3 (no writes), I is set, the')
    w('// vector at FFFC is read')
    w('void CpuReset(){')
    w('    rS=(rS-3)&255; fI=1; fD=0; jam=0; iDelay=0; nmiPend=0; pend=1;')
    w('    int lo=0;')
    w('    int hi=0;')
    w('    CPU_READ(lo,0xfffc)')
    w('    CPU_READ(hi,0xfffd)')
    w('    rPC=lo|(hi<<8);')
    w('    cy=cy+7;')
    w('}')
    w('')
    w('// runs instructions until cy reaches cyEnd (the last may go past it);')
    w('// the machine may bring cpuEnd nearer while it runs (a timer started)')
    w('int cpuEnd=0;')
    w('void CpuRun(int cyEnd){')
    w('    cpuEnd=cyEnd;')
    w('    int op=0;')
    w('    int v=0;')
    w('    int w=0;')
    w('    int t=0;')
    w('    int lo=0;')
    w('    int hi=0;')
    w('    int ea=0;')
    w('    while(cy<cpuEnd){')
    w('        // nothing pending (the usual case): straight to the opcode')
    w('        if(pend!=0){')
    w('            if(jam!=0){ cy=cpuEnd; break; }')
    w('            // interrupts, polled before the next opcode fetch: NMI first; an')
    w('            // IRQ only if the line went low before the last cycle of the')
    w('            // previous instruction, and with I as it was before CLI/SEI/PLP')
    w('            t=0;')
    w('            lo=cy-2;')
    w('            // the first instruction of a handler always runs')
    w('            if(noPoll!=0){ noPoll=0; lo=-0x40000000; }')
    w('            // after a taken branch that stayed on its page: one cycle earlier')
    w('            if(brPoll==cy) lo=cy-3;')
    w('            if(nmiPend!=0) if(nmiAt<=lo){ nmiPend=0; t=0xfffa; }')
    w('            if(t==0){')
    w('                if(irqLine!=0) if(irqAt<=lo){')
    w('                    v=fI; if(iDelay!=0) v=iOld;')
    w('                    if(v==0) t=0xfffe;')
    w('                }')
    w('            }')
    w('            iDelay=0;')
    w('            pend=jam|noPoll|nmiPend|irqLine;')
    w('            if(t!=0){')
    w('                ' + rd('v', 'rPC'))
    w('                ' + rd('v', 'rPC'))
    w('                ' + push('rPC>>8'))
    w('                ' + push('rPC&255'))
    w('                v=PackP();')
    w('                ' + push('v'))
    w('                fI=1;')
    w('                CPU_SYNC')
    w('                if(t==0xfffe) if(nmiPend!=0) if(nmiAt<=cy-HIJACK){ nmiPend=0; t=0xfffa; }')
    w('                ' + rd('lo', 't'))
    w('                ' + rd('hi', 't+1'))
    w('                rPC=lo|(hi<<8);')
    w('                noPoll=1; pend=1;')
    w('                continue;')
    w('            }')
    w('        }')
    w('        CPU_TRAP')
    w('        ' + fetch('op'))
    w('        switch(op){')
    for op in range(256):
        m, mode = MODES[op]
        w('        case %d: { // %02X %s %s' % (op, op, m, mode))
        for line in gen(op):
            for sub in line.split('\n'):
                w('            ' + sub)
        w('        } break;')
    w('        }')
    w('    }')
    w('}')
    text = '\n'.join(out)
    if '--drive' in sys.argv:
        text = drive_names(text)
    print(text)


# the names of the drive's core: globals and functions get a d/Drv prefix,
# the macros DRV_ instead of CPU_
def drive_names(text):
    text = text.replace('// cpu6502.h - generated by gen_6502.py: do not edit, change the generator.',
                        '// cpu1541.h - generated by gen_6502.py --drive: do not edit, change the generator.\n'
                        '// The 1541\'s 6502: cpu6502.h with every name prefixed (d, Drv, DRV_).')
    names = set(re.findall(r'^int (\w+)', text, re.M)) | set(re.findall(r'^void (\w+)', text, re.M))
    names |= {'HIJACK'}
    funcs = {'CpuClear': 'DrvClear', 'PackP': 'DrvPackP', 'UnpackP': 'DrvUnpackP',
             'CpuReset': 'DrvReset', 'CpuRun': 'DrvRun'}
    def ren(m):
        w = m.group(0)
        if w in funcs:
            return funcs[w]
        if w.startswith('CPU_'):
            return 'DRV_' + w[4:]
        if w in names:
            return 'd' + w
        return w
    return re.sub(r'\b(CPU_\w+|' + '|'.join(sorted(names, key=len, reverse=True)) + r')\b', ren, text)


main()
