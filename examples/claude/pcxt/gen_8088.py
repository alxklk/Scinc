#!/usr/bin/env python3
"""Generates cpu8088.h, the 8088 CPU core of the PC/XT emulator, in Scinc.

    python3 gen_8088.py > cpu8088.h

One big switch over the opcodes, with the decoding of the ModR/M byte, the
arithmetic, the shifts, multiply/divide and the string instructions in
small functions (in Scinc a function call costs about a dozen simple
statements, so the common paths are written inline).

Registers are rg[0..7] = AX CX DX BX SP BP SI DI (the ModR/M order) and
sr[0..3] = ES CS SS DS. Flags are one word, fl, in the 8086 layout; bits
12-15 and 1 always read as 1, as on the 8088.

Timing: cT counts clock cycles. Each instruction adds its documented 8088
count (the 8086 count plus 4 per extra byte of a word transfer) and the
effective address time; the prefetch queue and bus waits are not modelled.

The including file must define, before including cpu8088.h:
    RD(a)        read a byte at physical address a (0..0xFFFFF): instruction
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

OUT = []


def w(s):
    OUT.append(s)


# ---------------------------------------------------------------- helpers

PRE = r'''
int rg[8];          // AX CX DX BX SP BP SI DI
int sr[4];          // ES CS SS DS
int ip=0;
int fl=0xF002;
int cT=0;           // clock cycles
int halted=0;
int ovr=-1;         // segment override (a sr index) or -1
int eaOff=0;        // the last effective address: offset and segment index
int eaSeg=0;
int inhibit=0;      // 1: no interrupt after this instruction (MOV/POP SS)
int pzs8[256];      // parity, zero and sign flags of a byte
int cpuOp=0;        // the last opcode, for debugging
int cpuIP=0;        // where the last instruction started
int rep=0;          // the repeat prefix of this instruction: 0, 0xF2, 0xF3
int cpuStep=0;      // 1: CpuRun runs one whole instruction (the tests)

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

#define PH(s,o) (((sr[s]<<4)+((o)&65535))&1048575)
#define RB(s,o) RD(PH(s,o))
#define RW(s,o) (RD(PH(s,o))|(RD(PH(s,(o)+1))<<8))
// data reads (operands, string sources): video memory goes to BusRd
#define LB(x,s,o) { int la_=PH(s,o); if((la_>>17)==5)x=BusRd(la_); else x=RD(la_); }
#define LW(x,s,o) { int lb_=0; int lc_=0; LB(lb_,s,o) LB(lc_,s,(o)+1) x=lb_|(lc_<<8); }
#define WB(s,o,v) WR(PH(s,o),v)
#define WW(s,o,v) { int ww_=(v); WR(PH(s,o),ww_&255) WR(PH(s,(o)+1),ww_>>8) }
#define GET8(r) ((rg[(r)&3]>>(((r)&4)<<1))&255)
#define SET8(r,v) { int i8_=(r)&3; int s8_=((r)&4)<<1; rg[i8_]=(rg[i8_]&(65280>>s8_))|((v)<<s8_); }
#define FB(x) { x=RD(((sr[1]<<4)+ip)&1048575); ip=(ip+1)&65535; }
#define FW(x) { x=RD(((sr[1]<<4)+ip)&1048575)|(RD(((sr[1]<<4)+((ip+1)&65535))&1048575)<<8); ip=(ip+2)&65535; }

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
}

void CpuReset()
{
    for(int i=0;i<8;i++)rg[i]=0;
    sr[0]=0;
    sr[1]=0xFFFF;
    sr[2]=0;
    sr[3]=0;
    ip=0;
    fl=0xF002;
    halted=0;
    ovr=-1;
    inhibit=0;
}

void SetFlags(int v)
{
    fl=(v&0x0FD5)|0xF002;
}

// the flags P Z S of a word result
int Pzs16(int r)
{
    int f=pzs8[r&255]&PF;
    if((r&65535)==0)f=f|ZF;
    if((r&32768)!=0)f=f|SF;
    return f;
}

void Push(int v)
{
    rg[4]=(rg[4]-2)&65535;
    WW(2,rg[4],v)
}

int Pop()
{
    int v=RW(2,rg[4]);
    rg[4]=(rg[4]+2)&65535;
    return v;
}

void Interrupt(int n)
{
    Push(fl);
    fl=fl&~(IFL|TFL);
    Push(sr[1]);
    Push(ip);
    ip=RD(n*4)|(RD(n*4+1)<<8);
    sr[1]=RD(n*4+2)|(RD(n*4+3)<<8);
    halted=0;
    cT+=51;
}

// decodes the memory operand of ModR/M byte m (mod != 3): eaOff, eaSeg
void DecodeEA(int m)
{
    int md=m>>6;
    int r=m&7;
    int d=0;
    int seg=3;
    int t=0;
    if(md==1)
    {
        FB(d)
        if(d>=128)d=d-256;
        t=4;
    }
    else if(md==2)
    {
        FW(d)
        t=4;
    }
    switch(r)
    {
        case 0: eaOff=rg[3]+rg[6]; t+=7; break;
        case 1: eaOff=rg[3]+rg[7]; t+=8; break;
        case 2: eaOff=rg[5]+rg[6]; seg=2; t+=8; break;
        case 3: eaOff=rg[5]+rg[7]; seg=2; t+=7; break;
        case 4: eaOff=rg[6]; t+=5; break;
        case 5: eaOff=rg[7]; t+=5; break;
        case 6:
            if(md==0)
            {
                FW(eaOff)
                t=6;
            }
            else
            {
                eaOff=rg[5];
                seg=2;
                t+=5;
            }
            break;
        case 7: eaOff=rg[3]; t+=5; break;
    }
    eaOff=(eaOff+d)&65535;
    if(ovr>=0)
    {
        seg=ovr;
        t+=2;
    }
    eaSeg=seg;
    cT+=t;
}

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
    if(k==6)o=0;
    int f=fl&~(CF|OF);
    if(c!=0)f=f|CF;
    if(o!=0)f=f|OF;
    if(k>=4)
    {
        // shifts set S Z P from the result; A is cleared... as the 8088
        f=f&~(SF|ZF|PF|AF);
        if(w==0)f=f|pzs8[v];
        else f=f|Pzs16(v);
        if(k!=6&&(n&31)!=0)f=f|AF;
        if(k==6)f=f&~AF;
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
    CASES[n] = code


ALU = ['ADD', 'OR', 'ADC', 'SBB', 'AND', 'SUB', 'XOR', 'CMP']
JCC = [
    '(fl&OF)!=0', '(fl&OF)==0', '(fl&CF)!=0', '(fl&CF)==0',
    '(fl&ZF)!=0', '(fl&ZF)==0', '(fl&(CF|ZF))!=0', '(fl&(CF|ZF))==0',
    '(fl&SF)!=0', '(fl&SF)==0', '(fl&PF)!=0', '(fl&PF)==0',
    '((fl>>7)&1)!=((fl>>11)&1)', '((fl>>7)&1)==((fl>>11)&1)',
    '((fl&ZF)!=0)||(((fl>>7)&1)!=((fl>>11)&1))',
    '((fl&ZF)==0)&&(((fl>>7)&1)==((fl>>11)&1))',
]

# reading and writing the r/m operand: the memory form decodes the address
# once (DecodeEA), and the write goes to the same place
RM8 = 'if(m>=192)v=GET8(m&7); else { DecodeEA(m); LB(v,eaSeg,eaOff) } '
RM16 = 'if(m>=192)v=rg[m&7]; else { DecodeEA(m); LW(v,eaSeg,eaOff) } '
WRM8 = 'if(m>=192){ SET8(m&7,v) } else { WB(eaSeg,eaOff,v) } '
WRM16 = 'if(m>=192)rg[m&7]=v; else { WW(eaSeg,eaOff,v) } '


def mem_t(regt, memt):
    """cycles: regt when the operand is a register, memt when memory"""
    return 'if(m>=192)cT+=%d; else cT+=%d; ' % (regt, memt)


for k in range(8):
    base = k * 8
    # r/m8, r8
    wr8 = '' if k == 7 else WRM8
    wr16 = '' if k == 7 else WRM16
    rmw8 = 24 if k != 7 else 13
    rmw16 = 24 if k != 7 else 13
    op(base + 0, 'FB(m) ' + RM8 + 'v=Alu8(%d,v,GET8((m>>3)&7)); ' % k + wr8
       + mem_t(3, rmw8 - 8))
    op(base + 1, 'FB(m) ' + RM16 + 'v=Alu16(%d,v,rg[(m>>3)&7]); ' % k + wr16
       + mem_t(3, rmw16))
    op(base + 2, 'FB(m) ' + RM8 + 'v=Alu8(%d,GET8((m>>3)&7),v); ' % k
       + ('' if k == 7 else 'SET8((m>>3)&7,v) ') + mem_t(3, 9))
    op(base + 3, 'FB(m) ' + RM16 + 'v=Alu16(%d,rg[(m>>3)&7],v); ' % k
       + ('' if k == 7 else 'rg[(m>>3)&7]=v; ') + mem_t(3, 13))
    op(base + 4, 'FB(v) v=Alu8(%d,rg[0]&255,v); ' % k
       + ('' if k == 7 else 'rg[0]=(rg[0]&65280)|v; ') + 'cT+=4; ')
    op(base + 5, 'FW(v) v=Alu16(%d,rg[0],v); ' % k
       + ('' if k == 7 else 'rg[0]=v; ') + 'cT+=4; ')

# PUSH/POP segment registers; 0F is POP CS on the 8088
for s in range(4):
    op(s * 8 + 6, 'Push(sr[%d]); cT+=14; ' % s)
    op(s * 8 + 7, 'sr[%d]=Pop(); cT+=12; ' % s
       + ('inhibit=1; ' if s == 2 else ''))

# segment prefixes are handled before the switch (26 2E 36 3E)

op(0x27, '''
    a=rg[0]&255; b=fl&CF; t=fl&AF; v=a; fl=fl&~(CF|AF);
    k=0x99; if(t!=0)k=0x9F;
    if(((a&15)>9)||(t!=0)){ v=v+6; fl=fl|AF; }
    if((a>k)||(b!=0)){ v=v+0x60; fl=fl|CF; }
    v=v&255;
    fl=(fl&~(SF|ZF|PF|OF))|pzs8[v];
    if(((a^v)&(v&128))!=0)fl=fl|OF;
    rg[0]=(rg[0]&65280)|v; cT+=4; ''')
op(0x2F, '''
    a=rg[0]&255; b=fl&CF; t=fl&AF; v=a; fl=fl&~(CF|AF);
    k=0x99; if(t!=0)k=0x9F;
    if(((a&15)>9)||(t!=0)){ v=v-6; fl=fl|AF; }
    if((a>k)||(b!=0)){ v=v-0x60; fl=fl|CF; }
    v=v&255;
    fl=(fl&~(SF|ZF|PF|OF))|pzs8[v];
    if(((a^v)&(a&128))!=0)fl=fl|OF;
    rg[0]=(rg[0]&65280)|v; cT+=4; ''')
op(0x37, '''
    a=rg[0]&255;
    if(((a&15)>9)||((fl&AF)!=0)){ rg[0]=((((rg[0]>>8)+1)&255)<<8)|((a+6)&255); fl=fl|AF|CF; }
    else fl=fl&~(AF|CF);
    rg[0]=rg[0]&0xFF0F;
    cT+=8; ''')
op(0x3F, '''
    a=rg[0]&255;
    if(((a&15)>9)||((fl&AF)!=0)){ rg[0]=((((rg[0]>>8)-1)&255)<<8)|((a-6)&255); fl=fl|AF|CF; }
    else fl=fl&~(AF|CF);
    rg[0]=rg[0]&0xFF0F;
    cT+=8; ''')

for r in range(8):
    op(0x40 + r, 'rg[%d]=Inc16(rg[%d]); cT+=3; ' % (r, r))
    op(0x48 + r, 'rg[%d]=Dec16(rg[%d]); cT+=3; ' % (r, r))
    if r == 4:
        op(0x50 + r, 'rg[4]=(rg[4]-2)&65535; WW(2,rg[4],rg[4]) cT+=15; ')
    else:
        op(0x50 + r, 'Push(rg[%d]); cT+=15; ' % r)
    op(0x58 + r, 'v=Pop(); rg[%d]=v; cT+=12; ' % r)

for c in range(16):
    code = 'FB(v) if(%s){ if(v>=128)v=v-256; ip=(ip+v)&65535; cT+=16; } else cT+=4; ' % JCC[c]
    op(0x70 + c, code)
    op(0x60 + c, code)          # 60-6F are 70-7F again on the 8088

# group 1: 80 r/m8,imm8; 81 r/m16,imm16; 82 = 80; 83 r/m16,imm8 sign-extended
for o in (0x80, 0x82):
    op(o, 'FB(m) k=(m>>3)&7; ' + RM8 + 'FB(b) v=Alu8(k,v,b); if(k!=7){ '
       + WRM8 + '} ' + mem_t(4, 17))
op(0x81, 'FB(m) k=(m>>3)&7; ' + RM16 + 'FW(b) v=Alu16(k,v,b); if(k!=7){ '
   + WRM16 + '} ' + mem_t(4, 25))
op(0x83, 'FB(m) k=(m>>3)&7; ' + RM16 + 'FB(b) if(b>=128)b=b|65280; v=Alu16(k,v,b); if(k!=7){ '
   + WRM16 + '} ' + mem_t(4, 25))

op(0x84, 'FB(m) ' + RM8 + 'Alu8(4,v,GET8((m>>3)&7)); ' + mem_t(3, 9))
op(0x85, 'FB(m) ' + RM16 + 'Alu16(4,v,rg[(m>>3)&7]); ' + mem_t(3, 13))
op(0x86, 'FB(m) ' + RM8 + 'b=GET8((m>>3)&7); SET8((m>>3)&7,v) v=b; ' + WRM8 + mem_t(4, 17))
op(0x87, 'FB(m) ' + RM16 + 'b=rg[(m>>3)&7]; rg[(m>>3)&7]=v; v=b; ' + WRM16 + mem_t(4, 25))
op(0x88, 'FB(m) v=GET8((m>>3)&7); if(m<192)DecodeEA(m); ' + WRM8 + mem_t(2, 9))
op(0x89, 'FB(m) v=rg[(m>>3)&7]; if(m<192)DecodeEA(m); ' + WRM16 + mem_t(2, 13))
op(0x8A, 'FB(m) ' + RM8 + 'SET8((m>>3)&7,v) ' + mem_t(2, 8))
op(0x8B, 'FB(m) ' + RM16 + 'rg[(m>>3)&7]=v; ' + mem_t(2, 12))
op(0x8C, 'FB(m) v=sr[(m>>3)&3]; if(m<192)DecodeEA(m); ' + WRM16 + mem_t(2, 13))
# LEA: a register operand (undefined) leaves the last address
op(0x8D, 'FB(m) if(m<192)DecodeEA(m); rg[(m>>3)&7]=eaOff; cT+=2; ')
op(0x8E, 'FB(m) ' + RM16 + 'sr[(m>>3)&3]=v; if(((m>>3)&3)==2)inhibit=1; ' + mem_t(2, 12))
op(0x8F, 'FB(m) v=Pop(); if(m<192)DecodeEA(m); ' + WRM16 + mem_t(12, 25))

op(0x90, 'cT+=3; ')
for r in range(1, 8):
    op(0x90 + r, 'v=rg[0]; rg[0]=rg[%d]; rg[%d]=v; cT+=3; ' % (r, r))
op(0x98, 'if((rg[0]&128)!=0)rg[0]=rg[0]|65280; else rg[0]=rg[0]&255; cT+=2; ')
op(0x99, 'if((rg[0]&32768)!=0)rg[2]=65535; else rg[2]=0; cT+=5; ')
op(0x9A, 'FW(a) FW(b) Push(sr[1]); Push(ip); sr[1]=b; ip=a; cT+=36; ')
op(0x9B, 'cT+=4; ')
op(0x9C, 'Push(fl); cT+=14; ')
op(0x9D, 'SetFlags(Pop()); cT+=12; ')
op(0x9E, 'fl=(fl&65280)|((rg[0]>>8)&0xD5)|2; cT+=4; ')
op(0x9F, 'rg[0]=(rg[0]&255)|((fl&255)<<8); cT+=4; ')

op(0xA0, 'FW(a) s=3; if(ovr>=0)s=ovr; LB(v,s,a) rg[0]=(rg[0]&65280)|v; cT+=14; ')
op(0xA1, 'FW(a) s=3; if(ovr>=0)s=ovr; LW(v,s,a) rg[0]=v; cT+=14; ')
op(0xA2, 'FW(a) s=3; if(ovr>=0)s=ovr; WB(s,a,rg[0]&255) cT+=14; ')
op(0xA3, 'FW(a) s=3; if(ovr>=0)s=ovr; WW(s,a,rg[0]) cT+=14; ')
op(0xA8, 'FB(v) Alu8(4,rg[0]&255,v); cT+=4; ')
op(0xA9, 'FW(v) Alu16(4,rg[0],v); cT+=4; ')

# string instructions: A4-A7, AA-AF; rep is 0, 0xF2 or 0xF3
for o in (0xA4, 0xA5, 0xA6, 0xA7, 0xAA, 0xAB, 0xAC, 0xAD, 0xAE, 0xAF):
    op(o, 'StringOp(%d); ' % o)

for r in range(8):
    op(0xB0 + r, 'FB(v) SET8(%d,v) cT+=4; ' % r)
    op(0xB8 + r, 'FW(v) rg[%d]=v; cT+=4; ' % r)

RETN = 'FW(a) ip=Pop(); rg[4]=(rg[4]+a)&65535; cT+=24; '
RET = 'ip=Pop(); cT+=20; '
RETFN = 'FW(a) ip=Pop(); sr[1]=Pop(); rg[4]=(rg[4]+a)&65535; cT+=33; '
RETF = 'ip=Pop(); sr[1]=Pop(); cT+=34; '
op(0xC0, RETN)
op(0xC1, RET)
op(0xC2, RETN)
op(0xC3, RET)
op(0xC4, 'FB(m) if(m<192)DecodeEA(m); LW(v,eaSeg,eaOff) LW(a,eaSeg,eaOff+2) rg[(m>>3)&7]=v; sr[0]=a; cT+=24; ')
op(0xC5, 'FB(m) if(m<192)DecodeEA(m); LW(v,eaSeg,eaOff) LW(a,eaSeg,eaOff+2) rg[(m>>3)&7]=v; sr[3]=a; cT+=24; ')
op(0xC6, 'FB(m) if(m<192)DecodeEA(m); FB(v) ' + WRM8 + mem_t(4, 10))
op(0xC7, 'FB(m) if(m<192)DecodeEA(m); FW(v) ' + WRM16 + mem_t(4, 14))
op(0xC8, RETFN)
op(0xC9, RETF)
op(0xCA, RETFN)
op(0xCB, RETF)
op(0xCC, 'Interrupt(3); cT+=1; ')
op(0xCD, 'FB(v) Interrupt(v); ')
op(0xCE, 'if((fl&OF)!=0)Interrupt(4); else cT+=4; ')
op(0xCF, 'ip=Pop(); sr[1]=Pop(); SetFlags(Pop()); cT+=32; ')

op(0xD0, 'FB(m) ' + RM8 + 'v=Shift((m>>3)&7,0,v,1); ' + WRM8 + mem_t(2, 15))
op(0xD1, 'FB(m) ' + RM16 + 'v=Shift((m>>3)&7,1,v,1); ' + WRM16 + mem_t(2, 23))
op(0xD2, 'FB(m) ' + RM8 + 'n=rg[1]&255; v=Shift((m>>3)&7,0,v,n); ' + WRM8 + 'cT+=8+4*n; ' + mem_t(0, 12))
op(0xD3, 'FB(m) ' + RM16 + 'n=rg[1]&255; v=Shift((m>>3)&7,1,v,n); ' + WRM16 + 'cT+=8+4*n; ' + mem_t(0, 20))
op(0xD4, '''FB(b)
    a=rg[0]&255;
    if(b==0){ fl=(fl&~ARITH)|pzs8[0]; Interrupt(0); }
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
op(0xE4, 'FB(a) rg[0]=(rg[0]&65280)|(PortIn(a)&255); cT+=10; ')
op(0xE5, 'FB(a) v=PortIn(a)&255; rg[0]=v|((PortIn((a+1)&65535)&255)<<8); cT+=14; ')
op(0xE6, 'FB(a) PortOut(a,rg[0]&255); cT+=10; ')
op(0xE7, 'FB(a) PortOut(a,rg[0]&255); PortOut((a+1)&65535,rg[0]>>8); cT+=14; ')
op(0xE8, 'FW(a) Push(ip); ip=(ip+a)&65535; cT+=23; ')
op(0xE9, 'FW(a) ip=(ip+a)&65535; cT+=15; ')
op(0xEA, 'FW(a) FW(b) ip=a; sr[1]=b; cT+=15; ')
op(0xEB, 'FB(v) if(v>=128)v=v-256; ip=(ip+v)&65535; cT+=15; ')
op(0xEC, 'rg[0]=(rg[0]&65280)|(PortIn(rg[2])&255); cT+=8; ')
op(0xED, 'v=PortIn(rg[2])&255; rg[0]=v|((PortIn((rg[2]+1)&65535)&255)<<8); cT+=12; ')
op(0xEE, 'PortOut(rg[2],rg[0]&255); cT+=8; ')
op(0xEF, 'PortOut(rg[2],rg[0]&255); PortOut((rg[2]+1)&65535,rg[0]>>8); cT+=12; ')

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
op(0xFF, 'FB(m) Group45(m,1); ')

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
                if(v==0){ Interrupt(0); return; }
                q=a/v;
                if(q>255){ Interrupt(0); return; }
                rg[0]=q|((a%v)<<8);
                cT+=80;
            }
            else
            {
                // DX:AX / v, 32 bits unsigned: by long division in two steps
                if(v==0){ Interrupt(0); return; }
                if(rg[2]>=v){ Interrupt(0); return; }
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
                if(v==0){ Interrupt(0); return; }
                q=a/v;
                r=a-q*v;
                if((q>127)||(q<-127)){ Interrupt(0); return; }
                if(rep!=0)q=-q;     // a REP prefix negates the quotient (8088)
                rg[0]=(q&255)|((r&255)<<8);
                cT+=101;
            }
            else
            {
                if(v>=32768)v=v-65536;
                if(v==0){ Interrupt(0); return; }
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
                if(hi>=dv){ Interrupt(0); return; }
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
                    if(qq>32767){ Interrupt(0); return; }
                    qq=-qq;
                }
                else if(qq>32767){ Interrupt(0); return; }
                if(neg!=0)hi=-hi;
                if(rep!=0)qq=-qq;   // a REP prefix negates the quotient (8088)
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
        else return;
        if(m>=192){ SET8(m&7,v) cT+=3; } else { WB(eaSeg,eaOff,v) cT+=15; }
        return;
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
            Push(sr[1]);
            Push(ip);
            ip=v;
            LW(k,eaSeg,eaOff+2)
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
            if(m==0xF4||m==0xFC)
            {
                // PUSH SP pushes the new SP
                rg[4]=(rg[4]-2)&65535;
                WW(2,rg[4],rg[4])
            }
            else Push(v);
            cT+=24;
            return;
    }
}

int tSlice=0;       // the end of the time slice: a long REP stops there

// MOVS CMPS STOS LODS SCAS (one at a time while REP repeats them, so an
// interrupt can come between: the instruction is then started again)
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
                LW(a,s,rg[6])
                WW(0,rg[7],a)
                rg[6]=(rg[6]+d)&65535;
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
                LW(a,s,rg[6])
                LW(b,0,rg[7])
                Alu16(7,a,b);
                rg[6]=(rg[6]+d)&65535;
                rg[7]=(rg[7]+d)&65535;
                cT+=30;
                break;
            case 0xAA:
                WB(0,rg[7],rg[0]&255)
                rg[7]=(rg[7]+d)&65535;
                cT+=10;
                break;
            case 0xAB:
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
        if(cT>=tSlice)
        {
            // more to do: come back to this instruction (after interrupts)
            ip=cpuIP;
            return;
        }
    }
}
'''

w(POST)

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
    int tf=0;
    tSlice=tEnd;
    while(cT<tSlice)
    {
        if((irqLine!=0)&&(inhibit==0))
        {
            if((fl&IFL)!=0)
            {
                Interrupt(IrqAck());
            }
        }
        if(halted!=0)
        {
            cT=tSlice;
            break;
        }
        inhibit=0;
        tf=fl&TFL;
        cpuIP=ip;
        ovr=-1;
        rep=0;
        FB(op)
        while(1)
        {
            if(op==0x26)ovr=0;
            else if(op==0x2E)ovr=1;
            else if(op==0x36)ovr=2;
            else if(op==0x3E)ovr=3;
            else if((op==0xF2)||(op==0xF3))rep=op;
            else if((op!=0xF0)&&(op!=0xF1))break;
            cT+=2;
            FB(op)
        }
        cpuOp=op;
        switch(op)
        {
''')
for n in sorted(CASES):
    code = ' '.join(l.strip() for l in CASES[n].strip().split('\n'))
    w('            case %d: { %s} break;\n' % (n, code))
w('''        }
        if(tf!=0)
        {
            Interrupt(1);
        }
        if(cpuStep!=0)break;
    }
}
''')

missing = [hex(i) for i in range(256) if i not in CASES
           and i not in (0x26, 0x2E, 0x36, 0x3E, 0xF0, 0xF1, 0xF2, 0xF3)]
assert not missing, missing

print('// cpu8088.h - the 8088 CPU core of the PC/XT emulator (pcxt.cpp).')
print('// GENERATED by gen_8088.py - edit the generator, not this file.')
print(''.join(OUT))
