#!/usr/bin/env python3
"""Generates cpu8088.h, the 8088 (and 80286) CPU core of the PC/XT
emulator, in Scinc.

    python3 gen_8088.py > cpu8088.h

cpu286 (0 or 1, at run time) makes it an 80286 in real mode: the 186 and
286 instructions (PUSHA POPA BOUND PUSH imm IMUL imm INS OUTS, shifts by
an immediate, ENTER LEAVE, and of 0F: SMSW LMSW SGDT SIDT LGDT LIDT
CLTS), and the 286's ways: PUSH SP pushes the old SP, shift counts are
taken mod 32, flags 12-15 read as 0, a divide error comes back to the
DIV, IDIV takes -128 and -32768 quotients, a word at offset FFFFh is
exception 13, undefined opcodes and register operands that must be
memory are exception 6. Protected mode is not there (LMSW keeps the PE
bit but nothing changes).

One big switch over the opcodes in a loop. The common paths are inline:
the ModR/M decoding (DecodeEA, a macro over tables), the ALU operations,
PUSH and POP, and every case ends the instruction with continue; the
shifts, multiply/divide, the string instructions and the rare ones are
small functions. In Scinc a function call costs about a dozen simple
statements, and in the page's JavaScript every branch ends a block that the
runtime dispatches (a call through a table): so the hot paths avoid
both (a conditional jump, DecodeEA and the flags have no branch; one test
at the top of the loop covers the end of the time slice, interrupts, HLT,
prefixes, the trap flag and the 286's exceptions).

Registers are rg[0..7] = AX CX DX BX SP BP SI DI (the ModR/M order) and
sr[0..3] = ES CS SS DS. Flags are one word, fl, in the 8086 layout; bit 1
always reads as 1, bits 12-15 too on the 8088 (flTop).

An exception that comes back to the instruction (faultN: the 286's) is
taken when the instruction's code stops at the fault (FAULTEXIT: a break
in the run loop's switch, a return in the functions), with IP and SP as
they were before it.

Timing: cT counts clock cycles. Each instruction adds its documented 8088
count (the 8086 count plus 4 per extra byte of a word transfer) and the
effective address time; the prefetch queue and bus waits are not modelled.
A 286 takes the same count times cpuMul/256 (its own clock and its fewer
cycles an instruction, in the 8088's cycles): within a time slice cT counts
the unscaled cycles from cpuC0, against the limit cpuLim worked out from
tSlice, and CpuSync makes it the machine's time again (at port accesses,
interrupts, HLT and the end of the slice: where the devices look at it).

The including file must define, before including cpu8088.h:
    AMASK        (optional) the address lines: 1048575 (20, the XT's bus) if
                 not defined
    RD(a)        read a byte at physical address a (0..AMASK): instruction
                 fetches, the stack and the vector table
    BusRd(a)     a data read at a in A0000-BFFFF (video memory, where
                 reads may have side effects: the VGA's latches); other
                 data reads are RD
    WR(a, v)     write a byte (a block statement)
    int PortIn(int port);  void PortOut(int port, int v);   (byte ports)
    int irqLine  nonzero while the interrupt controller has a request
    int IrqAck() the vector of the pending request (called when the CPU
                 takes it)
"""

import re

OUT = []


def w(s):
    OUT.append(s)


# ---------------------------------------------------------------- helpers

def decode_ea():
    """DecodeEA(m): the memory operand of ModR/M byte m (mod != 3) into
    eaOff and eaSeg, with its cycles. Without a branch (as one block in the
    page's JavaScript): tables give the base registers (rg[8] is 0), the
    displacement's length, the segment and the cycles; both bytes after
    the ModR/M byte are read and masked."""
    base = [(3, 6, 7), (3, 7, 8), (5, 6, 8), (5, 7, 7), (6, 8, 5), (7, 8, 5), (5, 8, 5), (3, 8, 5)]
    ra, rb, dk, sd, cy = [], [], [], [], []
    for m in range(192):
        md, r = m >> 6, m & 7
        x, y, c = base[r]
        seg = 2 if r in (2, 3, 6) else 3
        k = md
        if md == 0 and r == 6:
            x, y, c, seg, k = 8, 8, 6, 3, 2
        elif md != 0:
            c += 4
        ra.append(x); rb.append(y); dk.append(k); sd.append(seg); cy.append(c)
    out = '// the ModR/M byte m (mod != 3): the base registers, the displacement\n'
    out += '// (0 none, 1 a byte, 2 a word), the segment and the cycles\n'
    for n, t in (('eaRa', ra), ('eaRb', rb), ('eaDk', dk), ('eaSd', sd), ('eaCy', cy)):
        out += 'int %s[192]={%s};\n' % (n, ','.join(map(str, t)))
    out += ('// decodes the memory operand of ModR/M byte m (mod != 3): eaOff, eaSeg\n'
            '#define DecodeEA(m) { int ek_=eaDk[m]; int e0_=RD((csb+ip)&AMASK); '
            'int e1_=RD((csb+((ip+1)&65535))&AMASK); int eo_=-(ovr>=0); '
            'eaOff=(rg[eaRa[m]]+rg[eaRb[m]]+(((e0_^128)-128)&(-(ek_==1)))+(((e1_<<8)|e0_)&(-(ek_==2))))&65535; '
            'ip=(ip+ek_)&65535; eaSeg=(eaSd[m]&~eo_)|(ovr&eo_); cT+=eaCy[m]+(eo_&2); }\n')
    return out


DECODE_EA = decode_ea()

PRE = r'''
int rg[9];          // AX CX DX BX SP BP SI DI, and rg[8]=0 (DecodeEA)
int sr[4];          // ES CS SS DS
int ip=0;
int csb=0;          // sr[1]<<4 (kept up wherever CS changes)
int fl=0xF002;
int cT=0;           // clock cycles
int halted=0;
int ovr=-1;         // segment override (a sr index) or -1
int eaOff=0;        // the last effective address: offset and segment index
int eaSeg=0;
int inhibit=0;      // 1: no interrupt after this instruction (MOV/POP SS)
int pzs8[256];      // parity, zero and sign flags of a byte
int pzs16[65536];   // the same of a word
int cpuOp=0;        // the last opcode (when one step was run: the tests)
int cpuIP=0;        // where the last instruction started
int rep=0;          // the repeat prefix of this instruction: 0, 0xF2, 0xF3
int cpuStep=0;      // 1: CpuRun runs one whole instruction (the tests)
int cpu286=0;       // 1: an 80286 (real mode)
int flTop=0xF000;   // flags 12-15 as they read: 1 on the 8088, 0 on the 286
int faultN=-1;      // an exception the instruction raised (286), or -1
int sp0=0;          // SP when the instruction started
int msw=0xFFF0;     // the 286's machine status word
int idtBase=0;      // the 286's interrupt table (LIDT)
int dtr[6];         // GDTR, IDTR: limit, base low word, base high byte
int cpuMul=256;     // the 286's time for 8088 cycles, in 256ths
int cyAcc=0;        // the fraction of a cycle left over (286)
int cpuC0=0;        // the time the unscaled count started at (286)
int cpuLim=0;       // the end of the time slice, unscaled

#ifndef AMASK
#define AMASK 1048575
#endif
#define FAULTEXIT return;
void DivErr();
// x=Pop(), but the instruction stops if the pop faults (286)
#define POP(x) { int po_=rg[4]; if(po_==65535){ if(cpu286!=0){ faultN=13; FAULTEXIT } x=RD(PH(2,65535))|(RD(PH(2,0))<<8); } else x=RD16(((sr[2]<<4)+po_)&AMASK); rg[4]=(po_+2)&65535; }
// Push(x) inline (the instruction stops if it faults)
#define PUSH(x) { int pv_=(x); rg[4]=(rg[4]-2)&65535; WW(2,rg[4],pv_) }

#define CF 1
#define PF 4
#define AF 16
#define ZF 64
#define SF 128
#define TFL 256
#define IFL 512
#define DF 1024
#define OF 2048
#define ARITH 2261      // O S Z A P C

#define PH(s,o) (((sr[s]<<4)+((o)&65535))&AMASK)
#define RB(s,o) RD(PH(s,o))
#define RW(s,o) (RD(PH(s,o))|(RD(PH(s,(o)+1))<<8))
// a word at physical address a, not in A0000-BFFFF (the machine may
// define faster ones)
#ifndef RD16
#define RD16(a) (RD(a)|(RD(((a)+1)&AMASK)<<8))
#endif
#ifndef WR16
#define WR16(a,v) { int w6_=(a); int w7_=(v); WR(w6_,w7_&255) WR((w6_+1)&AMASK,w7_>>8) }
#endif
// WFAST(a): a word at a can be stored as two bytes, by WRFAST16
#ifndef WFAST
#define WFAST(a) 0
#define WRFAST16(a,v) { }
#endif
// data reads (operands, string sources): video memory goes to BusRd
#define LB(x,s,o) { int la_=PH(s,o); if((la_>>17)==5)x=BusRd(la_); else x=RD(la_); }
// a word at offset FFFFh: exception 13 on the 286 (the 8088 wraps)
#define LW(x,s,o) { int lwo_=(o)&65535; int lwa_=((sr[s]<<4)+lwo_)&AMASK; if((lwa_<0x9FFFF)&(lwo_!=65535))x=RD(lwa_)|(RD(lwa_+1)<<8); else { LWSLOW(x,s,lwo_) } }
#define LWSLOW(x,s,o) { int lb_=0; int lc_=0; if(cpu286!=0){ if((o)==65535){ faultN=13; FAULTEXIT } } LB(lb_,s,o) LB(lc_,s,(o)+1) x=lb_|(lc_<<8); }
#define WB(s,o,v) WR(PH(s,o),v)
#define WW(s,o,v) { int ww_=(v); int wwo_=(o)&65535; int wwa_=((sr[s]<<4)+wwo_)&AMASK; if((wwo_!=65535)&WFAST(wwa_)){ WRFAST16(wwa_,ww_) } else if(wwo_==65535){ if(cpu286!=0){ faultN=13; FAULTEXIT } WR(PH(s,65535),ww_&255) WR(PH(s,0),ww_>>8) } else { WR16(wwa_,ww_) } }
#define GET8(r) ((rg[(r)&3]>>(((r)&4)<<1))&255)
#define SET8(r,v) { int i8_=(r)&3; int s8_=((r)&4)<<1; rg[i8_]=(rg[i8_]&(65280>>s8_))|((v)<<s8_); }
#define FB(x) { x=RD((csb+ip)&AMASK); ip=(ip+1)&65535; }
#define FW(x) { x=RD((csb+ip)&AMASK)|(RD((csb+((ip+1)&65535))&AMASK)<<8); ip=(ip+2)&65535; }

void CpuTables()
{
    for(int i=0;i<256;i++)
    {
        int p=0;
        int j=i;
        for(int k=0;k<8;k++)
        {
            p=p^(j&1);
            j=j>>1;
        }
        pzs8[i]=0;
        if(p==0)pzs8[i]=PF;
        if(i==0)pzs8[i]=pzs8[i]|ZF;
        if((i&128)!=0)pzs8[i]=pzs8[i]|SF;
    }
    for(int i=0;i<65536;i++)
    {
        pzs16[i]=pzs8[i&255]&PF;
        if(i==0)pzs16[i]=pzs16[i]|ZF;
        if((i&32768)!=0)pzs16[i]=pzs16[i]|SF;
    }
    rg[8]=0;
}

void CpuReset()
{
    for(int i=0;i<9;i++)rg[i]=0;
    sr[0]=0;
    sr[1]=0xFFFF;
    sr[2]=0;
    sr[3]=0;
    ip=0;
    flTop=0xF000;
    if(cpu286!=0)flTop=0;
    fl=flTop|2;
    msw=0xFFF0;
    idtBase=0;
    faultN=-1;
    halted=0;
    ovr=-1;
    inhibit=0;
}

void SetFlags(int v)
{
    fl=(v&0x0FD5)|flTop|2;
}

// the flags P Z S of a word result
#define Pzs16(r) pzs16[(r)&65535]

void Push(int v)
{
    rg[4]=(rg[4]-2)&65535;
    WW(2,rg[4],v)
}

int Pop()
{
    int o=rg[4];
    int v=0;
    if(o==65535)
    {
        if(cpu286!=0)
        {
            faultN=13;
            return 0;
        }
        v=RD(PH(2,o))|(RD(PH(2,0))<<8);
    }
    else v=RD16(((sr[2]<<4)+o)&AMASK);
    rg[4]=(o+2)&65535;
    return v;
}

void Interrupt(int n)
{
    Push(fl);
    fl=fl&~(IFL|TFL);
    Push(sr[1]);
    Push(ip);
    int a=(idtBase+n*4)&AMASK;
    ip=RD(a)|(RD((a+1)&AMASK)<<8);
    sr[1]=RD((a+2)&AMASK)|(RD((a+3)&AMASK)<<8);
    halted=0;
    cT+=51;
}

''' + DECODE_EA + r'''
// ALU operation k (ADD OR ADC SBB AND SUB XOR CMP) on bytes
int Alu8(int k, int a, int b)
{
    int r=0;
    int c=fl&CF;
    switch(k)
    {
        case 0: c=0;
        case 2:
            r=a+b+c;
            fl=(fl&~ARITH)|((r>>8)&1)|pzs8[r&255]|((a^b^r)&AF)|((((a^r)&(b^r))&128)<<4);
            return r&255;
        case 5: c=0;
        case 3:
        case 7:
            if(k==7)c=0;
            r=a-b-c;
            fl=(fl&~ARITH)|((r>>8)&1)|pzs8[r&255]|((a^b^r)&AF)|((((a^b)&(a^r))&128)<<4);
            if(k==7)return a;
            return r&255;
        case 1: r=a|b; break;
        case 4: r=a&b; break;
        case 6: r=a^b; break;
    }
    fl=(fl&~ARITH)|pzs8[r];
    return r;
}

int Alu16(int k, int a, int b)
{
    int r=0;
    int c=fl&CF;
    switch(k)
    {
        case 0: c=0;
        case 2:
            r=a+b+c;
            fl=(fl&~ARITH)|((r>>16)&1)|Pzs16(r)|((a^b^r)&AF)|((((a^r)&(b^r))&32768)>>4);
            return r&65535;
        case 5: c=0;
        case 3:
        case 7:
            if(k==7)c=0;
            r=a-b-c;
            fl=(fl&~ARITH)|((r>>16)&1)|Pzs16(r)|((a^b^r)&AF)|((((a^b)&(a^r))&32768)>>4);
            if(k==7)return a;
            return r&65535;
        case 1: r=a|b; break;
        case 4: r=a&b; break;
        case 6: r=a^b; break;
    }
    fl=(fl&~ARITH)|Pzs16(r);
    return r;
}

int Inc8(int a)
{
    int r=(a+1)&255;
    fl=(fl&~(ARITH-CF))|pzs8[r]|((a^1^r)&AF);
    if(r==128)fl=fl|OF;
    return r;
}

int Dec8(int a)
{
    int r=(a-1)&255;
    fl=(fl&~(ARITH-CF))|pzs8[r]|((a^1^r)&AF);
    if(r==127)fl=fl|OF;
    return r;
}

int Inc16(int a)
{
    int r=(a+1)&65535;
    fl=(fl&~(ARITH-CF))|Pzs16(r)|((a^1^r)&AF);
    if(r==32768)fl=fl|OF;
    return r;
}

int Dec16(int a)
{
    int r=(a-1)&65535;
    fl=(fl&~(ARITH-CF))|Pzs16(r)|((a^1^r)&AF);
    if(r==32767)fl=fl|OF;
    return r;
}

// shift or rotate k (ROL ROR RCL RCR SHL SHR SETMO SAR) of a byte (w=0)
// or word (w=1) by n bits, one step at a time as the 8088 does
int Shift(int k, int w, int v, int n)
{
    if(n==0)return v;
    int top=128;
    int mask=255;
    if(w!=0)
    {
        top=32768;
        mask=65535;
    }
    int c=fl&CF;
    int o=0;
    int a=0;
    for(int i=0;i<n;i++)
    {
        int old=v;
        switch(k)
        {
            case 0:
                c=0;
                if((v&top)!=0)c=1;
                v=((v<<1)|c)&mask;
                break;
            case 1:
                c=v&1;
                v=v>>1;
                if(c!=0)v=v|top;
                break;
            case 2:
                a=0;
                if((v&top)!=0)a=1;
                v=((v<<1)|c)&mask;
                c=a;
                break;
            case 3:
                a=v&1;
                v=v>>1;
                if(c!=0)v=v|top;
                c=a;
                break;
            case 4:
                c=0;
                if((v&top)!=0)c=1;
                v=(v<<1)&mask;
                break;
            case 5:
                c=v&1;
                v=v>>1;
                break;
            case 6:
                if(cpu286!=0)
                {
                    // the 286: SAL again
                    c=0;
                    if((v&top)!=0)c=1;
                    v=(v<<1)&mask;
                    break;
                }
                c=0;
                v=mask;
                break;
            case 7:
                c=v&1;
                v=(v>>1)|(v&top);
                break;
        }
        o=(old^v)&top;
    }
    if((k==6)&&(cpu286==0))o=0;
    int f=fl&~(CF|OF);
    if(c!=0)f=f|CF;
    if(o!=0)f=f|OF;
    if(k>=4)
    {
        // shifts set S Z P from the result; A is cleared... as the 8088
        f=f&~(SF|ZF|PF|AF);
        if(w==0)f=f|pzs8[v];
        else f=f|Pzs16(v);
        if((k!=6||cpu286!=0)&&(n&31)!=0)f=f|AF;
        if((k==6)&&(cpu286==0))f=f&~AF;
    }
    fl=f;
    return v;
}
'''

# The flag details above (AF after shifts) are settled by the test suite:
# see test notes in README.md.

w(PRE)

# ---------------------------------------------------------------- opcodes

CASES = {}


def op(n, code):
    assert n not in CASES, hex(n)
    CASES[n] = code.replace('Push(', 'PUSH(')


ALU = ['ADD', 'OR', 'ADC', 'SBB', 'AND', 'SUB', 'XOR', 'CMP']
JCC = [
    '(fl&OF)!=0', '(fl&OF)==0', '(fl&CF)!=0', '(fl&CF)==0',
    '(fl&ZF)!=0', '(fl&ZF)==0', '(fl&(CF|ZF))!=0', '(fl&(CF|ZF))==0',
    '(fl&SF)!=0', '(fl&SF)==0', '(fl&PF)!=0', '(fl&PF)==0',
    '((fl>>7)&1)!=((fl>>11)&1)', '((fl>>7)&1)==((fl>>11)&1)',
    '((fl&ZF)!=0)|(((fl>>7)&1)!=((fl>>11)&1))',
    '((fl&ZF)==0)&(((fl>>7)&1)==((fl>>11)&1))',
]

# reading and writing the r/m operand: the memory form decodes the address
# once (DecodeEA), and the write goes to the same place
RM8 = 'if(m>=192)v=GET8(m&7); else { DecodeEA(m); LB(v,eaSeg,eaOff) } '
RM16 = 'if(m>=192)v=rg[m&7]; else { DecodeEA(m); LW(v,eaSeg,eaOff) } '
WRM8 = 'if(m>=192){ SET8(m&7,v) } else { WB(eaSeg,eaOff,v) } '
WRM16 = 'if(m>=192)rg[m&7]=v; else { WW(eaSeg,eaOff,v) } '


# the 286's exception 6 for a register operand where memory must be, and
# for a reg field that must be 0
UD_REG = 'if(cpu286!=0){ if(m>=192){ faultN=6; break; } } '
UD_REGFIELD = 'if(cpu286!=0){ if((m&0x38)!=0){ faultN=6; break; } } '


# the register and the memory form of r/m
R8, M8 = 'v=GET8(m&7); ', 'DecodeEA(m) LB(v,eaSeg,eaOff) '
R16, M16 = 'v=rg[m&7]; ', 'DecodeEA(m) LW(v,eaSeg,eaOff) '
WR8_, WM8 = 'SET8(m&7,v) ', 'WB(eaSeg,eaOff,v) '
WR16_, WM16 = 'rg[m&7]=v; ', 'WW(eaSeg,eaOff,v) '


def rm(regcode, memcode, regt, memt):
    """an r/m instruction as two paths: register and memory (each ends
    the instruction: continue)"""
    return 'if(m>=192){ %scT+=%d; continue; } else { %scT+=%d; continue; } ' % (regcode, regt, memcode, memt)


def mem_t(regt, memt):
    """cycles: regt when the operand is a register, memt when memory"""
    return 'if(m>=192)cT+=%d; else cT+=%d; ' % (regt, memt)


# the ALU instructions inline (a b t are free in their cases)
def alu(k, w, A, B, dest):
    """ALU op k on A, B (width w: 0 byte, 1 word) into dest (None: flags only)"""
    if w:
        cy, pz, ov = '((t>>16)&1)', 'pzs16[t&65535]', '>>4'
        top, mask = 32768, 65535
    else:
        cy, pz, ov = '((t>>8)&1)', 'pzs8[t&255]', '<<4'
        top, mask = 128, 255
    c = 'a=%s; b=%s; ' % (A, B)
    if k in (0, 2):
        c += 't=a+b%s; ' % ('+(fl&CF)' if k == 2 else '')
        c += 'fl=(fl&~ARITH)|%s|%s|((a^b^t)&AF)|((((a^t)&(b^t))&%d)%s); ' % (cy, pz, top, ov)
    elif k in (3, 5, 7):
        c += 't=a-b%s; ' % ('-(fl&CF)' if k == 3 else '')
        c += 'fl=(fl&~ARITH)|%s|%s|((a^b^t)&AF)|((((a^b)&(a^t))&%d)%s); ' % (cy, pz, top, ov)
    else:
        c += 't=a%sb; ' % {1: '|', 4: '&', 6: '^'}[k]
        c += 'fl=(fl&~ARITH)|%s; ' % (pz.replace('&65535', '').replace('&255', ''))
    if dest is not None and k != 7:
        c += '%s=t&%d; ' % (dest, mask)
    return c


for k in range(8):
    base = k * 8
    # r/m8, r8
    wr8 = '' if k == 7 else WRM8
    wr16 = '' if k == 7 else WRM16
    rmw8 = 24 if k != 7 else 13
    rmw16 = 24 if k != 7 else 13
    a8 = alu(k, 0, 'v', 'GET8((m>>3)&7)', 'v')
    a16 = alu(k, 1, 'v', 'rg[(m>>3)&7]', 'v')
    op(base + 0, 'FB(m) ' + rm(R8 + a8 + ('' if k == 7 else WR8_),
                               M8 + a8 + ('' if k == 7 else WM8), 3, rmw8 - 8))
    op(base + 1, 'FB(m) ' + rm(R16 + a16 + ('' if k == 7 else WR16_),
                               M16 + a16 + ('' if k == 7 else WM16), 3, rmw16))
    a8 = alu(k, 0, 'GET8((m>>3)&7)', 'v', 'v') + ('' if k == 7 else 'SET8((m>>3)&7,v) ')
    a16 = alu(k, 1, 'rg[(m>>3)&7]', 'v', 'v') + ('' if k == 7 else 'rg[(m>>3)&7]=v; ')
    op(base + 2, 'FB(m) ' + rm(R8 + a8, M8 + a8, 3, 9))
    op(base + 3, 'FB(m) ' + rm(R16 + a16, M16 + a16, 3, 13))
    op(base + 4, 'FB(v) ' + alu(k, 0, 'rg[0]&255', 'v', 'v')
       + ('' if k == 7 else 'rg[0]=(rg[0]&65280)|v; ') + 'cT+=4; ')
    op(base + 5, 'FW(v) ' + alu(k, 1, 'rg[0]', 'v', 'v')
       + ('' if k == 7 else 'rg[0]=v; ') + 'cT+=4; ')

# PUSH/POP segment registers; 0F is POP CS on the 8088, the two byte
# opcodes on the 286
for s in range(4):
    op(s * 8 + 6, 'Push(sr[%d]); cT+=14; ' % s)
    pop = 'POP(v) sr[%d]=v; cT+=12; ' % s + ('inhibit=1; ' if s == 2 else '')
    if s == 1:
        pop = 'if(cpu286!=0)Op0F(); else { %s} ' % pop
    op(s * 8 + 7, pop)

# segment prefixes are handled before the switch (26 2E 36 3E)

op(0x27, '''
    a=rg[0]&255; b=fl&CF; t=fl&AF; v=a; fl=fl&~(CF|AF);
    k=0x99; if((t!=0)&&(cpu286==0))k=0x9F;
    if(((a&15)>9)||(t!=0)){ v=v+6; fl=fl|AF; if((cpu286!=0)&&(v>255))fl=fl|CF; }
    if((a>k)||(b!=0)){ v=v+0x60; fl=fl|CF; }
    v=v&255;
    fl=(fl&~(SF|ZF|PF|OF))|pzs8[v];
    if(((a^v)&(v&128))!=0)fl=fl|OF;
    rg[0]=(rg[0]&65280)|v; cT+=4; ''')
op(0x2F, '''
    a=rg[0]&255; b=fl&CF; t=fl&AF; v=a; fl=fl&~(CF|AF);
    k=0x99; if((t!=0)&&(cpu286==0))k=0x9F;
    if(((a&15)>9)||(t!=0)){ v=v-6; fl=fl|AF; if((cpu286!=0)&&(v<0))fl=fl|CF; }
    if((a>k)||(b!=0)){ v=v-0x60; fl=fl|CF; }
    v=v&255;
    fl=(fl&~(SF|ZF|PF|OF))|pzs8[v];
    if(((a^v)&(a&128))!=0)fl=fl|OF;
    rg[0]=(rg[0]&65280)|v; cT+=4; ''')
# AAA, AAS: the 286 adds (subtracts) 106h to AX, the 8088 6 to AL and 1 to AH
op(0x37, '''
    a=rg[0]&255;
    if(((a&15)>9)||((fl&AF)!=0))
    {
        if(cpu286!=0)rg[0]=(rg[0]+0x106)&65535;
        else rg[0]=((((rg[0]>>8)+1)&255)<<8)|((a+6)&255);
        fl=fl|AF|CF;
    }
    else fl=fl&~(AF|CF);
    rg[0]=rg[0]&0xFF0F;
    cT+=8; ''')
op(0x3F, '''
    a=rg[0]&255;
    if(((a&15)>9)||((fl&AF)!=0))
    {
        if(cpu286!=0)rg[0]=(rg[0]-0x106)&65535;
        else rg[0]=((((rg[0]>>8)-1)&255)<<8)|((a-6)&255);
        fl=fl|AF|CF;
    }
    else fl=fl&~(AF|CF);
    rg[0]=rg[0]&0xFF0F;
    cT+=8; ''')

for r in range(8):
    op(0x40 + r, 'a=rg[%d]; t=(a+1)&65535; fl=(fl&~(ARITH-CF))|pzs16[t]|((a^1^t)&AF); fl=fl|((t==32768)<<11); rg[%d]=t; cT+=3; ' % (r, r))
    op(0x48 + r, 'a=rg[%d]; t=(a-1)&65535; fl=(fl&~(ARITH-CF))|pzs16[t]|((a^1^t)&AF); fl=fl|((t==32767)<<11); rg[%d]=t; cT+=3; ' % (r, r))
    if r == 4:
        # the 8088 pushes the new SP, the 286 the old
        op(0x50 + r, 'if(cpu286!=0){ v=rg[4]; Push(v); } else { rg[4]=(rg[4]-2)&65535; WW(2,rg[4],rg[4]) } cT+=15; ')
    else:
        op(0x50 + r, 'Push(rg[%d]); cT+=15; ' % r)
    op(0x58 + r, 'POP(v) rg[%d]=v; cT+=12; ' % r)

for c in range(16):
    code = 'FB(v) t=-(%s); ip=(ip+(((v^128)-128)&t))&65535; cT+=4+(12&t); ' % JCC[c]
    op(0x70 + c, code)

# 60-6F: the 186's instructions; 70-7F again on the 8088
N286 = {
    0x60: 'Pusha(); cT+=17; ',
    0x61: 'Popa(); cT+=19; ',
    0x62: 'FB(m) Bound(m); cT+=13; ',
    0x63: 'faultN=6; ',
    0x64: 'faultN=6; ',
    0x65: 'faultN=6; ',
    0x66: 'faultN=6; ',
    0x67: 'faultN=6; ',
    0x68: 'FW(v) Push(v); cT+=3; ',
    0x69: 'FB(m) ' + RM16 + 'FW(b) ImulImm(m,v,b); cT+=21; ',
    0x6A: 'FB(v) if(v>=128)v=v|65280; Push(v); cT+=3; ',
    0x6B: 'FB(m) ' + RM16 + 'FB(b) if(b>=128)b=b|65280; ImulImm(m,v,b); cT+=21; ',
    0x6C: 'StringIO(108); ',
    0x6D: 'StringIO(109); ',
    0x6E: 'StringIO(110); ',
    0x6F: 'StringIO(111); ',
}
J86 = 'FB(v) if(%s){ if(v>=128)v=v-256; ip=(ip+v)&65535; cT+=16; } else cT+=4; '
for c in range(16):
    op(0x60 + c, 'if(cpu286!=0){ %s} else { %s} ' % (N286[0x60 + c], J86 % JCC[c]))

# group 1: 80 r/m8,imm8; 81 r/m16,imm16; 82 = 80; 83 r/m16,imm8 sign-extended
def alu_switch(w):
    """the ALU operation k on v and b into v, inline"""
    return 'switch(k){ %s} ' % ''.join('case %d: %sbreak; ' % (k, alu(k, w, 'v', 'b', 'v')) for k in range(8))


for o in (0x80, 0x82):
    op(o, 'FB(m) k=(m>>3)&7; ' + RM8 + 'FB(b) ' + alu_switch(0)
       + rm('if(k!=7){ ' + WR8_ + '} ', 'if(k!=7){ ' + WM8 + '} ', 4, 17))
op(0x81, 'FB(m) k=(m>>3)&7; ' + RM16 + 'FW(b) ' + alu_switch(1)
   + rm('if(k!=7){ ' + WR16_ + '} ', 'if(k!=7){ ' + WM16 + '} ', 4, 25))
op(0x83, 'FB(m) k=(m>>3)&7; ' + RM16 + 'FB(b) if(b>=128)b=b|65280; ' + alu_switch(1)
   + rm('if(k!=7){ ' + WR16_ + '} ', 'if(k!=7){ ' + WM16 + '} ', 4, 25))

a8 = alu(4, 0, 'v', 'GET8((m>>3)&7)', None)
a16 = alu(4, 1, 'v', 'rg[(m>>3)&7]', None)
op(0x84, 'FB(m) ' + rm(R8 + a8, M8 + a8, 3, 9))
op(0x85, 'FB(m) ' + rm(R16 + a16, M16 + a16, 3, 13))
op(0x86, 'FB(m) ' + RM8 + 'b=GET8((m>>3)&7); SET8((m>>3)&7,v) v=b; ' + WRM8 + mem_t(4, 17))
op(0x87, 'FB(m) ' + RM16 + 'b=rg[(m>>3)&7]; rg[(m>>3)&7]=v; v=b; ' + WRM16 + mem_t(4, 25))
op(0x88, 'FB(m) v=GET8((m>>3)&7); ' + rm(WR8_, 'DecodeEA(m) ' + WM8, 2, 9))
op(0x89, 'FB(m) ' + rm('rg[m&7]=rg[(m>>3)&7]; ', 'DecodeEA(m) WW(eaSeg,eaOff,rg[(m>>3)&7]) ', 2, 13))
op(0x8A, 'FB(m) ' + rm(R8 + 'SET8((m>>3)&7,v) ', M8 + 'SET8((m>>3)&7,v) ', 2, 8))
op(0x8B, 'FB(m) ' + rm('rg[(m>>3)&7]=rg[m&7]; ', M16 + 'rg[(m>>3)&7]=v; ', 2, 12))
op(0x8C, 'FB(m) if(cpu286!=0){ if(m>=0xE0||(m&0x38)>=0x20){ faultN=6; break; } } v=sr[(m>>3)&3]; if(m<192)DecodeEA(m); ' + WRM16 + mem_t(2, 13))
# LEA: a register operand (undefined) leaves the last address
op(0x8D, 'FB(m) ' + UD_REG + 'if(m<192)DecodeEA(m); rg[(m>>3)&7]=eaOff; cT+=2; ')
op(0x8E, 'FB(m) if(cpu286!=0){ k=(m>>3)&7; if(k==1||k>=4){ faultN=6; break; } } ' + RM16 + 'sr[(m>>3)&3]=v; if(((m>>3)&3)==2)inhibit=1; ' + mem_t(2, 12))
# (a fault at the write leaves SP popped, on the 286)
op(0x8F, 'FB(m) ' + UD_REGFIELD + 'POP(v) sp0=rg[4]; if(m<192)DecodeEA(m); ' + WRM16 + mem_t(12, 25))

op(0x90, 'cT+=3; ')
for r in range(1, 8):
    op(0x90 + r, 'v=rg[0]; rg[0]=rg[%d]; rg[%d]=v; cT+=3; ' % (r, r))
op(0x98, 'if((rg[0]&128)!=0)rg[0]=rg[0]|65280; else rg[0]=rg[0]&255; cT+=2; ')
op(0x99, 'if((rg[0]&32768)!=0)rg[2]=65535; else rg[2]=0; cT+=5; ')
op(0x9A, 'FW(a) FW(b) Push(sr[1]); Push(ip); sr[1]=b; ip=a; cT+=36; ')
op(0x9B, 'cT+=4; ')
op(0x9C, 'Push(fl); cT+=14; ')
op(0x9D, 'POP(v) SetFlags(v); cT+=12; ')
op(0x9E, 'fl=(fl&65280)|((rg[0]>>8)&0xD5)|2; cT+=4; ')
op(0x9F, 'rg[0]=(rg[0]&255)|((fl&255)<<8); cT+=4; ')

op(0xA0, 'FW(a) s=3; if(ovr>=0)s=ovr; LB(v,s,a) rg[0]=(rg[0]&65280)|v; cT+=14; ')
op(0xA1, 'FW(a) s=3; if(ovr>=0)s=ovr; LW(v,s,a) rg[0]=v; cT+=14; ')
op(0xA2, 'FW(a) s=3; if(ovr>=0)s=ovr; WB(s,a,rg[0]&255) cT+=14; ')
op(0xA3, 'FW(a) s=3; if(ovr>=0)s=ovr; WW(s,a,rg[0]) cT+=14; ')
op(0xA8, 'FB(v) ' + alu(4, 0, 'rg[0]&255', 'v', None) + 'cT+=4; ')
op(0xA9, 'FW(v) ' + alu(4, 1, 'rg[0]', 'v', None) + 'cT+=4; ')

# string instructions: A4-A7, AA-AF; rep is 0, 0xF2 or 0xF3
for o in (0xA4, 0xA5, 0xA6, 0xA7, 0xAA, 0xAB, 0xAC, 0xAD, 0xAE, 0xAF):
    op(o, 'StringOp(%d); ' % o)

for r in range(8):
    op(0xB0 + r, 'FB(v) SET8(%d,v) cT+=4; ' % r)
    op(0xB8 + r, 'FW(v) rg[%d]=v; cT+=4; ' % r)

RETN = 'FW(a) POP(v) ip=v; rg[4]=(rg[4]+a)&65535; cT+=24; '
RET = 'POP(v) ip=v; cT+=20; '
RETFN = 'FW(a) POP(v) POP(b) ip=v; sr[1]=b; rg[4]=(rg[4]+a)&65535; cT+=33; '
RETF = 'POP(v) POP(b) ip=v; sr[1]=b; cT+=34; '
# C0 C1 C8 C9: shifts by an immediate, ENTER, LEAVE on the 186 and 286;
# RET again on the 8088
SHI8 = 'FB(m) ' + RM8 + 'FB(n) n=n&31; v=Shift((m>>3)&7,0,v,n); ' + WRM8 + 'cT+=5+n; '
SHI16 = 'FB(m) ' + RM16 + 'FB(n) n=n&31; v=Shift((m>>3)&7,1,v,n); ' + WRM16 + 'cT+=5+n; '
op(0xC0, 'if(cpu286!=0){ %s} else { %s} ' % (SHI8, RETN))
op(0xC1, 'if(cpu286!=0){ %s} else { %s} ' % (SHI16, RET))
op(0xC2, RETN)
op(0xC3, RET)
op(0xC4, 'FB(m) ' + UD_REG + 'if(m<192)DecodeEA(m); LW(v,eaSeg,eaOff) LW(a,eaSeg,eaOff+2) rg[(m>>3)&7]=v; sr[0]=a; cT+=24; ')
op(0xC5, 'FB(m) ' + UD_REG + 'if(m<192)DecodeEA(m); LW(v,eaSeg,eaOff) LW(a,eaSeg,eaOff+2) rg[(m>>3)&7]=v; sr[3]=a; cT+=24; ')
op(0xC6, 'FB(m) ' + UD_REGFIELD + 'if(m<192)DecodeEA(m); FB(v) ' + WRM8 + mem_t(4, 10))
op(0xC7, 'FB(m) ' + UD_REGFIELD + 'if(m<192)DecodeEA(m); FW(v) ' + WRM16 + mem_t(4, 14))
op(0xC8, 'if(cpu286!=0){ FW(a) FB(b) Enter(a,b); cT+=11; } else { %s} ' % RETFN)
op(0xC9, 'if(cpu286!=0){ rg[4]=rg[5]; POP(v) rg[5]=v; cT+=5; } else { %s} ' % RETF)
op(0xCA, RETFN)
op(0xCB, RETF)
op(0xCC, 'Interrupt(3); cT+=1; ')
op(0xCD, 'FB(v) Interrupt(v); ')
op(0xCE, 'if((fl&OF)!=0)Interrupt(4); else cT+=4; ')
op(0xCF, 'POP(v) POP(b) POP(a) ip=v; sr[1]=b; SetFlags(a); cT+=32; ')

op(0xD0, 'FB(m) ' + RM8 + 'v=Shift((m>>3)&7,0,v,1); ' + WRM8 + mem_t(2, 15))
op(0xD1, 'FB(m) ' + RM16 + 'v=Shift((m>>3)&7,1,v,1); ' + WRM16 + mem_t(2, 23))
# the 286 takes the count mod 32
op(0xD2, 'FB(m) ' + RM8 + 'n=rg[1]&255; if(cpu286!=0)n=n&31; v=Shift((m>>3)&7,0,v,n); ' + WRM8 + 'cT+=8+4*n; ' + mem_t(0, 12))
op(0xD3, 'FB(m) ' + RM16 + 'n=rg[1]&255; if(cpu286!=0)n=n&31; v=Shift((m>>3)&7,1,v,n); ' + WRM16 + 'cT+=8+4*n; ' + mem_t(0, 20))
# AAM 0: the 286 leaves only PF set
op(0xD4, '''FB(b)
    a=rg[0]&255;
    if(b==0){ if(cpu286!=0)fl=(fl&~ARITH)|PF; else fl=(fl&~ARITH)|pzs8[0]; DivErr(); }
    else { v=a%b; rg[0]=((a/b)<<8)|v; fl=(fl&~ARITH)|pzs8[v]; cT+=83; } ''')
op(0xD5, '''FB(b)
    a=((rg[0]>>8)*b)&255;
    v=Alu8(0,rg[0]&255,a);
    rg[0]=v; cT+=60; ''')
op(0xD6, 'if((fl&CF)!=0)rg[0]=rg[0]|255; else rg[0]=rg[0]&65280; cT+=4; ')
op(0xD7, 's=3; if(ovr>=0)s=ovr; LB(v,s,(rg[3]+(rg[0]&255))&65535) rg[0]=(rg[0]&65280)|v; cT+=11; ')
for o in range(0xD8, 0xE0):
    op(o, 'FB(m) if(m<192){ DecodeEA(m); LB(v,eaSeg,eaOff) } cT+=2; ')

op(0xE0, 'FB(v) rg[1]=(rg[1]-1)&65535; if((rg[1]!=0)&&((fl&ZF)==0)){ if(v>=128)v=v-256; ip=(ip+v)&65535; cT+=19; } else cT+=5; ')
op(0xE1, 'FB(v) rg[1]=(rg[1]-1)&65535; if((rg[1]!=0)&&((fl&ZF)!=0)){ if(v>=128)v=v-256; ip=(ip+v)&65535; cT+=18; } else cT+=6; ')
op(0xE2, 'FB(v) rg[1]=(rg[1]-1)&65535; if(rg[1]!=0){ if(v>=128)v=v-256; ip=(ip+v)&65535; cT+=17; } else cT+=5; ')
op(0xE3, 'FB(v) if(rg[1]==0){ if(v>=128)v=v-256; ip=(ip+v)&65535; cT+=18; } else cT+=6; ')
op(0xE4, 'FB(a) rg[0]=(rg[0]&65280)|(CpuIn(a)&255); cT+=10; ')
op(0xE5, 'FB(a) v=CpuIn(a)&255; rg[0]=v|((CpuIn((a+1)&65535)&255)<<8); cT+=14; ')
op(0xE6, 'FB(a) CpuOut(a,rg[0]&255); cT+=10; ')
op(0xE7, 'FB(a) CpuOut(a,rg[0]&255); CpuOut((a+1)&65535,rg[0]>>8); cT+=14; ')
op(0xE8, 'FW(a) Push(ip); ip=(ip+a)&65535; cT+=23; ')
op(0xE9, 'FW(a) ip=(ip+a)&65535; cT+=15; ')
op(0xEA, 'FW(a) FW(b) ip=a; sr[1]=b; cT+=15; ')
op(0xEB, 'FB(v) if(v>=128)v=v-256; ip=(ip+v)&65535; cT+=15; ')
op(0xEC, 'rg[0]=(rg[0]&65280)|(CpuIn(rg[2])&255); cT+=8; ')
op(0xED, 'v=CpuIn(rg[2])&255; rg[0]=v|((CpuIn((rg[2]+1)&65535)&255)<<8); cT+=12; ')
op(0xEE, 'CpuOut(rg[2],rg[0]&255); cT+=8; ')
op(0xEF, 'CpuOut(rg[2],rg[0]&255); CpuOut((rg[2]+1)&65535,rg[0]>>8); cT+=12; ')

op(0xF4, 'halted=1; cT+=2; ')
op(0xF5, 'fl=fl^CF; cT+=2; ')
op(0xF6, 'FB(m) Group3(m,0); ')
op(0xF7, 'FB(m) Group3(m,1); ')
op(0xF8, 'fl=fl&~CF; cT+=2; ')
op(0xF9, 'fl=fl|CF; cT+=2; ')
op(0xFA, 'fl=fl&~IFL; cT+=2; ')
op(0xFB, 'fl=fl|IFL; cT+=2; ')
op(0xFC, 'fl=fl&~DF; cT+=2; ')
op(0xFD, 'fl=fl|DF; cT+=2; ')
op(0xFE, 'FB(m) Group45(m,0); ')
# FF inline but for the far CALL and JMP (Group45); in the switch a fault
# (FAULTEXIT: break) ends the switch, and with it the instruction
op(0xFF, 'FB(m) k=(m>>3)&7; if((k==3)||(k==5)){ Group45(m,1); } else { ' + RM16 + '''switch(k){
    case 0: a=v; t=(a+1)&65535; fl=(fl&~(ARITH-CF))|pzs16[t]|((a^1^t)&AF); if(t==32768)fl=fl|OF; v=t;
        if(m>=192){ rg[m&7]=v; cT+=3; } else { WW(eaSeg,eaOff,v) cT+=23; } break;
    case 1: a=v; t=(a-1)&65535; fl=(fl&~(ARITH-CF))|pzs16[t]|((a^1^t)&AF); if(t==32767)fl=fl|OF; v=t;
        if(m>=192){ rg[m&7]=v; cT+=3; } else { WW(eaSeg,eaOff,v) cT+=23; } break;
    case 2: Push(ip); ip=v; cT+=24; break;
    case 4: ip=v; cT+=15; break;
    default:
        if((m==0xF4||m==0xFC)&&(cpu286==0)){ rg[4]=(rg[4]-2)&65535; WW(2,rg[4],rg[4]) }
        else Push(v);
        cT+=24; break; } } ''')

# ---------------------------------------------------------------- the rest

POST = r'''
// F6/F7: TEST NOT NEG MUL IMUL DIV IDIV on r/m (w: 0 byte, 1 word)
void Group3(int m, int w)
{
    int k=(m>>3)&7;
    int v=0;
    int a=0;
    int r=0;
    int q=0;
    if(w==0)
    {
        if(m>=192)v=GET8(m&7); else { DecodeEA(m); LB(v,eaSeg,eaOff) }
    }
    else
    {
        if(m>=192)v=rg[m&7]; else { DecodeEA(m); LW(v,eaSeg,eaOff) }
    }
    switch(k)
    {
        case 0:
        case 1:
            if(w==0)
            {
                FB(a)
                Alu8(4,v,a);
            }
            else
            {
                FW(a)
                Alu16(4,v,a);
            }
            cT+=5;
            return;
        case 2:
            if(w==0)v=(~v)&255; else v=(~v)&65535;
            cT+=3;
            break;
        case 3:
            if(w==0)v=Alu8(5,0,v); else v=Alu16(5,0,v);
            cT+=3;
            break;
        case 4:
            if(w==0)
            {
                r=(rg[0]&255)*v;
                rg[0]=r;
                fl=fl&~(CF|OF);
                if(r>=256)fl=fl|CF|OF;
                fl=(fl&~(SF|ZF|PF))|pzs8[(r>>8)&255];
                if(r==0)fl=fl|ZF; else fl=fl&~ZF;
                cT+=70;
            }
            else
            {
                a=rg[0];
                r=(a&255)*v;
                q=(a>>8)*v+(r>>8);
                rg[0]=(r&255)|((q&255)<<8);
                rg[2]=(q>>8)&65535;
                fl=fl&~(CF|OF);
                if(rg[2]!=0)fl=fl|CF|OF;
                fl=(fl&~(SF|ZF|PF))|Pzs16(rg[2]);
                if((rg[0]|rg[2])==0)fl=fl|ZF; else fl=fl&~ZF;
                cT+=118;
            }
            return;
        case 5:
            if(w==0)
            {
                a=rg[0]&255;
                if(a>=128)a=a-256;
                if(v>=128)v=v-256;
                r=(a*v)&65535;
                rg[0]=r;
                fl=fl&~(CF|OF);
                q=r&255;
                if(q>=128)q=q|65280;
                if(q!=r)fl=fl|CF|OF;
                fl=(fl&~(SF|ZF|PF))|pzs8[(r>>8)&255];
                if(r==0)fl=fl|ZF; else fl=fl&~ZF;
                cT+=80;
            }
            else
            {
                a=rg[0];
                if(a>=32768)a=a-65536;
                if(v>=32768)v=v-65536;
                // |a*v| <= 2^30: fits in an int
                r=a*v;
                q=(r>>16)&65535;
                r=r&65535;
                rg[0]=r;
                rg[2]=q;
                fl=fl&~(CF|OF);
                a=0;
                if(r>=32768)a=65535;
                if(q!=a)fl=fl|CF|OF;
                fl=(fl&~(SF|ZF|PF))|Pzs16(q);
                if((r|q)==0)fl=fl|ZF; else fl=fl&~ZF;
                cT+=128;
            }
            return;
        case 6:
            if(w==0)
            {
                a=rg[0];
                if(v==0){ DivErr(); return; }
                q=a/v;
                if(q>255){ DivErr(); return; }
                rg[0]=q|((a%v)<<8);
                cT+=80;
            }
            else
            {
                // DX:AX / v, 32 bits unsigned: by long division in two steps
                if(v==0){ DivErr(); return; }
                if(rg[2]>=v){ DivErr(); return; }
                int hi=rg[2];
                int lo=rg[0];
                int qq=0;
                for(int i=15;i>=0;i--)
                {
                    hi=(hi<<1)|((lo>>i)&1);
                    qq=qq<<1;
                    if(hi>=v)
                    {
                        hi=hi-v;
                        qq=qq|1;
                    }
                }
                rg[0]=qq&65535;
                rg[2]=hi&65535;
                cT+=144;
            }
            return;
        case 7:
            if(w==0)
            {
                a=rg[0];
                if(a>=32768)a=a-65536;
                if(v>=128)v=v-256;
                if(v==0){ DivErr(); return; }
                q=a/v;
                r=a-q*v;
                if((q>127)||(q<-127))
                {
                    // -128 is a quotient on the 286
                    if((cpu286==0)||(q!=-128)){ DivErr(); return; }
                }
                if((rep!=0)&&(cpu286==0))q=-q;  // a REP prefix negates the quotient (8088)
                rg[0]=(q&255)|((r&255)<<8);
                cT+=101;
            }
            else
            {
                if(v>=32768)v=v-65536;
                if(v==0){ DivErr(); return; }
                int neg=0;
                int hi=rg[2];
                int lo=rg[0];
                if(hi>=32768)
                {
                    // negate DX:AX
                    lo=(~lo)&65535;
                    hi=(~hi)&65535;
                    lo=lo+1;
                    if(lo>65535)
                    {
                        lo=lo&65535;
                        hi=(hi+1)&65535;
                    }
                    neg=1;
                }
                int dv=v;
                int dneg=0;
                if(dv<0)
                {
                    dv=-dv;
                    dneg=1;
                }
                if(hi>=dv){ DivErr(); return; }
                int qq=0;
                for(int i=15;i>=0;i--)
                {
                    hi=(hi<<1)|((lo>>i)&1);
                    qq=qq<<1;
                    if(hi>=dv)
                    {
                        hi=hi-dv;
                        qq=qq|1;
                    }
                }
                if(neg!=dneg)
                {
                    if(qq>32767)
                    {
                        // -32768 is a quotient on the 286
                        if((cpu286==0)||(qq!=32768)){ DivErr(); return; }
                    }
                    qq=-qq;
                }
                else if(qq>32767){ DivErr(); return; }
                if(neg!=0)hi=-hi;
                if((rep!=0)&&(cpu286==0))qq=-qq;   // a REP prefix negates the quotient (8088)
                rg[0]=qq&65535;
                rg[2]=hi&65535;
                cT+=165;
            }
            return;
    }
    if(w==0)
    {
        if(m>=192){ SET8(m&7,v) } else { WB(eaSeg,eaOff,v) cT+=13; }
    }
    else
    {
        if(m>=192)rg[m&7]=v; else { WW(eaSeg,eaOff,v) cT+=21; }
    }
}

// FE (w=0): INC DEC r/m8; FF (w=1): INC DEC CALL CALLF JMP JMPF PUSH
void Group45(int m, int w)
{
    int k=(m>>3)&7;
    int v=0;
    if(w==0)
    {
        if(m>=192)v=GET8(m&7); else { DecodeEA(m); LB(v,eaSeg,eaOff) }
        if(k==0)v=Inc8(v);
        else if(k==1)v=Dec8(v);
        else
        {
            if(cpu286!=0)faultN=6;
            return;
        }
        if(m>=192){ SET8(m&7,v) cT+=3; } else { WB(eaSeg,eaOff,v) cT+=15; }
        return;
    }
    if(cpu286!=0)
    {
        // a far CALL or JMP needs memory
        if((m>=192)&&((k==3)||(k==5)))
        {
            faultN=6;
            return;
        }
    }
    if(m>=192)v=rg[m&7]; else { DecodeEA(m); LW(v,eaSeg,eaOff) }
    switch(k)
    {
        case 0:
        case 1:
            if(k==0)v=Inc16(v); else v=Dec16(v);
            if(m>=192){ rg[m&7]=v; cT+=3; } else { WW(eaSeg,eaOff,v) cT+=23; }
            return;
        case 2:
            Push(ip);
            ip=v;
            cT+=24;
            return;
        case 3:
            LW(k,eaSeg,eaOff+2)
            Push(sr[1]);
            Push(ip);
            ip=v;
            sr[1]=k;
            cT+=53;
            return;
        case 4:
            ip=v;
            cT+=15;
            return;
        case 5:
            ip=v;
            LW(k,eaSeg,eaOff+2)
            sr[1]=k;
            cT+=32;
            return;
        case 6:
        case 7:
            if((m==0xF4||m==0xFC)&&(cpu286==0))
            {
                // PUSH SP pushes the new SP (the 8088; the 286 the old)
                rg[4]=(rg[4]-2)&65535;
                WW(2,rg[4],rg[4])
            }
            else Push(v);
            cT+=24;
            return;
    }
}

int tSlice=0;       // the end of the time slice: a long REP stops there

// cT back to the machine's time (cycles since cpuC0, scaled for a 286)
void CpuSync()
{
    if(cpuMul!=256)
    {
        cyAcc=cyAcc+(cT-cpuC0)*cpuMul;
        cT=cpuC0+(cyAcc>>8);
        cyAcc=cyAcc&255;
    }
    cpuC0=cT;
}

// cpuLim from tSlice (after CpuSync; a long slice ends sooner, the caller
// goes on)
void CpuLimit()
{
    if(cpuMul==256)
    {
        cpuLim=tSlice;
        return;
    }
    int d=tSlice-cpuC0;
    if(d>1000000)d=1000000;
    cpuLim=cpuC0+(d*256-cyAcc+cpuMul-1)/cpuMul;
}

// the ports, with the time right for the devices (which may end the slice)
int CpuIn(int port)
{
    CpuSync();
    int v=PortIn(port);
    csb=sr[1]<<4;
    cpuC0=cT;
    CpuLimit();
    return v;
}

void CpuOut(int port, int v)
{
    CpuSync();
    PortOut(port,v);
    csb=sr[1]<<4;
    cpuC0=cT;
    CpuLimit();
}

// MOVS CMPS STOS LODS SCAS (one at a time while REP repeats them, so an
// interrupt can come between: the instruction is then started again)
// a word string access at FFFFh on the 286: exception 13, with the
// pointer (SI or DI, register r) moved on, and those before it (the 286
// moves each when it has used it; CMPSW reads [DI] first); with a REP, CX
// goes down by n (as the 286 does: 1 for a read, 2 for a write, 0 for
// CMPSW's first read)
#define SFAULT(r,n) if(cpu286!=0){ if(rg[r]==65535){ rg[r]=(rg[r]+d)&65535; if(rep!=0)rg[1]=(rg[1]-(n))&65535; faultN=13; return; } }

void StringOp(int o)
{
    int s=3;
    if(ovr>=0)s=ovr;
    int w=o&1;
    int d=1+w;
    if((fl&DF)!=0)d=-d;
    int a=0;
    int b=0;
    if(rep!=0)
    {
        cT+=9;
    }
    while(1)
    {
        if(rep!=0)
        {
            if(rg[1]==0)return;
        }
        switch(o)
        {
            case 0xA4:
                LB(a,s,rg[6])
                WB(0,rg[7],a)
                rg[6]=(rg[6]+d)&65535;
                rg[7]=(rg[7]+d)&65535;
                cT+=17;
                break;
            case 0xA5:
                SFAULT(6,1)
                LW(a,s,rg[6])
                rg[6]=(rg[6]+d)&65535;
                SFAULT(7,2)
                WW(0,rg[7],a)
                rg[7]=(rg[7]+d)&65535;
                cT+=25;
                break;
            case 0xA6:
                LB(a,s,rg[6])
                LB(b,0,rg[7])
                Alu8(7,a,b);
                rg[6]=(rg[6]+d)&65535;
                rg[7]=(rg[7]+d)&65535;
                cT+=22;
                break;
            case 0xA7:
                SFAULT(7,0)
                LW(b,0,rg[7])
                rg[7]=(rg[7]+d)&65535;
                SFAULT(6,1)
                LW(a,s,rg[6])
                rg[6]=(rg[6]+d)&65535;
                Alu16(7,a,b);
                cT+=30;
                break;
            case 0xAA:
                WB(0,rg[7],rg[0]&255)
                rg[7]=(rg[7]+d)&65535;
                cT+=10;
                break;
            case 0xAB:
                SFAULT(7,2)
                WW(0,rg[7],rg[0])
                rg[7]=(rg[7]+d)&65535;
                cT+=14;
                break;
            case 0xAC:
                LB(a,s,rg[6])
                rg[0]=(rg[0]&65280)|a;
                rg[6]=(rg[6]+d)&65535;
                cT+=12;
                break;
            case 0xAD:
                SFAULT(6,1)
                LW(a,s,rg[6])
                rg[0]=a;
                rg[6]=(rg[6]+d)&65535;
                cT+=16;
                break;
            case 0xAE:
                LB(b,0,rg[7])
                Alu8(7,rg[0]&255,b);
                rg[7]=(rg[7]+d)&65535;
                cT+=15;
                break;
            case 0xAF:
                SFAULT(7,1)
                LW(b,0,rg[7])
                Alu16(7,rg[0],b);
                rg[7]=(rg[7]+d)&65535;
                cT+=19;
                break;
        }
        if(rep==0)return;
        rg[1]=(rg[1]-1)&65535;
        if((o==0xA6)||(o==0xA7)||(o==0xAE)||(o==0xAF))
        {
            if((rep==0xF3)&&((fl&ZF)==0))return;
            if((rep==0xF2)&&((fl&ZF)!=0))return;
        }
        if(rg[1]==0)return;
        if(cT>=cpuLim)
        {
            // more to do: come back to this instruction (after interrupts)
            ip=cpuIP;
            return;
        }
    }
}
'''

w(POST)

w(r'''
// the length of the instruction at IP after its opcode op (for the 286's
// limit of 10 bytes; only needed with 5 prefixes or more)
int InsnLen(int op)
{
    int n=0;
    int m=0;
    int imm=0;
    int rm=0;
    int a=((sr[1]<<4)+ip)&AMASK;
    if(op<0x40)
    {
        if((op&7)<4)rm=1;
        else if((op&7)==4)imm=1;
        else if((op&7)==5)imm=2;
    }
    else if(op==0x62||op==0x63||(op>=0x84&&op<=0x8F)||op==0xC4||op==0xC5||(op>=0xD0&&op<=0xD3)||(op>=0xD8&&op<=0xDF)||op==0xFE||op==0xFF)rm=1;
    else if(op==0x69||op==0x81||op==0xC7)
    {
        rm=1;
        imm=2;
    }
    else if(op==0x6B||op==0x80||op==0x82||op==0x83||op==0xC0||op==0xC1||op==0xC6)
    {
        rm=1;
        imm=1;
    }
    else if(op==0xF6||op==0xF7)
    {
        rm=1;
        if((RD(a)&0x30)==0)imm=1+(op&1);
    }
    else if(op==0x6A||(op>=0x70&&op<=0x7F)||op==0xA8||(op>=0xB0&&op<=0xB7)||op==0xCD||op==0xD4||op==0xD5||(op>=0xE0&&op<=0xE7)||op==0xEB)imm=1;
    else if(op==0x68||(op>=0xA0&&op<=0xA3)||op==0xA9||(op>=0xB8&&op<=0xBF)||op==0xC2||op==0xCA||op==0xE8||op==0xE9)imm=2;
    else if(op==0xC8)imm=3;
    else if(op==0x9A||op==0xEA)imm=4;
    else if(op==0x0F)
    {
        n=1;
        if(RD(a)<2)rm=1;
        a=(a+1)&AMASK;
    }
    if(rm!=0)
    {
        m=RD(a);
        n++;
        if((m>>6)==1)n++;
        else if((m>>6)==2)n=n+2;
        else if((m&0xC7)==6)n=n+2;
    }
    return n+imm;
}

// the length of the instruction at cpuIP, from IP after one of its
// prefixes: the prefixes, the opcode and the rest
int PfxLen()
{
    int i0=ip;
    int n=(ip-cpuIP)&65535;
    int op=RD((csb+ip)&AMASK);
    while((op==0x26)||(op==0x2E)||(op==0x36)||(op==0x3E)||(op>=0xF0&&op<=0xF3))
    {
        ip=(ip+1)&65535;
        n++;
        op=RD((csb+ip)&AMASK);
    }
    ip=(ip+1)&65535;
    n=n+1+InsnLen(op);
    ip=i0;
    return n;
}

// a divide error: on the 286 it comes back to the instruction
void DivErr()
{
    if(cpu286!=0)faultN=0; else Interrupt(0);
}

// 60h PUSHA, 61h POPA
void Pusha()
{
    int s=rg[4];
    Push(rg[0]);
    Push(rg[1]);
    Push(rg[2]);
    Push(rg[3]);
    Push(s);
    Push(rg[5]);
    Push(rg[6]);
    Push(rg[7]);
}

void Popa()
{
    int r[8];
    for(int i=7;i>=0;i--)
    {
        POP(r[i])
    }
    for(int i=0;i<8;i++)
    {
        if(i!=4)rg[i]=r[i];
    }
}

// 62h BOUND r16,m16&16: exception 5 when the register is outside
void Bound(int m)
{
    if(m>=192)
    {
        faultN=6;
        return;
    }
    DecodeEA(m);
    int lo=0;
    int hi=0;
    LW(lo,eaSeg,eaOff)
    LW(hi,eaSeg,eaOff+2)
    int v=rg[(m>>3)&7];
    if(v>=32768)v=v-65536;
    if(lo>=32768)lo=lo-65536;
    if(hi>=32768)hi=hi-65536;
    if((v<lo)||(v>hi))faultN=5;
}

// 69h, 6Bh IMUL r16,r/m16,imm: v times b (signed) into the reg field
void ImulImm(int m, int v, int b)
{
    if(v>=32768)v=v-65536;
    if(b>=32768)b=b-65536;
    int r=v*b;
    int lo=r&65535;
    rg[(m>>3)&7]=lo;
    int x=lo;
    if(x>=32768)x=x-65536;
    fl=fl&~(CF|OF);
    if(x!=r)fl=fl|CF|OF;
    fl=(fl&~(SF|ZF|PF))|Pzs16(lo);
}

// C8h ENTER size,level
// (a fault leaves BP as it was)
void Enter(int size, int level)
{
    int bp0=rg[5];
    level=level&31;
    Push(rg[5]);
    int frame=rg[4];
    if(level>0)
    {
        for(int i=1;i<level;i++)
        {
            int t=0;
            rg[5]=(rg[5]-2)&65535;
            if(rg[5]==65535)faultN=13;
            else
            {
                LW(t,2,rg[5])
                Push(t);
            }
            if(faultN>=0)
            {
                rg[5]=bp0;
                return;
            }
        }
        Push(frame);
    }
    if(faultN>=0)return;
    rg[5]=frame;
    rg[4]=(rg[4]-size)&65535;
}

// 6Ch-6Fh INSB INSW OUTSB OUTSW, as StringOp
void StringIO(int o)
{
    int s=3;
    if(ovr>=0)s=ovr;
    int w=o&1;
    int d=1+w;
    if((fl&DF)!=0)d=-d;
    int a=0;
    while(1)
    {
        if(rep!=0)
        {
            if(rg[1]==0)return;
        }
        if(o==0x6C)
        {
            a=CpuIn(rg[2])&255;
            WB(0,rg[7],a)
            rg[7]=(rg[7]+d)&65535;
        }
        else if(o==0x6D)
        {
            SFAULT(7,2)
            a=(CpuIn(rg[2])&255)|((CpuIn((rg[2]+1)&65535)&255)<<8);
            WW(0,rg[7],a)
            rg[7]=(rg[7]+d)&65535;
        }
        else if(o==0x6E)
        {
            LB(a,s,rg[6])
            CpuOut(rg[2],a);
            rg[6]=(rg[6]+d)&65535;
        }
        else
        {
            SFAULT(6,1)
            LW(a,s,rg[6])
            CpuOut(rg[2],a&255);
            CpuOut((rg[2]+1)&65535,a>>8);
            rg[6]=(rg[6]+d)&65535;
        }
        cT+=5;
        if(rep==0)return;
        rg[1]=(rg[1]-1)&65535;
        if(rg[1]==0)return;
        if(cT>=cpuLim)
        {
            ip=cpuIP;
            return;
        }
    }
}

// 0Fh: the 286's two byte opcodes (real mode)
void Op0F()
{
    int b=0;
    int m=0;
    int k=0;
    int v=0;
    FB(b)
    if(b==6)
    {
        // CLTS
        msw=msw&~8;
        cT+=2;
        return;
    }
    if(b!=1)
    {
        faultN=6;
        return;
    }
    FB(m)
    k=(m>>3)&7;
    if(k==4)
    {
        // SMSW
        if(m>=192)rg[m&7]=msw;
        else
        {
            DecodeEA(m);
            WW(eaSeg,eaOff,msw)
        }
        cT+=3;
        return;
    }
    if(k==6)
    {
        // LMSW: PE stays once set
        if(m>=192)v=rg[m&7];
        else
        {
            DecodeEA(m);
            LW(v,eaSeg,eaOff)
        }
        msw=0xFFF0|(msw&1)|(v&15);
        cT+=3;
        return;
    }
    if((k>3)||(m>=192))
    {
        faultN=6;
        return;
    }
    DecodeEA(m);
    int d=(k&1)*3;
    if(k<2)
    {
        // SGDT, SIDT: the limit, the base, FFh
        WW(eaSeg,eaOff,dtr[d])
        WW(eaSeg,eaOff+2,dtr[d+1])
        WB(eaSeg,eaOff+4,dtr[d+2])
        WB(eaSeg,eaOff+5,255)
    }
    else
    {
        // LGDT, LIDT
        LW(v,eaSeg,eaOff)
        dtr[d]=v;
        LW(v,eaSeg,eaOff+2)
        dtr[d+1]=v;
        LB(v,eaSeg,eaOff+4)
        dtr[d+2]=v;
        if(d==3)idtBase=(dtr[4]|(dtr[5]<<16))&AMASK;
    }
    cT+=11;
}

#undef FAULTEXIT
#define FAULTEXIT break;
''')

# the run loop with the switch
w('''
// runs instructions until cT reaches tEnd, or tSlice if a device lowers
// it meanwhile (an event due sooner)
void CpuRun(int tEnd)
{
    int op=0;
    int m=0;
    int v=0;
    int a=0;
    int b=0;
    int k=0;
    int n=0;
    int s=0;
    int t=0;
    int slow=0;
    int npfx=0;         // prefixes taken (cpuIP: the first)
    int slow0=0;
    if(cpuStep!=0)slow0=4;
    sp0=rg[4];
    ovr=-1;
    rep=0;
    tSlice=tEnd;
    csb=sr[1]<<4;
    cpuC0=cT;
    CpuLimit();
    // slow: work at the end of the instruction (2: prefixes to clear, 4:
    // one step, TFL: the trap flag), or 8: a prefix was taken, its
    // instruction follows; and the 286's exceptions (faultN)
    while(1)
    {
        if(((cT>=cpuLim)|irqLine|halted|slow|(faultN>=0))!=0)
        {
            if((slow&8)==0)
            {
                if((slow|(faultN+1))!=0)
                {
                    if((slow&2)!=0)
                    {
                        ovr=-1;
                        rep=0;
                        npfx=0;
                    }
                    if(faultN>=0)
                    {
                        // the 286's exceptions come back to the instruction
                        ip=cpuIP;
                        rg[4]=sp0;
                        k=faultN;
                        faultN=-1;
                        Interrupt(k);
                    }
                    if((slow&TFL)!=0)
                    {
                        Interrupt(1);
                    }
                    if((slow&4)!=0)
                    {
                        cpuOp=op;
                        break;
                    }
                    slow=0;
                }
                if(cT>=cpuLim)break;
                if((irqLine!=0)&&(inhibit==0))
                {
                    if((fl&IFL)!=0)
                    {
                        CpuSync();
                        Interrupt(IrqAck());
                        CpuLimit();
                    }
                }
                if(halted!=0)
                {
                    CpuSync();
                    if(cT<tSlice)cT=tSlice;
                    cpuC0=cT;
                    break;
                }
            }
        }
        inhibit=0;
        slow=(fl&TFL)|slow0|(slow&2);
        cpuIP=(ip-npfx)&65535;
        sp0=rg[4];
        FB(op)
        switch(op)
        {
''')
for n in sorted(CASES):
    code = ' '.join(l.strip() for l in CASES[n].strip().split('\n'))
    w('            case %d: { %s} continue;\n' % (n, code))
# the prefixes: the loop goes round to the next byte; on the 286, 5 of
# them or more can make the instruction longer than 10 bytes: exception 13
PFX_END = ('cT+=2; slow=slow|2; npfx++; if(cpu286!=0){ if(npfx>=5){ if(PfxLen()>10){ faultN=13; break; } } } '
           'slow=slow|8; continue;')
for n, c in ((0x26, 'ovr=0;'), (0x2E, 'ovr=1;'), (0x36, 'ovr=2;'), (0x3E, 'ovr=3;'),
             (0xF0, ''), (0xF1, ''), (0xF2, 'rep=op;'), (0xF3, 'rep=op;')):
    w('            case %d: %s %s\n' % (n, c, PFX_END))
w('''        }
    }
    CpuSync();
}
''')

missing = [hex(i) for i in range(256) if i not in CASES
           and i not in (0x26, 0x2E, 0x36, 0x3E, 0xF0, 0xF1, 0xF2, 0xF3)]
assert not missing, missing

print('// cpu8088.h - the 8088 CPU core of the PC/XT emulator (pcxt.cpp).')
print('// GENERATED by gen_8088.py - edit the generator, not this file.')
text = ''.join(OUT)
text = re.sub(r'(sr\[1\]=[^;]*;)', r'\1 csb=sr[1]<<4;', text)
text = text.replace('sr[(m>>3)&3]=v;', 'sr[(m>>3)&3]=v; csb=sr[1]<<4;')
print(text)
