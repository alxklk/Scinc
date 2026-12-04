#!/usr/bin/env python3
"""Generates z80.h, the Z80 CPU core of the ZX Spectrum emulator, in Scinc.

    python3 gen_z80.py > z80.h

The core is one big switch per opcode table (base, CB, ED, DD/FD, DDCB/FDCB)
because Scinc compiles a switch to a jump table and every function call costs
about as much as a dozen simple statements. The flag rules, MEMPTR (WZ) and Q
follow the NMOS Z80 as documented by Sean Young's "The Undocumented Z80
Documented" and the FUSE test suite.

Time advances access by access, as on the real bus: before every memory
access, and before every internal cycle that keeps an address on the bus,
CM(address) is applied, which on a Spectrum adds the ULA's contention delay
when the address is in contended memory. The sequences are the ones of the
FUSE core, checked against the contention events of its test suite.

The including file must define, before including z80.h:
    RD(a)        read a byte, a in 0..65535
    WR(a, v)     write a byte (a block statement)
    CM(a)        contention for an access to address a at T-state zT
                 (a statement; may be empty)
    CP(port)     contention of an I/O cycle at zT (a statement)
    int PortIn(int port);  void PortOut(int port, int v);
                 called with zT at the T-state of the port access; the
                 port's own contention is done by the core (IoPre/IoPost)
    int IoContended(int port)  1 when the high byte addresses contended memory
    Z80_HOOK_08  code run at the start of EX AF,AF' (the tape save trap)
    Z80_HOOK_C0  code run at the start of RET NZ (the tape load trap)
                 both may be empty
    Z80_M1       code run before each instruction's opcode fetch, with zPC
                 at the instruction (the TR-DOS ROM paging); optional
"""

R8 = ['zB', 'zC', 'zD', 'zE', 'zH', 'zL', None, 'zA']   # None = (HL)

# condition codes: NZ Z NC C PO PE P M
CC = ['(zF&0x40)==0', '(zF&0x40)!=0', '(zF&1)==0', '(zF&1)!=0',
      '(zF&4)==0', '(zF&4)!=0', '(zF&0x80)==0', '(zF&0x80)!=0']

IR = '((zI<<8)|(zR&127)|zR7)'   # the address on the bus in internal cycles


class Mode:
    """HL, IX or IY: which register pair the H, L and (HL) operands mean."""
    def __init__(self, name):
        self.name = name
        if name == 'HL':
            self.hi, self.lo = 'zH', 'zL'
        elif name == 'IX':
            self.hi, self.lo = 'zXH', 'zXL'
        else:
            self.hi, self.lo = 'zYH', 'zYL'

    def pair(self):
        return '((%s<<8)|%s)' % (self.hi, self.lo)

    def idx(self):
        return self.name != 'HL'


# ---- timing steps ---------------------------------------------------------------
def t(addr, n):
    """an access (or internal cycle) of n T-states with addr on the bus"""
    return 'CM(%s) zT+=%d; ' % (addr, n)


def nm(addr, k):
    """k one-T internal cycles with addr on the bus"""
    return ('CM(%s) zT+=1; ' % addr) * k


def inc_pc():
    return 'zPC=(zPC+1)&65535; '


def fetch8(var):
    return t('zPC', 3) + 'int %s=RD(zPC); ' % var + inc_pc()


def fetch16(var):
    return (t('zPC', 3) + 'int %s=RD(zPC); ' % var + inc_pc() +
            t('zPC', 3) + '%s=%s|(RD(zPC)<<8); ' % (var, var) + inc_pc())


def rd(addr, var):
    return t(addr, 3) + '%s=RD(%s); ' % (var, addr)


def wr(addr, val):
    return t(addr, 3) + 'WR(%s,%s); ' % (addr, val)


def ea_code(m, extra_n=False):
    """Code computing int ea for (HL) / (IX+d). For IX/IY the displacement
    read is followed by 5 internal cycles (or, when extra_n, the n operand
    of LD (IX+d),n is read and then 2 internal cycles)."""
    if not m.idx():
        return 'int ea=(zH<<8)|zL; '
    c = t('zPC', 3) + 'int dd=RD(zPC); '
    if extra_n:
        c += inc_pc() + t('zPC', 3) + 'int n=RD(zPC); ' + nm('zPC', 2) + inc_pc()
    else:
        c += nm('zPC', 5) + inc_pc()
    return c + 'if(dd>127) dd-=256; int ea=(%s+dd)&65535; zWZ=ea; ' % m.pair()


def reg8(m, k, with_mem):
    if k == 4 and not with_mem:
        return m.hi
    if k == 5 and not with_mem:
        return m.lo
    return R8[k]


def set_pair(name, m, expr):
    if name == 'SP':
        return 'zSP=%s; ' % expr
    if name == 'HL':
        h, l = m.hi, m.lo
    elif name == 'AF':
        h, l = 'zA', 'zF'
    else:
        h, l = 'z' + name[0], 'z' + name[1]
    return '%s=(%s)>>8; %s=(%s)&255; ' % (h, expr, l, expr)


def get_pair(name, m):
    if name == 'SP':
        return 'zSP'
    if name == 'HL':
        return m.pair()
    if name == 'AF':
        return '((zA<<8)|zF)'
    return '((z%s<<8)|z%s)' % (name[0], name[1])


RP = ['BC', 'DE', 'HL', 'SP']
RP2 = ['BC', 'DE', 'HL', 'AF']


def push(hi, lo):
    return ('zSP=(zSP-1)&65535; ' + wr('zSP', hi) +
            'zSP=(zSP-1)&65535; ' + wr('zSP', lo))


def pop(hi, lo):
    """hi/lo are targets, may be 'int x' declarations"""
    return (t('zSP', 3) + '%s=RD(zSP); zSP=(zSP+1)&65535; ' % lo +
            t('zSP', 3) + '%s=RD(zSP); zSP=(zSP+1)&65535; ' % hi)


def alu(k, v):
    if k in (0, 1):
        carry = '+(zF&1)' if k == 1 else ''
        return ('int t=zA+%s%s; int lk=((zA&0x88)>>3)|((%s&0x88)>>2)|((t&0x88)>>1); '
                'zA=t&255; zF=((t>>8)&1)|hcA[lk&7]|ovA[lk>>4]|sz53[zA]; zQ=zF; '
                % (v, carry, v))
    if k in (2, 3):
        carry = '-(zF&1)' if k == 3 else ''
        return ('int t=zA-%s%s; int lk=((zA&0x88)>>3)|((%s&0x88)>>2)|((t&0x88)>>1); '
                'zA=t&255; zF=((t>>8)&1)|2|hcS[lk&7]|ovS[lk>>4]|sz53[zA]; zQ=zF; '
                % (v, carry, v))
    if k == 4:
        return 'zA=zA&%s; zF=0x10|sz53p[zA]; zQ=zF; ' % v
    if k == 5:
        return 'zA=zA^%s; zF=sz53p[zA]; zQ=zF; ' % v
    if k == 6:
        return 'zA=zA|%s; zF=sz53p[zA]; zQ=zF; ' % v
    return ('int t=zA-%s; int lk=((zA&0x88)>>3)|((%s&0x88)>>2)|((t&0x88)>>1); '
            'int cf=(t>>8)&1; if(t==0) cf=0x40; '
            'zF=cf|2|hcS[lk&7]|ovS[lk>>4]|(%s&0x28)|(t&0x80); zQ=zF; '
            % (v, v, v))


def inc8(x):
    return '%s=(%s+1)&255; zF=(zF&1)|sz53[%s]|incF[%s]; zQ=zF; ' % (x, x, x, x)


def dec8(x):
    return '%s=(%s-1)&255; zF=(zF&1)|sz53[%s]|decF[%s]; zQ=zF; ' % (x, x, x, x)


def rot(k, x):
    return [
        '%s=((%s<<1)|(%s>>7))&255; zF=(%s&1)|sz53p[%s]; zQ=zF; ' % (x, x, x, x, x),
        'zF=%s&1; %s=((%s>>1)|(%s<<7))&255; zF=zF|sz53p[%s]; zQ=zF; ' % (x, x, x, x, x),
        'int ot=%s; %s=((%s<<1)|(zF&1))&255; zF=(ot>>7)|sz53p[%s]; zQ=zF; ' % (x, x, x, x),
        'int ot=%s; %s=(%s>>1)|((zF&1)<<7); zF=(ot&1)|sz53p[%s]; zQ=zF; ' % (x, x, x, x),
        'zF=%s>>7; %s=(%s<<1)&255; zF=zF|sz53p[%s]; zQ=zF; ' % (x, x, x, x),
        'zF=%s&1; %s=(%s&0x80)|(%s>>1); zF=zF|sz53p[%s]; zQ=zF; ' % (x, x, x, x, x),
        'zF=%s>>7; %s=((%s<<1)|1)&255; zF=zF|sz53p[%s]; zQ=zF; ' % (x, x, x, x),
        'zF=%s&1; %s=%s>>1; zF=zF|sz53p[%s]; zQ=zF; ' % (x, x, x, x),
    ][k]


def bit(b, x, f35):
    s = 'zF=(zF&1)|0x10|(%s&0x28); if((%s&%d)==0) zF=zF|0x44; ' % (f35, x, 1 << b)
    if b == 7:
        s += 'if((%s&0x80)!=0) zF=zF|0x80; ' % x
    return s + 'zQ=zF; '


def port_in(port, var):
    return 'IoPre(%s); int %s=PortIn(%s); IoPost(%s); ' % (port, var, port, port)


def port_out(port, val):
    return 'IoPre(%s); PortOut(%s,%s); IoPost(%s); ' % (port, port, val, port)


def jr_taken():
    """after d was read from zPC (not yet incremented)"""
    return (nm('zPC', 5) + inc_pc() +
            'if(d>127) d-=256; zPC=(zPC+d)&65535; zWZ=zPC; ')


def base_op(op, m):
    """Code for an unprefixed opcode in mode m, after its fetch (and, for
    IX/IY, after the fetch of the prefix and of this opcode)."""
    x = op >> 6
    y = (op >> 3) & 7
    z = op & 7
    p = y >> 1
    q = y & 1
    H = m.pair()
    if x == 1:
        if op == 0x76:
            return 'zHalt=1; zPC=(zPC-1)&65535; '
        if y == 6:
            return ea_code(m) + wr('ea', reg8(m, z, True))
        if z == 6:
            return ea_code(m) + rd('ea', reg8(m, y, True))
        d = reg8(m, y, False)
        s = reg8(m, z, False)
        return '' if d == s else '%s=%s; ' % (d, s)
    if x == 2:
        if z == 6:
            return ea_code(m) + rd('ea', 'int v') + alu(y, 'v')
        return 'int v=%s; ' % reg8(m, z, False) + alu(y, 'v')
    if x == 0:
        if z == 0:
            if y == 0:
                return ''
            if y == 1:
                return 'int t=zA; zA=zA2; zA2=t; t=zF; zF=zF2; zF2=t; '
            if y == 2:
                return (nm(IR, 1) + t('zPC', 3) + 'int d=RD(zPC); zB=(zB-1)&255; '
                        'if(zB!=0){ ' + jr_taken() + '} else ' + inc_pc())
            if y == 3:
                return t('zPC', 3) + 'int d=RD(zPC); ' + jr_taken()
            return (t('zPC', 3) + 'int d=RD(zPC); if(%s){ ' % CC[y - 4] + jr_taken() +
                    '} else ' + inc_pc())
        if z == 1:
            if q == 0:
                return fetch16('nn') + set_pair(RP[p], m, 'nn')
            v = get_pair(RP[p], m)
            return (nm(IR, 7) + 'int a=%s; int v=%s; int t=a+v; '
                    'int lk=((a&0x0800)>>11)|((v&0x0800)>>10)|((t&0x0800)>>9); '
                    'zWZ=(a+1)&65535; t=t&0x1ffff; %s'
                    'zF=(zF&0xc4)|(t>>16)|((t>>8)&0x28)|hcA[lk]; zQ=zF; '
                    % (H, v, set_pair('HL', m, '(t&65535)')))
        if z == 2:
            if op in (0x02, 0x12):
                pr = '(zB<<8)|zC' if op == 0x02 else '(zD<<8)|zE'
                return 'int a=%s; ' % pr + wr('a', 'zA') + 'zWZ=((a+1)&255)|(zA<<8); '
            if op in (0x0a, 0x1a):
                pr = '(zB<<8)|zC' if op == 0x0a else '(zD<<8)|zE'
                return 'int a=%s; ' % pr + rd('a', 'zA') + 'zWZ=(a+1)&65535; '
            if op == 0x22:
                return (fetch16('nn') + wr('nn', m.lo) + 'nn=(nn+1)&65535; zWZ=nn; ' +
                        wr('nn', m.hi))
            if op == 0x2a:
                return (fetch16('nn') + rd('nn', m.lo) + 'nn=(nn+1)&65535; zWZ=nn; ' +
                        rd('nn', m.hi))
            if op == 0x32:
                return fetch16('nn') + wr('nn', 'zA') + 'zWZ=((nn+1)&255)|(zA<<8); '
            return fetch16('nn') + rd('nn', 'zA') + 'zWZ=(nn+1)&65535; '
        if z == 3:
            v = get_pair(RP[p], m)
            dlt = '1' if q == 0 else '65535'
            return nm(IR, 2) + 'int t=(%s+%s)&65535; %s' % (v, dlt, set_pair(RP[p], m, 't'))
        if z in (4, 5):
            f = inc8 if z == 4 else dec8
            if y == 6:
                return (ea_code(m) + rd('ea', 'int v') + nm('ea', 1) + f('v') +
                        wr('ea', 'v'))
            return f(reg8(m, y, False))
        if z == 6:
            if y == 6:
                if m.idx():
                    return ea_code(m, True) + wr('ea', 'n')
                return ea_code(m) + fetch8('n') + wr('ea', 'n')
            return t('zPC', 3) + '%s=RD(zPC); ' % reg8(m, y, False) + inc_pc()
        return [
            'zA=((zA<<1)|(zA>>7))&255; zF=(zF&0xc4)|(zA&0x29); zQ=zF; ',
            'zF=(zF&0xc4)|(zA&1); zA=((zA>>1)|(zA<<7))&255; zF=zF|(zA&0x28); zQ=zF; ',
            'int t=zA; zA=((zA<<1)|(zF&1))&255; zF=(zF&0xc4)|(zA&0x28)|(t>>7); zQ=zF; ',
            'int t=zA; zA=(zA>>1)|((zF&1)<<7); zF=(zF&0xc4)|(zA&0x28)|(t&1); zQ=zF; ',
            'int ad=0; int cy=zF&1; if((zF&0x10)!=0) ad=6; if((zA&15)>9) ad=6; '
            'if(cy!=0) ad=ad|0x60; if(zA>0x99){ ad=ad|0x60; cy=1; } '
            'if((zF&2)!=0){ ' + alu(2, 'ad') + '} else { ' + alu(0, 'ad') + '} '
            'zF=(zF&0xfa)|cy|parity[zA]; zQ=zF; ',
            'zA=zA^255; zF=(zF&0xc5)|(zA&0x28)|0x12; zQ=zF; ',
            'zF=(zF&0xc4)|(((lastQ^zF)|zA)&0x28)|1; zQ=zF; ',
            'int t=0; if((zF&1)!=0) t=0x10; '
            'zF=(zF&0xc4)|t|(((lastQ^zF)|zA)&0x28)|(1-(zF&1)); zQ=zF; ',
        ][y]
    # x == 3
    if z == 0:
        return (nm(IR, 1) + 'if(%s){ ' % CC[y] + pop('int hi', 'int lo') +
                'zPC=(hi<<8)|lo; zWZ=zPC; } ')
    if z == 1:
        if q == 0:
            if RP2[p] == 'AF':
                return pop('zA', 'zF')
            if RP2[p] == 'HL':
                return pop(m.hi, m.lo)
            return pop('z' + RP2[p][0], 'z' + RP2[p][1])
        if p == 0:
            return pop('int hi', 'int lo') + 'zPC=(hi<<8)|lo; zWZ=zPC; '
        if p == 1:
            return ('int t=zB; zB=zB2; zB2=t; t=zC; zC=zC2; zC2=t; t=zD; zD=zD2; zD2=t; '
                    't=zE; zE=zE2; zE2=t; t=zH; zH=zH2; zH2=t; t=zL; zL=zL2; zL2=t; ')
        if p == 2:
            return 'zPC=%s; ' % H
        return nm(IR, 2) + 'zSP=%s; ' % H
    if z == 2:
        return fetch16('nn') + 'zWZ=nn; if(%s) zPC=nn; ' % CC[y]
    if z == 3:
        if y == 0:
            return fetch16('nn') + 'zPC=nn; zWZ=nn; '
        if y == 1:
            return None
        if y == 2:
            return (fetch8('n') + 'int port=n|(zA<<8); ' + port_out('port', 'zA') +
                    'zWZ=((n+1)&255)|(zA<<8); ')
        if y == 3:
            return (fetch8('n') + 'int port=n|(zA<<8); ' + port_in('port', 'v') +
                    'zA=v; zWZ=(port+1)&65535; ')
        if y == 4:
            return ('int sp1=(zSP+1)&65535; ' + rd('zSP', 'int lo') + rd('sp1', 'int hi') +
                    nm('sp1', 1) + wr('sp1', m.hi) + wr('zSP', m.lo) + nm('zSP', 2) +
                    '%s=hi; %s=lo; zWZ=(hi<<8)|lo; ' % (m.hi, m.lo))
        if y == 5:
            return 'int t=zD; zD=zH; zH=t; t=zE; zE=zL; zL=t; '
        if y == 6:
            return 'zIFF1=0; zIFF2=0; '
        return 'zIFF1=1; zIFF2=1; eiAt=zT; '
    if z == 4:
        # the high byte of nn is read, then an internal cycle at its address
        return (t('zPC', 3) + 'int nn=RD(zPC); ' + inc_pc() + t('zPC', 3) +
                'nn=nn|(RD(zPC)<<8); zWZ=nn; if(%s){ ' % CC[y] + nm('zPC', 1) +
                inc_pc() + push('(zPC>>8)', '(zPC&255)') + 'zPC=nn; } else ' + inc_pc())
    if z == 5:
        if q == 0:
            if RP2[p] == 'HL':
                return nm(IR, 1) + push(m.hi, m.lo)
            if RP2[p] == 'AF':
                return nm(IR, 1) + push('zA', 'zF')
            return nm(IR, 1) + push('z' + RP2[p][0], 'z' + RP2[p][1])
        if p == 0:
            return (t('zPC', 3) + 'int nn=RD(zPC); ' + inc_pc() + t('zPC', 3) +
                    'nn=nn|(RD(zPC)<<8); zWZ=nn; ' + nm('zPC', 1) + inc_pc() +
                    push('(zPC>>8)', '(zPC&255)') + 'zPC=nn; ')
        return None
    if z == 6:
        return fetch8('v') + alu(y, 'v')
    return nm(IR, 1) + push('(zPC>>8)', '(zPC&255)') + 'zPC=%d; zWZ=zPC; ' % (y * 8)


def cb_op(op):
    x = op >> 6
    y = (op >> 3) & 7
    z = op & 7
    if z == 6:
        pre = 'int ea=(zH<<8)|zL; ' + rd('ea', 'int v') + nm('ea', 1)
        if x == 0:
            return pre + rot(y, 'v') + wr('ea', 'v')
        if x == 1:
            return pre + bit(y, 'v', '(zWZ>>8)')
        if x == 2:
            return pre + wr('ea', 'v&%d' % (255 ^ (1 << y)))
        return pre + wr('ea', 'v|%d' % (1 << y))
    r = R8[z]
    if x == 0:
        return rot(y, r)
    if x == 1:
        return bit(y, r, r)
    if x == 2:
        return '%s=%s&%d; ' % (r, r, 255 ^ (1 << y))
    return '%s=%s|%d; ' % (r, r, 1 << y)


def xycb_op(op):
    """DDCB/FDCB with ea set; reads (IX+d) itself"""
    x = op >> 6
    y = (op >> 3) & 7
    z = op & 7
    pre = rd('ea', 'int v') + nm('ea', 1)
    if x == 1:
        return pre + bit(y, 'v', '(ea>>8)')
    if x == 0:
        s = rot(y, 'v')
    elif x == 2:
        s = 'v=v&%d; ' % (255 ^ (1 << y))
    else:
        s = 'v=v|%d; ' % (1 << y)
    s += wr('ea', 'v')
    if z != 6:
        s += '%s=v; ' % R8[z]
    return pre + s


def block_op(op):
    y = (op >> 3) & 7
    z = op & 7
    inc = y in (4, 6)
    rep = y >= 6
    s16 = '1' if inc else '65535'
    s8 = '1' if inc else '-1'
    if z == 0:   # LDI LDD LDIR LDDR
        c = ('int hl=(zH<<8)|zL; int de=(zD<<8)|zE; ' + rd('hl', 'int v') +
             wr('de', 'v') + nm('de', 2) +
             'int bc=(((zB<<8)|zC)+65535)&65535; zB=bc>>8; zC=bc&255; '
             'v=v+zA; int pv=0; if(bc!=0) pv=4; '
             'zF=(zF&0xc1)|pv|(v&8)|((v&2)<<4); zQ=zF; ')
        if rep:
            c += 'if(bc!=0){ ' + nm('de', 5) + 'zPC=(zPC-2)&65535; zWZ=(zPC+1)&65535; } '
        c += ('hl=(hl+%s)&65535; de=(de+%s)&65535; zH=hl>>8; zL=hl&255; '
              'zD=de>>8; zE=de&255; ' % (s16, s16))
        return c
    if z == 1:   # CPI CPD CPIR CPDR
        c = ('int hl=(zH<<8)|zL; ' + rd('hl', 'int v') + nm('hl', 5) +
             'int t=(zA-v)&255; int lk=((zA&8)>>3)|((v&8)>>2)|((t&8)>>1); '
             'int bc=(((zB<<8)|zC)+65535)&65535; zB=bc>>8; zC=bc&255; '
             'int pv=2; if(bc!=0) pv=6; int zf=0; if(t==0) zf=0x40; '
             'zF=(zF&1)|pv|hcS[lk]|zf|(t&0x80); '
             'if((zF&0x10)!=0) t=(t-1)&255; zF=zF|(t&8)|((t&2)<<4); zQ=zF; ')
        if rep:
            c += ('if((zF&0x44)==4){ ' + nm('hl', 5) +
                  'zPC=(zPC-2)&65535; zWZ=(zPC+1)&65535; } '
                  'else zWZ=(zWZ+%s)&65535; ' % s16)
        else:
            c += 'zWZ=(zWZ+%s)&65535; ' % s16
        c += 'hl=(hl+%s)&65535; zH=hl>>8; zL=hl&255; ' % s16
        return c
    if z == 2:   # INI IND INIR INDR
        c = ('int hl=(zH<<8)|zL; int bc=(zB<<8)|zC; ' + nm(IR, 1) + port_in('bc', 'v') +
             wr('hl', 'v') +
             'zWZ=(bc+%s)&65535; zB=(zB-1)&255; int v2=v+((zC+%s)&255); '
             'int nf=(v&0x80)>>6; int hc=0; if(v2>255) hc=0x11; '
             'zF=nf|hc|parity[(v2&7)^zB]|sz53[zB]; zQ=zF; ' % (s8, s8))
        if rep:
            c += 'if(zB!=0){ ' + nm('hl', 5) + 'zPC=(zPC-2)&65535; } '
        c += 'hl=(hl+%s)&65535; zH=hl>>8; zL=hl&255; ' % s16
        return c
    c = ('int hl=(zH<<8)|zL; ' + nm(IR, 1) + rd('hl', 'int v') +
         'zB=(zB-1)&255; int bc=(zB<<8)|zC; zWZ=(bc+%s)&65535; ' % s8 +
         port_out('bc', 'v') +
         'hl=(hl+%s)&65535; zH=hl>>8; zL=hl&255; '
         'int v2=v+zL; int nf=(v&0x80)>>6; int hc=0; if(v2>255) hc=0x11; '
         'zF=nf|hc|parity[(v2&7)^zB]|sz53[zB]; zQ=zF; ' % s16)
    if rep:
        c += 'if(zB!=0){ ' + nm('bc', 5) + 'zPC=(zPC-2)&65535; } '
    return c


def ed_op(op):
    x = op >> 6
    y = (op >> 3) & 7
    z = op & 7
    p = y >> 1
    q = y & 1
    hl = Mode('HL')
    if x == 2 and z <= 3 and y >= 4:
        return block_op(op)
    if x != 1:
        return ''
    if z == 0:
        r = R8[y]
        tgt = r if r else 'int junk'
        return ('int bc=(zB<<8)|zC; zWZ=(bc+1)&65535; ' + port_in('bc', 'v') +
                'zF=(zF&1)|sz53p[v]; zQ=zF; %s=v; ' % tgt)
    if z == 1:
        r = R8[y] if R8[y] else '0'
        return 'int bc=(zB<<8)|zC; ' + port_out('bc', r) + 'zWZ=(bc+1)&65535; '
    if z == 2:
        v = get_pair(RP[p], hl)
        if q == 0:
            return (nm(IR, 7) + 'int a=(zH<<8)|zL; int v=%s; int t=a-v-(zF&1); '
                    'int lk=((a&0x8800)>>11)|((v&0x8800)>>10)|((t&0x8800)>>9); '
                    'zWZ=(a+1)&65535; int r=t&65535; zH=r>>8; zL=r&255; int zf=0; '
                    'if(r==0) zf=0x40; zF=((t>>16)&1)|2|ovS[lk>>4]|(zH&0xa8)|hcS[lk&7]|zf; '
                    'zQ=zF; ' % v)
        return (nm(IR, 7) + 'int a=(zH<<8)|zL; int v=%s; int t=a+v+(zF&1); '
                'int lk=((a&0x8800)>>11)|((v&0x8800)>>10)|((t&0x8800)>>9); '
                'zWZ=(a+1)&65535; int r=t&65535; zH=r>>8; zL=r&255; int zf=0; '
                'if(r==0) zf=0x40; zF=((t>>16)&1)|ovA[lk>>4]|(zH&0xa8)|hcA[lk&7]|zf; '
                'zQ=zF; ' % v)
    if z == 3:
        name = RP[p]
        if q == 0:
            if name == 'SP':
                hi, lo = '(zSP>>8)', '(zSP&255)'
            else:
                hi, lo = 'z' + name[0], 'z' + name[1]
            return (fetch16('nn') + wr('nn', lo) + 'nn=(nn+1)&65535; zWZ=nn; ' +
                    wr('nn', hi))
        if name == 'SP':
            return (fetch16('nn') + rd('nn', 'int lo') + 'nn=(nn+1)&65535; zWZ=nn; ' +
                    rd('nn', 'int hi') + 'zSP=(hi<<8)|lo; ')
        return (fetch16('nn') + rd('nn', 'z' + name[1]) + 'nn=(nn+1)&65535; zWZ=nn; ' +
                rd('nn', 'z' + name[0]))
    if z == 4:
        return 'int v=zA; zA=0; ' + alu(2, 'v')
    if z == 5:
        return 'zIFF1=zIFF2; ' + pop('int hi', 'int lo') + 'zPC=(hi<<8)|lo; zWZ=zPC; '
    if z == 6:
        return 'zIM=%d; ' % [0, 0, 1, 2, 0, 0, 1, 2][y]
    return [
        nm(IR, 1) + 'zI=zA; ',
        nm(IR, 1) + 'zR=zA&127; zR7=zA&128; ',
        nm(IR, 1) + 'zA=zI; int pv=0; if(zIFF2!=0) pv=4; zF=(zF&1)|sz53[zA]|pv; zQ=zF; ',
        nm(IR, 1) + 'zA=(zR&127)|zR7; int pv=0; if(zIFF2!=0) pv=4; '
        'zF=(zF&1)|sz53[zA]|pv; zQ=zF; ',
        'int ea=(zH<<8)|zL; ' + rd('ea', 'int v') + nm('ea', 4) +
        wr('ea', '((zA<<4)|(v>>4))&255') +
        'zA=(zA&0xf0)|(v&15); zF=(zF&1)|sz53p[zA]; zQ=zF; zWZ=(ea+1)&65535; ',
        'int ea=(zH<<8)|zL; ' + rd('ea', 'int v') + nm('ea', 4) +
        wr('ea', '((v<<4)|(zA&15))&255') +
        'zA=(zA&0xf0)|(v>>4); zF=(zF&1)|sz53p[zA]; zQ=zF; zWZ=(ea+1)&65535; ',
        '', '',
    ][y]


def case(n, code, ind):
    return '%scase %d: { %s} break;\n' % (' ' * ind, n, code)


def fetch_op(var):
    """the M1 fetch of a prefixed opcode"""
    return (t('zPC', 4) + 'int %s=RD(zPC); zPC=(zPC+1)&65535; zR=(zR+1)&127;\n' % var)


def gen_xy(m):
    hl = Mode('HL')
    out = []
    out.append('    int op=RD(zPC);\n')
    out.append('    switch(op){\n')
    for op in range(256):
        if op == 0xcb:
            continue
        b = base_op(op, hl)
        r = base_op(op, m)
        if b is None or r is None or (r == b and op not in (0x64, 0x6d)):
            continue
        out.append(case(op, t('zPC', 4) + 'zPC=(zPC+1)&65535; zR=(zR+1)&127; ' + r, 6))
    # DDCB d op: d and op are read as data, then 2 internal cycles
    out.append('      case 203: {\n')
    out.append('        ' + t('zPC', 4) + 'zPC=(zPC+1)&65535; zR=(zR+1)&127;\n')
    out.append('        ' + t('zPC', 3) + 'int dd=RD(zPC); zPC=(zPC+1)&65535; '
               'if(dd>127) dd-=256;\n')
    out.append('        ' + t('zPC', 3) + 'int op2=RD(zPC); ' + nm('zPC', 2) +
               'zPC=(zPC+1)&65535;\n')
    out.append('        int ea=(%s+dd)&65535; zWZ=ea;\n' % m.pair())
    out.append('        switch(op2){\n')
    for op2 in range(256):
        out.append(case(op2, xycb_op(op2), 10))
    out.append('        }\n      } break;\n')
    out.append('      default: break;\n')
    out.append('    }\n')
    return ''.join(out)


def main():
    hl = Mode('HL')
    o = []
    w = o.append
    w('// z80.h - Z80 CPU core for the ZX Spectrum emulator (zx.cpp).\n')
    w('// GENERATED by gen_z80.py - edit the generator, not this file.\n')
    w('// Needs RD, WR, CM, PortIn, PortOut, IoContended, Z80_HOOK_08 and\n')
    w('// Z80_HOOK_C0 from the includer (see gen_z80.py).\n\n')
    w('#ifndef Z80_M1\n#define Z80_M1\n#endif\n\n')
    regs = ['zA', 'zF', 'zB', 'zC', 'zD', 'zE', 'zH', 'zL',
            'zA2', 'zF2', 'zB2', 'zC2', 'zD2', 'zE2', 'zH2', 'zL2',
            'zXH', 'zXL', 'zYH', 'zYL', 'zSP', 'zPC', 'zWZ', 'zI', 'zR', 'zR7',
            'zIFF1', 'zIFF2', 'zIM', 'zHalt', 'zQ', 'lastQ', 'zT', 'eiAt', 'intEnd']
    for r in regs:
        w('int %s=0;\n' % r)
    w('int sz53[256];\nint sz53p[256];\nint parity[256];\nint incF[256];\nint decF[256];\n')
    w('int hcA[8];\nint hcS[8];\nint ovA[8];\nint ovS[8];\n\n')
    w('''void Z80Tables(){
    for(int i=0;i<256;i++){
        int p=0; int j=i;
        for(int k=0;k<8;k++){ p=p^(j&1); j=j>>1; }
        parity[i]=0; if(p==0) parity[i]=4;
        sz53[i]=i&0xa8; if(i==0) sz53[i]=sz53[i]|0x40;
        sz53p[i]=sz53[i]|parity[i];
        incF[i]=0; if(i==0x80) incF[i]=4; if((i&15)==0) incF[i]=incF[i]|0x10;
        decF[i]=2; if(i==0x7f) decF[i]=6; if((i&15)==15) decF[i]=decF[i]|0x10;
    }
    for(int i=0;i<8;i++){ hcA[i]=0; hcS[i]=0; ovA[i]=0; ovS[i]=0; }
    hcA[1]=0x10; hcA[2]=0x10; hcA[3]=0x10; hcA[7]=0x10;
    hcS[2]=0x10; hcS[4]=0x10; hcS[6]=0x10; hcS[7]=0x10;
    ovA[3]=4; ovA[4]=4; ovS[1]=4; ovS[6]=4;
}

void Z80Reset(){
    zA=255; zF=255; zB=0; zC=0; zD=0; zE=0; zH=0; zL=0;
    zA2=255; zF2=255; zB2=0; zC2=0; zD2=0; zE2=0; zH2=0; zL2=0;
    zXH=0; zXL=0; zYH=0; zYL=0; zSP=65535; zPC=0; zWZ=0; zI=0; zR=0; zR7=0;
    zIFF1=0; zIFF2=0; zIM=0; zHalt=0; zQ=0; lastQ=0; eiAt=-1;
}

// port contention around an I/O cycle (4 T-states, the port is read or
// written after the first)
void IoPre(int port){
    if(IoContended(port)!=0){ CP(port) }
    zT=zT+1;
}

void IoPost(int port){
    if((port&1)!=0){
        if(IoContended(port)!=0){
            CP(port) zT=zT+1; CP(port) zT=zT+1; CP(port) zT=zT+1;
        } else zT=zT+3;
    } else {
        CP(port) zT=zT+3;
    }
}

// Accepts a maskable interrupt if enabled (not right after EI).
int Z80Interrupt(){
    if(zIFF1==0) return 0;
    if(eiAt==zT) return 0;
    if(zHalt!=0){ zHalt=0; zPC=(zPC+1)&65535; }
    zIFF1=0; zIFF2=0; zR=(zR+1)&127;
    zT+=7;
''' + '    ' + push('(zPC>>8)', '(zPC&255)') + '''
    if(zIM==2){
        int a=(zI<<8)|255;
        ''' + rd('a', 'int lo') + 'a=(a+1)&65535; ' + rd('a', 'int hi') + '''
        zPC=lo|(hi<<8);
    } else {
        zPC=0x38;
    }
    zWZ=zPC; zQ=0;
    return 1;
}

void Z80Nmi(){
    if(zHalt!=0){ zHalt=0; zPC=(zPC+1)&65535; }
    zIFF1=0; zR=(zR+1)&127;
    zT+=5;
''' + '    ' + push('(zPC>>8)', '(zPC&255)') + '''
    zPC=0x66;
}

// Runs until zT reaches tEnd (the last instruction may overshoot).
// The interrupt line is held while zT<intEnd.
void Z80Run(int tEnd){
    while(zT<tEnd){
        if(zT<intEnd){ if(zIFF1!=0) if(Z80Interrupt()!=0) intEnd=0; }
        if(zHalt!=0){
            int lim=tEnd;
            if(zT<intEnd) if(zIFF1!=0) lim=intEnd;
            int n=(lim-zT+3)>>2; if(n<1) n=1;
            zT+=n*4; zR=(zR+n)&127;
            continue;
        }
        Z80_M1
        lastQ=zQ; zQ=0;
        ''' + t('zPC', 4) + '''
        int op=RD(zPC); zPC=(zPC+1)&65535; zR=(zR+1)&127;
        switch(op){
''')
    for op in range(256):
        if op == 0xcb:
            w('        case 203: {\n')
            w('          ' + fetch_op('op2'))
            w('          switch(op2){\n')
            for op2 in range(256):
                w(case(op2, cb_op(op2), 12))
            w('          }\n        } break;\n')
            continue
        if op == 0xed:
            w('        case 237: {\n')
            w('          ' + fetch_op('op2'))
            w('          switch(op2){\n')
            for op2 in range(256):
                code = ed_op(op2)
                if code == '':
                    continue
                w(case(op2, code, 12))
            w('            default: break;\n')
            w('          }\n        } break;\n')
            continue
        if op == 0xdd:
            w('        case 221: Z80IX(); break;\n')
            continue
        if op == 0xfd:
            w('        case 253: Z80IY(); break;\n')
            continue
        code = base_op(op, hl)
        if op in (0x08, 0xc0):
            code = 'Z80_HOOK_%02X ' % op + code
        w(case(op, code, 8))
    w('        }\n    }\n}\n')
    src = ''.join(o)
    xy = ''
    for nm_, m in (('Z80IX', Mode('IX')), ('Z80IY', Mode('IY'))):
        xy += 'void %s(){\n' % nm_ + gen_xy(m) + '}\n\n'
    marker = '// Runs until zT'
    src = src.replace(marker, xy + marker)
    print(src, end='')


main()
