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
memory are exception 6.

With FPU defined the ESC instructions (D8h-DFh) go to the machine's
coprocessor, FpuEsc(opcode, ModR/M) with the address decoded (fpu287.h).

With PMODE defined (the AT, pcat286.cpp: pcmachine.h defines it, and AMASK
for the A20 gate) the 286's protected mode is compiled in: descriptor
caches (sb, slim, sacc) loaded through the GDT and LDT, limit and access
checks on every segment access (the fast paths keep a limit per segment
for reads and writes, -1 when only the slow path's checks will do), CPL
and IOPL, call gates with parameter copy and the inner stack from the TSS,
interrupt, trap and task gates, task switches (JMP, CALL, INT, IRET with
NT; the 286 TSS, busy bits, the back link), the faults with error codes,
double faults and the triple fault's shutdown (CpuShutdown, the machine's),
LAR LSL VERR VERW ARPL SLDT STR LLDT LTR, LOADALL, and #NM for the FPU
with MSW's EM and TS. Without PMODE the XT's core is what it was: the
same macros reduce to real mode (LMSW keeps the PE bit but nothing
changes).

Port I/O goes to the machine's PortIn/PortOut, and a word to
PortInW/PortOutW (the AT's hard disk has a 16 bit data port).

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
    int PortInW(int port);  void PortOutW(int port, int v); (word ports)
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
int pe=0;           // protected mode (the MSW's PE bit; PMODE only)
int cpl=0;          // the privilege level (protected mode)
int sb[4];          // the segments' descriptor caches: base,
int slim[4];        //  limit,
int sacc[4];        //  access byte; and for the fast paths the largest
int rlb[4];         //  offset a byte may be read at (-1: always the slow
int rlw[4];         //  path, which checks), a word below rlw; the same
int wlb[4];         //  for writes
int wlw[4];
int faultE=-1;      // the exception's error code (protected mode), or -1
int ldtS=0;         // LDTR: selector, base, limit
int ldtB=0;
int ldtL=0;
int trS=0;          // TR
int trB=0;
int trL=0;

#ifndef AMASK
#define AMASK 1048575
#endif
#define FAULTEXIT return;
void DivErr();
int LoadSeg(int s, int v);
int SegChk(int s, int o, int n, int wr);
void PmInt(int n, int e, int kind);
void CpuShutdown();
#ifdef FPU
void FpuEsc(int o, int m);
#endif
void PmJmp(int v, int off);
void PmCall(int v, int off);
void PmRet(int n);
void PmIret();
void Arpl(int m);
#ifdef PMODE
// the segment's base, from its descriptor cache
#define SB(s) sb[s]
// the fast paths: the offset is inside the segment (else the slow path
// checks it, PMCHK, and may fault)
#define ROKB(s,o) ((o)<=rlb[s])
#define ROKW(s,o) ((o)<rlw[s])
#define WOKW(s,o) ((o)<wlw[s])
#define PMCHK(s,o,n,w) if(pe!=0){ if(SegChk(s,o,n,w)!=0){ FAULTEXIT } }
// a segment register loaded (DS ES SS: the checks of protected mode)
#define SETSR(s,v) { int sv_=(v); if(pe!=0){ if(LoadSeg(s,sv_)!=0){ FAULTEXIT } } else { sr[s]=sv_; sb[s]=sv_<<4; } }
#define SETCS(v) { sr[1]=(v); sb[1]=sr[1]<<4; csb=sb[1]; }
#define CSB_SYNC
// IN OUT CLI STI: CPL <= IOPL; HLT, LMSW...: CPL 0
#define IOCHK if(pe!=0){ if(cpl>((fl>>12)&3)){ faultN=13; faultE=0; FAULTEXIT } }
#define CPL0CHK if(pe!=0){ if(cpl!=0){ faultN=13; faultE=0; FAULTEXIT } }
#else
#define SB(s) (sr[s]<<4)
#define ROKW(s,o) ((o)!=65535)
#define WOKW(s,o) ((o)!=65535)
#define PMCHK(s,o,n,w) { }
#define SETSR(s,v) { sr[s]=(v); }
#define SETCS(v) { sr[1]=(v); csb=sr[1]<<4; }
#define CSB_SYNC csb=sr[1]<<4;
#define IOCHK { }
#define CPL0CHK { }
#endif
#ifndef RAMFAST
#define RAMFAST(a) ((a)<0x9FFFF)
#endif
// x=Pop(), but the instruction stops if the pop faults (286)
#define POP(x) { int po_=rg[4]; if(ROKW(2,po_))x=RD16((SB(2)+po_)&AMASK); else { PMCHK(2,po_,2,0) if(po_==65535){ if(cpu286!=0){ faultN=13; FAULTEXIT } x=RD(PH(2,65535))|(RD(PH(2,0))<<8); } else x=RD16((SB(2)+po_)&AMASK); } rg[4]=(po_+2)&65535; }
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

#define PH(s,o) ((SB(s)+((o)&65535))&AMASK)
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
// a byte, without the segment's checks
#define LBR(x,s,o) { int la_=PH(s,o); if((la_>>17)==5)x=BusRd(la_); else x=RD(la_); }
#ifdef PMODE
#define LB(x,s,o) { int lbo_=(o)&65535; int la_=(sb[s]+lbo_)&AMASK; if(((la_>>17)==5)|(lbo_>rlb[s])){ PMCHK(s,lbo_,1,0) if((la_>>17)==5)x=BusRd(la_); else x=RD(la_); } else x=RD(la_); }
#define WB(s,o,v) { int wbo_=(o)&65535; if(wbo_>wlb[s]){ PMCHK(s,wbo_,1,1) } WR((sb[s]+wbo_)&AMASK,v) }
#else
#define LB(x,s,o) LBR(x,s,o)
#define WB(s,o,v) WR(PH(s,o),v)
#endif
// a word at offset FFFFh: exception 13 on the 286 (the 8088 wraps)
#define LW(x,s,o) { int lwo_=(o)&65535; int lwa_=(SB(s)+lwo_)&AMASK; if(RAMFAST(lwa_)&ROKW(s,lwo_))x=RD(lwa_)|(RD(lwa_+1)<<8); else { LWSLOW(x,s,lwo_) } }
#define LWSLOW(x,s,o) { int lb_=0; int lc_=0; PMCHK(s,o,2,0) if(cpu286!=0){ if((o)==65535){ faultN=13; FAULTEXIT } } LBR(lb_,s,o) LBR(lc_,s,(o)+1) x=lb_|(lc_<<8); }
#define WW(s,o,v) { int ww_=(v); int wwo_=(o)&65535; int wwa_=(SB(s)+wwo_)&AMASK; if(WOKW(s,wwo_)&WFAST(wwa_)){ WRFAST16(wwa_,ww_) } else { PMCHK(s,wwo_,2,1) if(wwo_==65535){ if(cpu286!=0){ faultN=13; FAULTEXIT } WR(PH(s,65535),ww_&255) WR(PH(s,0),ww_>>8) } else { WR16(wwa_,ww_) } } }
#define GET8(r) ((rg[(r)&3]>>(((r)&4)<<1))&255)
#define SET8(r,v) { int i8_=(r)&3; int s8_=((r)&4)<<1; rg[i8_]=(rg[i8_]&(65280>>s8_))|((v)<<s8_); }
#define FB(x) { x=RD((csb+ip)&AMASK); ip=(ip+1)&65535; }
// ESC: the coprocessor's (FPU: the machine has one), else the 8088's
// memory read of the operand
#ifdef FPU
#define FPUESC(o) if(m<192){ DecodeEA(m); } FpuEsc(o,m);
#else
#define FPUESC(o) if(m<192){ DecodeEA(m); LB(v,eaSeg,eaOff) }
#endif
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
    for(int i=0;i<4;i++)
    {
        sb[i]=sr[i]<<4;
        slim[i]=65535;
        sacc[i]=0x93;
        rlb[i]=65535;
        rlw[i]=65535;
        wlb[i]=65535;
        wlw[i]=65535;
    }
    sacc[1]=0x9B;
    csb=sb[1];
    pe=0;
    cpl=0;
    faultE=-1;
    ldtS=0;
    ldtB=0;
    ldtL=0;
    trS=0;
    trB=0;
    trL=0;
    dtr[0]=0xFFFF;
    dtr[1]=0;
    dtr[2]=0;
    dtr[3]=0x3FF;
    dtr[4]=0;
    dtr[5]=0;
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
    if(pe!=0)
    {
        int m=0x4DD5;
        if(cpl==0)m=m|0x3000;
        if(cpl<=((fl>>12)&3))m=m|IFL;
        fl=(fl&~m)|(v&m)|2;
        return;
    }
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
    if(pe!=0)
    {
        PmInt(n,-1,0);
        return;
    }
    Push(fl);
    fl=fl&~(IFL|TFL);
    Push(sr[1]);
    Push(ip);
    int a=(idtBase+n*4)&AMASK;
    ip=RD(a)|(RD((a+1)&AMASK)<<8);
    SETCS(RD((a+2)&AMASK)|(RD((a+3)&AMASK)<<8))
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
    pop = ('POP(v) SETSR(%d,v) cT+=12; ' % s if s != 1 else 'POP(v) SETCS(v) cT+=12; ') + ('inhibit=1; ' if s == 2 else '')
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
    0x63: 'FB(m) if(pe!=0){ Arpl(m); cT+=30; } else faultN=6; ',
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
op(0x8E, 'FB(m) if(cpu286!=0){ k=(m>>3)&7; if(k==1||k>=4){ faultN=6; break; } } ' + RM16 + 'SETSR((m>>3)&3,v) CSB_SYNC if(((m>>3)&3)==2)inhibit=1; ' + mem_t(2, 12))
# (a fault at the write leaves SP popped, on the 286)
op(0x8F, 'FB(m) ' + UD_REGFIELD + 'POP(v) sp0=rg[4]; if(m<192)DecodeEA(m); ' + WRM16 + mem_t(12, 25))

op(0x90, 'cT+=3; ')
for r in range(1, 8):
    op(0x90 + r, 'v=rg[0]; rg[0]=rg[%d]; rg[%d]=v; cT+=3; ' % (r, r))
op(0x98, 'if((rg[0]&128)!=0)rg[0]=rg[0]|65280; else rg[0]=rg[0]&255; cT+=2; ')
op(0x99, 'if((rg[0]&32768)!=0)rg[2]=65535; else rg[2]=0; cT+=5; ')
op(0x9A, 'FW(a) FW(b) if(pe!=0){ PmCall(b,a); cT+=36; continue; } Push(sr[1]); Push(ip); SETCS(b) ip=a; cT+=36; ')
op(0x9B, 'if((msw&10)==10){ faultN=7; break; } cT+=4; ')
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
RETFN = 'FW(a) if(pe!=0){ PmRet(a); cT+=33; continue; } POP(v) POP(b) ip=v; SETCS(b) rg[4]=(rg[4]+a)&65535; cT+=33; '
RETF = 'if(pe!=0){ PmRet(0); cT+=34; continue; } POP(v) POP(b) ip=v; SETCS(b) cT+=34; '
# C0 C1 C8 C9: shifts by an immediate, ENTER, LEAVE on the 186 and 286;
# RET again on the 8088
SHI8 = 'FB(m) ' + RM8 + 'FB(n) n=n&31; v=Shift((m>>3)&7,0,v,n); ' + WRM8 + 'cT+=5+n; '
SHI16 = 'FB(m) ' + RM16 + 'FB(n) n=n&31; v=Shift((m>>3)&7,1,v,n); ' + WRM16 + 'cT+=5+n; '
op(0xC0, 'if(cpu286!=0){ %s} else { %s} ' % (SHI8, RETN))
op(0xC1, 'if(cpu286!=0){ %s} else { %s} ' % (SHI16, RET))
op(0xC2, RETN)
op(0xC3, RET)
op(0xC4, 'FB(m) ' + UD_REG + 'if(m<192)DecodeEA(m); LW(v,eaSeg,eaOff) LW(a,eaSeg,eaOff+2) SETSR(0,a) rg[(m>>3)&7]=v; cT+=24; ')
op(0xC5, 'FB(m) ' + UD_REG + 'if(m<192)DecodeEA(m); LW(v,eaSeg,eaOff) LW(a,eaSeg,eaOff+2) SETSR(3,a) rg[(m>>3)&7]=v; cT+=24; ')
op(0xC6, 'FB(m) ' + UD_REGFIELD + 'if(m<192)DecodeEA(m); FB(v) ' + WRM8 + mem_t(4, 10))
op(0xC7, 'FB(m) ' + UD_REGFIELD + 'if(m<192)DecodeEA(m); FW(v) ' + WRM16 + mem_t(4, 14))
op(0xC8, 'if(cpu286!=0){ FW(a) FB(b) Enter(a,b); cT+=11; } else { %s} ' % RETFN)
op(0xC9, 'if(cpu286!=0){ rg[4]=rg[5]; POP(v) rg[5]=v; cT+=5; } else { %s} ' % RETF)
op(0xCA, RETFN)
op(0xCB, RETF)
# INT n, INT 3, INTO: in protected mode the gate's DPL is checked
op(0xCC, 'if(pe!=0)PmInt(3,-1,1); else Interrupt(3); cT+=1; ')
op(0xCD, 'FB(v) if(pe!=0)PmInt(v,-1,1); else Interrupt(v); ')
op(0xCE, 'if((fl&OF)!=0){ if(pe!=0)PmInt(4,-1,1); else Interrupt(4); } else cT+=4; ')
op(0xCF, 'if(pe!=0){ PmIret(); cT+=32; continue; } POP(v) POP(b) POP(a) ip=v; SETCS(b) SetFlags(a); cT+=32; ')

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
    op(o, 'if((msw&12)!=0){ faultN=7; break; } FB(m) FPUESC(%d) cT+=2; ' % o)

op(0xE0, 'FB(v) rg[1]=(rg[1]-1)&65535; if((rg[1]!=0)&&((fl&ZF)==0)){ if(v>=128)v=v-256; ip=(ip+v)&65535; cT+=19; } else cT+=5; ')
op(0xE1, 'FB(v) rg[1]=(rg[1]-1)&65535; if((rg[1]!=0)&&((fl&ZF)!=0)){ if(v>=128)v=v-256; ip=(ip+v)&65535; cT+=18; } else cT+=6; ')
op(0xE2, 'FB(v) rg[1]=(rg[1]-1)&65535; if(rg[1]!=0){ if(v>=128)v=v-256; ip=(ip+v)&65535; cT+=17; } else cT+=5; ')
op(0xE3, 'FB(v) if(rg[1]==0){ if(v>=128)v=v-256; ip=(ip+v)&65535; cT+=18; } else cT+=6; ')
op(0xE4, 'FB(a) IOCHK rg[0]=(rg[0]&65280)|(CpuIn(a)&255); cT+=10; ')
op(0xE5, 'FB(a) IOCHK rg[0]=CpuInW(a); cT+=14; ')
op(0xE6, 'FB(a) IOCHK CpuOut(a,rg[0]&255); cT+=10; ')
op(0xE7, 'FB(a) IOCHK CpuOutW(a,rg[0]); cT+=14; ')
op(0xE8, 'FW(a) Push(ip); ip=(ip+a)&65535; cT+=23; ')
op(0xE9, 'FW(a) ip=(ip+a)&65535; cT+=15; ')
op(0xEA, 'FW(a) FW(b) if(pe!=0){ PmJmp(b,a); cT+=15; continue; } ip=a; SETCS(b) cT+=15; ')
op(0xEB, 'FB(v) if(v>=128)v=v-256; ip=(ip+v)&65535; cT+=15; ')
op(0xEC, 'IOCHK rg[0]=(rg[0]&65280)|(CpuIn(rg[2])&255); cT+=8; ')
op(0xED, 'IOCHK rg[0]=CpuInW(rg[2]); cT+=12; ')
op(0xEE, 'IOCHK CpuOut(rg[2],rg[0]&255); cT+=8; ')
op(0xEF, 'IOCHK CpuOutW(rg[2],rg[0]); cT+=12; ')

op(0xF4, 'CPL0CHK halted=1; cT+=2; ')
op(0xF5, 'fl=fl^CF; cT+=2; ')
op(0xF6, 'FB(m) Group3(m,0); ')
op(0xF7, 'FB(m) Group3(m,1); ')
op(0xF8, 'fl=fl&~CF; cT+=2; ')
op(0xF9, 'fl=fl|CF; cT+=2; ')
op(0xFA, 'IOCHK fl=fl&~IFL; cT+=2; ')
op(0xFB, 'IOCHK fl=fl|IFL; cT+=2; ')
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

PM = r'''
// ---------------------------------------------------------------- protected mode
// The 286's: descriptors in the GDT and LDT (8 bytes: limit, base 24 bits,
// access byte), privilege levels, call gates, the IDT's interrupt, trap
// and task gates, task switches through 286 TSSs. A segment register's
// descriptor cache is sb, slim, sacc (and rlb rlw wlb wlw, worked out from
// them for the fast paths of LB LW WB WW). The functions check first and
// change the state after, so a fault (faultN, faultE) leaves the
// instruction undone: the run loop starts the exception with IP and SP as
// they were.

#define NTF 0x4000

// a word at physical address a
int PW(int a)
{
    return RD(a&AMASK)|(RD((a+1)&AMASK)<<8);
}

void PWW(int a, int v)
{
    WR(a&AMASK,v&255)
    WR((a+1)&AMASK,(v>>8)&255)
}

// an exception n with error code e (returns 1: "it faulted")
int Fault(int n, int e)
{
    faultN=n;
    faultE=e;
    return 1;
}

// the physical address of selector v's descriptor, or -1 when it is past
// its table's limit (or in an LDT that is not loaded)
int DescAddr(int v)
{
    int i=v&0xFFF8;
    if((v&4)!=0)
    {
        if((ldtS&0xFFFC)==0)return -1;
        if(i+7>ldtL)return -1;
        return (ldtB+i)&AMASK;
    }
    if(i+7>dtr[0])return -1;
    return (dtr[1]+(dtr[2]<<16)+i)&AMASK;
}

int DescBase(int d)
{
    return PW(d+2)|(RD((d+4)&AMASK)<<16);
}

// segment register s: selector v and its descriptor cache
void SegSet(int s, int v, int base, int lim, int acc)
{
    sr[s]=v;
    sb[s]=base;
    slim[s]=lim;
    sacc[s]=acc;
    int r=lim;
    int w=lim;
    if((acc&8)!=0)
    {
        // code: never written, read if readable
        w=-1;
        if((acc&2)==0)r=-1;
    }
    else
    {
        if((acc&2)==0)w=-1;
        if((acc&4)!=0)
        {
            // expand-down: the slow path checks
            r=-1;
            w=-1;
        }
    }
    if((acc&0x90)!=0x90)
    {
        // a null selector
        r=-1;
        w=-1;
    }
    rlb[s]=r;
    rlw[s]=r;
    wlb[s]=w;
    wlw[s]=w;
    if(s==1)csb=base;
}

// from the descriptor at d (and its accessed bit set)
void SegLoad(int s, int v, int d)
{
    int acc=RD((d+5)&AMASK);
    if((acc&1)==0)
    {
        acc=acc|1;
        WR((d+5)&AMASK,acc)
    }
    SegSet(s,v,DescBase(d),PW(d),acc);
}

// may n bytes at offset o of segment s be read (wr 0) or written (wr 1)?
// 1: no, the fault is set (#SS for SS, else #GP)
int SegChk(int s, int o, int n, int wr)
{
    int acc=sacc[s];
    int e=13;
    if(s==2)e=12;
    if((acc&0x90)!=0x90)return Fault(e,0);
    if((acc&8)!=0)
    {
        if(wr!=0)return Fault(e,0);
        if((acc&2)==0)return Fault(e,0);
    }
    else if(wr!=0)
    {
        if((acc&2)==0)return Fault(e,0);
    }
    int last=o+n-1;
    if((acc&0x0C)==4)
    {
        // expand-down: above the limit
        if((o<=slim[s])||(last>65535))return Fault(e,0);
    }
    else if(last>slim[s])return Fault(e,0);
    return 0;
}

// MOV POP LDS LES to ES (0), SS (2), DS (3) with selector v; 1: it faulted
int LoadSeg(int s, int v)
{
    int x=v&0xFFFC;
    if(x==0)
    {
        if(s==2)return Fault(13,0);
        SegSet(s,v,0,0,0);
        return 0;
    }
    int d=DescAddr(v);
    if(d<0)return Fault(13,x);
    int acc=RD((d+5)&AMASK);
    int dpl=(acc>>5)&3;
    if(s==2)
    {
        if(((v&3)!=cpl)||(dpl!=cpl)||((acc&0x1A)!=0x12))return Fault(13,x);
        if((acc&128)==0)return Fault(12,x);
    }
    else
    {
        // data, or readable code; not more privileged (but conforming code)
        if((acc&0x10)==0)return Fault(13,x);
        if((acc&0x0A)==0x08)return Fault(13,x);
        if((acc&0x0C)!=0x0C)
        {
            if((dpl<cpl)||(dpl<(v&3)))return Fault(13,x);
        }
        if((acc&128)==0)return Fault(11,x);
    }
    SegLoad(s,v,d);
    return 0;
}

// the stack, checked before it is written: pushes and peeks
void SPush(int v)
{
    rg[4]=(rg[4]-2)&65535;
    PWW(sb[2]+rg[4],v);
}

int SPeek(int i)
{
    return PW(sb[2]+((rg[4]+i)&65535));
}

// room for n bytes below SP? 1: no (#SS(0) set)
int StkRoom(int n)
{
    return SegChk(2,(rg[4]-n)&65535,n,1);
}

// SS and SP kept while a new stack is tried
int ssv[5];

void SsSave()
{
    ssv[0]=sr[2];
    ssv[1]=sb[2];
    ssv[2]=slim[2];
    ssv[3]=sacc[2];
    ssv[4]=rg[4];
}

void SsRestore()
{
    SegSet(2,ssv[0],ssv[1],ssv[2],ssv[3]);
    rg[4]=ssv[4];
}

// a JMP or CALL straight to a code segment (selector v, access byte acc):
// conforming, DPL <= CPL; else RPL <= CPL and DPL == CPL. 1: it faulted
int CodeDirect(int v, int acc)
{
    int x=v&0xFFFC;
    int dpl=(acc>>5)&3;
    if((acc&4)!=0)
    {
        if(dpl>cpl)return Fault(13,x);
    }
    else if(((v&3)>cpl)||(dpl!=cpl))return Fault(13,x);
    if((acc&128)==0)return Fault(11,x);
    return 0;
}

// a gate's code segment (selector v): its descriptor, or -1 (faulted);
// it may not be less privileged than CPL
int GateCode(int v)
{
    int x=v&0xFFFC;
    if(x==0)
    {
        Fault(13,0);
        return -1;
    }
    int d=DescAddr(v);
    if(d<0)
    {
        Fault(13,x);
        return -1;
    }
    int acc=RD((d+5)&AMASK);
    if(((acc&0x18)!=0x18)||(((acc>>5)&3)>cpl))
    {
        Fault(13,x);
        return -1;
    }
    if((acc&128)==0)
    {
        Fault(11,x);
        return -1;
    }
    return d;
}

// the stack segment v for level r: its descriptor, or -1 (faulted: e for
// a wrong one, 13 from a RET, 10 (#TS) from a TSS; #SS if not present)
int StackSeg(int v, int r, int e)
{
    int x=v&0xFFFC;
    if(x==0)
    {
        Fault(e,0);
        return -1;
    }
    int d=DescAddr(v);
    if(d<0)
    {
        Fault(e,x);
        return -1;
    }
    int acc=RD((d+5)&AMASK);
    if(((v&3)!=r)||(((acc>>5)&3)!=r)||((acc&0x1A)!=0x12))
    {
        Fault(e,x);
        return -1;
    }
    if((acc&128)==0)
    {
        Fault(12,x);
        return -1;
    }
    return d;
}

int LoadLdt(int v, int e);
void TaskSwitch(int v, int kind);

// JMP far: a code segment, a call gate (no change of level), a task gate
// or a TSS
void PmJmp(int v, int off)
{
    int x=v&0xFFFC;
    if(x==0)
    {
        Fault(13,0);
        return;
    }
    int d=DescAddr(v);
    if(d<0)
    {
        Fault(13,x);
        return;
    }
    int acc=RD((d+5)&AMASK);
    int dpl=(acc>>5)&3;
    if((acc&0x18)==0x18)
    {
        if(CodeDirect(v,acc)!=0)return;
        if(off>PW(d))
        {
            Fault(13,0);
            return;
        }
        SegLoad(1,x|cpl,d);
        ip=off;
        cT+=20;
        return;
    }
    int t=acc&31;
    if((t!=1)&&(t!=4)&&(t!=5))
    {
        Fault(13,x);
        return;
    }
    if((dpl<cpl)||(dpl<(v&3)))
    {
        Fault(13,x);
        return;
    }
    if((acc&128)==0)
    {
        Fault(11,x);
        return;
    }
    if(t==4)
    {
        int gv=PW(d+2);
        int go=PW(d);
        int gd=GateCode(gv);
        if(gd<0)return;
        int ga=RD((gd+5)&AMASK);
        if((ga&4)==0)
        {
            if(((ga>>5)&3)!=cpl)
            {
                Fault(13,gv&0xFFFC);
                return;
            }
        }
        if(go>PW(gd))
        {
            Fault(13,0);
            return;
        }
        SegLoad(1,(gv&0xFFFC)|cpl,gd);
        ip=go;
        cT+=40;
        return;
    }
    if(t==5)v=PW(d+2);
    TaskSwitch(v,0);
}

// CALL far: as JMP, and a call gate to a more privileged level switches
// to that level's stack (from the TSS), copying the gate's parameters
void PmCall(int v, int off)
{
    int x=v&0xFFFC;
    if(x==0)
    {
        Fault(13,0);
        return;
    }
    int d=DescAddr(v);
    if(d<0)
    {
        Fault(13,x);
        return;
    }
    int acc=RD((d+5)&AMASK);
    int dpl=(acc>>5)&3;
    if((acc&0x18)==0x18)
    {
        if(CodeDirect(v,acc)!=0)return;
        if(off>PW(d))
        {
            Fault(13,0);
            return;
        }
        if(StkRoom(4)!=0)return;
        SPush(sr[1]);
        SPush(ip);
        SegLoad(1,x|cpl,d);
        ip=off;
        cT+=20;
        return;
    }
    int t=acc&31;
    if((t!=1)&&(t!=4)&&(t!=5))
    {
        Fault(13,x);
        return;
    }
    if((dpl<cpl)||(dpl<(v&3)))
    {
        Fault(13,x);
        return;
    }
    if((acc&128)==0)
    {
        Fault(11,x);
        return;
    }
    if(t!=4)
    {
        if(t==5)v=PW(d+2);
        TaskSwitch(v,1);
        return;
    }
    int gv=PW(d+2);
    int go=PW(d);
    int n=RD((d+4)&AMASK)&31;
    int gd=GateCode(gv);
    if(gd<0)return;
    int ga=RD((gd+5)&AMASK);
    int gdpl=(ga>>5)&3;
    if(go>PW(gd))
    {
        Fault(13,0);
        return;
    }
    if(((ga&4)==0)&&(gdpl<cpl))
    {
        // to an inner level
        int nsp=PW(trB+2+gdpl*4);
        int nss=PW(trB+4+gdpl*4);
        int d2=StackSeg(nss,gdpl,10);
        if(d2<0)return;
        if(SegChk(2,rg[4],2*n,0)!=0)return;
        int prm[32];
        for(int i=0;i<n;i++)prm[i]=SPeek(2*i);
        int osp=rg[4];
        int oss=sr[2];
        SsSave();
        SegLoad(2,nss,d2);
        rg[4]=nsp;
        if(StkRoom(8+2*n)!=0)
        {
            SsRestore();
            faultE=nss&0xFFFC;
            return;
        }
        cpl=gdpl;
        SPush(oss);
        SPush(osp);
        for(int i=n-1;i>=0;i--)SPush(prm[i]);
        cT+=100;
    }
    else if(StkRoom(4)!=0)return;
    SPush(sr[1]);
    SPush(ip);
    SegLoad(1,(gv&0xFFFC)|cpl,gd);
    ip=go;
    cT+=60;
}

// the code segment a RET or IRET goes back to (selector v): its descriptor,
// or -1 (faulted)
int RetCode(int v)
{
    int x=v&0xFFFC;
    if(x==0)
    {
        Fault(13,0);
        return -1;
    }
    int d=DescAddr(v);
    if(d<0)
    {
        Fault(13,x);
        return -1;
    }
    int acc=RD((d+5)&AMASK);
    int r=v&3;
    int dpl=(acc>>5)&3;
    if(((acc&0x18)!=0x18)||(r<cpl))
    {
        Fault(13,x);
        return -1;
    }
    if((acc&4)!=0)
    {
        if(dpl>r)
        {
            Fault(13,x);
            return -1;
        }
    }
    else if(dpl!=r)
    {
        Fault(13,x);
        return -1;
    }
    if((acc&128)==0)
    {
        Fault(11,x);
        return -1;
    }
    return d;
}

// back at an outer level: DS and ES that it may not use become null
void DropSegs()
{
    for(int s=0;s<4;s=s+3)
    {
        int a=sacc[s];
        if((sr[s]&0xFFFC)!=0)
        {
            if(((a&0x0C)!=0x0C)&&(((a>>5)&3)<cpl))SegSet(s,0,0,0,0);
        }
    }
}

// RETF n
void PmRet(int n)
{
    if(SegChk(2,rg[4],4,0)!=0)return;
    int nip=SPeek(0);
    int ncs=SPeek(2);
    int d=RetCode(ncs);
    if(d<0)return;
    int r=ncs&3;
    if(r==cpl)
    {
        SegLoad(1,ncs,d);
        ip=nip;
        rg[4]=(rg[4]+4+n)&65535;
        return;
    }
    // to an outer level: its SS:SP were pushed too
    if(SegChk(2,(rg[4]+4+n)&65535,4,0)!=0)return;
    int nsp=SPeek(4+n);
    int nss=SPeek(6+n);
    int d2=StackSeg(nss,r,13);
    if(d2<0)return;
    cpl=r;
    SegLoad(1,ncs,d);
    ip=nip;
    SegLoad(2,nss,d2);
    rg[4]=(nsp+n)&65535;
    DropSegs();
    cT+=60;
}

// IRET: back from a nested task (NT), or as RETF with the flags (which the
// old level may change as POPF)
void PmIret()
{
    if((fl&NTF)!=0)
    {
        TaskSwitch(PW(trB),2);
        return;
    }
    if(SegChk(2,rg[4],6,0)!=0)return;
    int nip=SPeek(0);
    int ncs=SPeek(2);
    int nfl=SPeek(4);
    int d=RetCode(ncs);
    if(d<0)return;
    int r=ncs&3;
    int d2=-1;
    int nsp=0;
    int nss=0;
    if(r>cpl)
    {
        if(SegChk(2,(rg[4]+6)&65535,4,0)!=0)return;
        nsp=SPeek(6);
        nss=SPeek(8);
        d2=StackSeg(nss,r,13);
        if(d2<0)return;
    }
    SetFlags(nfl);
    SegLoad(1,ncs,d);
    ip=nip;
    if(r>cpl)
    {
        cpl=r;
        SegLoad(2,nss,d2);
        rg[4]=nsp;
        DropSegs();
        cT+=60;
    }
    else rg[4]=(rg[4]+6)&65535;
}

// interrupt or exception n through the IDT (kind 0: an exception or a
// device's, 1: INT n, INT 3, INTO, which the gate's DPL may refuse), with
// error code e (or -1)
void PmInt(int n, int e, int kind)
{
    int ext=0;
    if(kind==0)ext=1;
    int gi=n*8;
    if(gi+7>dtr[3])
    {
        Fault(13,gi+2+ext);
        return;
    }
    int g=(idtBase+gi)&AMASK;
    int acc=RD((g+5)&AMASK);
    int t=acc&31;
    if((t!=5)&&(t!=6)&&(t!=7))
    {
        Fault(13,gi+2+ext);
        return;
    }
    if(kind==1)
    {
        if(((acc>>5)&3)<cpl)
        {
            Fault(13,gi+2);
            return;
        }
    }
    if((acc&128)==0)
    {
        Fault(11,gi+2+ext);
        return;
    }
    halted=0;
    if(t==5)
    {
        TaskSwitch(PW(g+2),1);
        if(faultN>=0)return;
        if(e>=0)
        {
            if(StkRoom(2)==0)SPush(e);
        }
        return;
    }
    int v=PW(g+2);
    int off=PW(g);
    int x=v&0xFFFC;
    if(x==0)
    {
        Fault(13,ext);
        return;
    }
    int d=DescAddr(v);
    if(d<0)
    {
        Fault(13,x+ext);
        return;
    }
    int ca=RD((d+5)&AMASK);
    int dpl=(ca>>5)&3;
    if(((ca&0x18)!=0x18)||(dpl>cpl))
    {
        Fault(13,x+ext);
        return;
    }
    if((ca&128)==0)
    {
        Fault(11,x+ext);
        return;
    }
    int need=6;
    if(e>=0)need=8;
    int of=fl;
    if(((ca&4)==0)&&(dpl<cpl))
    {
        // to an inner level: its stack from the TSS
        int nsp=PW(trB+2+dpl*4);
        int nss=PW(trB+4+dpl*4);
        int d2=StackSeg(nss,dpl,10);
        if(d2<0)return;
        int osp=rg[4];
        int oss=sr[2];
        SsSave();
        SegLoad(2,nss,d2);
        rg[4]=nsp;
        if(StkRoom(need+4)!=0)
        {
            SsRestore();
            faultE=nss&0xFFFC;
            return;
        }
        cpl=dpl;
        SPush(oss);
        SPush(osp);
        cT+=40;
    }
    else if(StkRoom(need)!=0)return;
    SPush(of);
    SPush(sr[1]);
    SPush(ip);
    if(e>=0)SPush(e);
    SegLoad(1,x|cpl,d);
    ip=off;
    fl=fl&~(TFL|NTF);
    if(t==6)fl=fl&~IFL;
    cT+=60;
}

// the exceptions that make a double fault when one comes while another starts
int Contrib(int k)
{
    return (k==0)|((k>=10)&(k<=13));
}

// exception k (the run loop's; faultE its error code): in protected mode a
// fault while it starts is the next, or a double fault (8); a fault in
// that shuts the CPU down (the machine resets it)
void Exception(int k)
{
    if(pe==0)
    {
        faultE=-1;
        Interrupt(k);
        return;
    }
    int e=faultE;
    for(int i=0;i<4;i++)
    {
        faultN=-1;
        faultE=-1;
        if(e<0)
        {
            if((k==8)||((k>=10)&&(k<=13)))e=0;
        }
        PmInt(k,e,0);
        if(faultN<0)return;
        if(k==8)break;
        int k2=faultN;
        e=faultE;
        if((Contrib(k)&Contrib(k2))!=0)
        {
            k2=8;
            e=0;
        }
        k=k2;
    }
    faultN=-1;
    faultE=-1;
    CpuShutdown();
}

// a device's interrupt, or the trap flag's: a fault starting it is taken
// at once (IP is not the instruction's)
void IntExt(int n)
{
    if(pe==0)
    {
        Interrupt(n);
        return;
    }
    PmInt(n,-1,0);
    if(faultN>=0)
    {
        int k=faultN;
        faultN=-1;
        Exception(k);
    }
}

// LLDT (e 13) or a task switch (e 10): LDTR from selector v, 1: it faulted
int LoadLdt(int v, int e)
{
    int x=v&0xFFFC;
    if(x==0)
    {
        ldtS=v;
        ldtB=0;
        ldtL=0;
        return 0;
    }
    if((v&4)!=0)return Fault(e,x);
    int d=DescAddr(v);
    if(d<0)return Fault(e,x);
    int acc=RD((d+5)&AMASK);
    if((acc&31)!=2)return Fault(e,x);
    if((acc&128)==0)return Fault(11,x);
    ldtS=v;
    ldtB=DescBase(d);
    ldtL=PW(d);
    return 0;
}

// a fault loading the new task's segments: taken at once, in the new task
void TsFault()
{
    if(faultN==13)faultN=10;
    int k=faultN;
    faultN=-1;
    Exception(k);
}

// a task switch to TSS v (kind 0 JMP, 1 CALL or an interrupt: nested, 2
// IRET: back to the task it was nested in). A 286 TSS: back link, SP and SS
// for levels 0-2, IP, flags, AX CX DX BX SP BP SI DI, ES CS SS DS, LDT.
void TaskSwitch(int v, int kind)
{
    int x=v&0xFFFC;
    int e=13;
    if(kind==2)e=10;
    if((x==0)||((v&4)!=0))
    {
        Fault(e,x);
        return;
    }
    int d=DescAddr(v);
    if(d<0)
    {
        Fault(e,x);
        return;
    }
    int acc=RD((d+5)&AMASK);
    int t=acc&31;
    if(kind==2)
    {
        if(t!=3)
        {
            Fault(10,x);
            return;
        }
    }
    else if(t!=1)
    {
        Fault(13,x);
        return;
    }
    if((acc&128)==0)
    {
        Fault(11,x);
        return;
    }
    int lim=PW(d);
    if(lim<43)
    {
        Fault(10,x);
        return;
    }
    int nb=DescBase(d);
    // the state into the old TSS
    int f=fl;
    if(kind==2)f=f&~NTF;
    PWW(trB+14,ip);
    PWW(trB+16,f);
    for(int i=0;i<8;i++)PWW(trB+18+i*2,rg[i]);
    for(int i=0;i<4;i++)PWW(trB+34+i*2,sr[i]);
    if(kind!=1)
    {
        int od=DescAddr(trS);
        if(od>=0)
        {
            int oa=RD((od+5)&AMASK)&~2;
            WR((od+5)&AMASK,oa)
        }
    }
    if(kind==1)PWW(nb,trS);
    if(kind!=2)
    {
        WR((d+5)&AMASK,acc|2)
    }
    trS=v;
    trB=nb;
    trL=lim;
    msw=msw|8;
    cT+=500;
    // the new task's state
    ip=PW(nb+14);
    f=PW(nb+16);
    if(kind==1)f=f|NTF;
    fl=(f&0x7FD5)|2;
    for(int i=0;i<8;i++)rg[i]=PW(nb+18+i*2);
    int nes=PW(nb+34);
    int ncs=PW(nb+36);
    int nss=PW(nb+38);
    int nds=PW(nb+40);
    // until they load, the segments are null
    SegSet(0,nes,0,0,0);
    SegSet(1,ncs,0,0,0);
    SegSet(2,nss,0,0,0);
    SegSet(3,nds,0,0,0);
    cpl=ncs&3;
    if(LoadLdt(PW(nb+42),10)!=0)
    {
        TsFault();
        return;
    }
    // CS: code, of its RPL (or conforming, more privileged)
    int cd=DescAddr(ncs);
    if(((ncs&0xFFFC)==0)||(cd<0))
    {
        Fault(10,ncs&0xFFFC);
        TsFault();
        return;
    }
    int ca=RD((cd+5)&AMASK);
    int cdpl=(ca>>5)&3;
    int bad=0;
    if((ca&0x18)!=0x18)bad=1;
    if((ca&4)!=0)
    {
        if(cdpl>cpl)bad=1;
    }
    else if(cdpl!=cpl)bad=1;
    if(bad!=0)
    {
        Fault(10,ncs&0xFFFC);
        TsFault();
        return;
    }
    if((ca&128)==0)
    {
        Fault(11,ncs&0xFFFC);
        TsFault();
        return;
    }
    SegLoad(1,ncs,cd);
    int sd=StackSeg(nss,cpl,10);
    if(sd<0)
    {
        TsFault();
        return;
    }
    SegLoad(2,nss,sd);
    if(LoadSeg(3,nds)!=0)
    {
        TsFault();
        return;
    }
    if(LoadSeg(0,nes)!=0)
    {
        TsFault();
        return;
    }
}

// LTR: TR from selector v (an available TSS in the GDT, then busy)
void Ltr(int v)
{
    int x=v&0xFFFC;
    if(x==0)
    {
        Fault(13,0);
        return;
    }
    if((v&4)!=0)
    {
        Fault(13,x);
        return;
    }
    int d=DescAddr(v);
    if(d<0)
    {
        Fault(13,x);
        return;
    }
    int acc=RD((d+5)&AMASK);
    if((acc&31)!=1)
    {
        Fault(13,x);
        return;
    }
    if((acc&128)==0)
    {
        Fault(11,x);
        return;
    }
    WR((d+5)&AMASK,acc|2)
    trS=v;
    trB=DescBase(d);
    trL=PW(d);
}

// 0Fh 00h: SLDT STR LLDT LTR VERR VERW
void Op0F00(int m)
{
    int k=(m>>3)&7;
    int v=0;
    if(k<2)
    {
        if(k==0)v=ldtS; else v=trS;
        if(m>=192)rg[m&7]=v;
        else
        {
            DecodeEA(m);
            WW(eaSeg,eaOff,v)
        }
        cT+=6;
        return;
    }
    if(k>5)
    {
        faultN=6;
        return;
    }
    if(m>=192)v=rg[m&7];
    else
    {
        DecodeEA(m);
        LW(v,eaSeg,eaOff)
    }
    if(k==2)
    {
        CPL0CHK
        LoadLdt(v,13);
        cT+=50;
        return;
    }
    if(k==3)
    {
        CPL0CHK
        Ltr(v);
        cT+=50;
        return;
    }
    // VERR, VERW: ZF if the segment could be read (written) at this level
    fl=fl&~ZF;
    cT+=40;
    int x=v&0xFFFC;
    if(x==0)return;
    int d=DescAddr(v);
    if(d<0)return;
    int acc=RD((d+5)&AMASK);
    if((acc&0x10)==0)return;
    int dpl=(acc>>5)&3;
    if(k==4)
    {
        if((acc&0x0A)==0x08)return;
        if((acc&0x0C)!=0x0C)
        {
            if((dpl<cpl)||(dpl<(v&3)))return;
        }
    }
    else
    {
        if((acc&0x0A)!=0x02)return;
        if((dpl<cpl)||(dpl<(v&3)))return;
    }
    fl=fl|ZF;
}

// LAR (b 2), LSL (b 3): the access byte (into the high byte) or the
// limit of the descriptor, and ZF, if it is visible at this level
void LarLsl(int b, int m)
{
    int v=0;
    if(m>=192)v=rg[m&7];
    else
    {
        DecodeEA(m);
        LW(v,eaSeg,eaOff)
    }
    fl=fl&~ZF;
    cT+=45;
    int x=v&0xFFFC;
    if(x==0)return;
    int d=DescAddr(v);
    if(d<0)return;
    int acc=RD((d+5)&AMASK);
    int dpl=(acc>>5)&3;
    if((acc&0x10)==0)
    {
        int t=acc&15;
        if((t<1)||(t>5))return;
        if((b==3)&&(t>3))return;
        if((dpl<cpl)||(dpl<(v&3)))return;
    }
    else if((acc&0x1C)!=0x1C)
    {
        if((dpl<cpl)||(dpl<(v&3)))return;
    }
    if(b==2)rg[(m>>3)&7]=acc<<8;
    else rg[(m>>3)&7]=PW(d);
    fl=fl|ZF;
}

// ARPL r/m16,r16: the RPL of r/m raised to the register's, ZF if it was
void Arpl(int m)
{
    int v=0;
    if(m>=192)v=rg[m&7];
    else
    {
        DecodeEA(m);
        LW(v,eaSeg,eaOff)
    }
    int r=rg[(m>>3)&7]&3;
    if((v&3)<r)
    {
        v=(v&0xFFFC)|r;
        if(m>=192)rg[m&7]=v;
        else
        {
            WW(eaSeg,eaOff,v)
        }
        fl=fl|ZF;
    }
    else fl=fl&~ZF;
}

// a descriptor cache from LOADALL's table: base (3 bytes), access, limit
void LaCache(int s, int a, int v)
{
    SegSet(s,v,PW(a)|(RD(a+2)<<16),PW(a+4),RD(a+3));
}

// 0Fh 05h LOADALL: every register and descriptor cache from 800h
void Loadall()
{
    msw=0xFFF0|(msw&1)|(PW(0x806)&15);
    pe=msw&1;
    trS=PW(0x816);
    fl=(PW(0x818)&0x7FD5)|2;
    if(pe==0)fl=fl&0x0FFF;
    ip=PW(0x81A);
    ldtS=PW(0x81C);
    rg[7]=PW(0x826);
    rg[6]=PW(0x828);
    rg[5]=PW(0x82A);
    rg[4]=PW(0x82C);
    rg[3]=PW(0x82E);
    rg[2]=PW(0x830);
    rg[1]=PW(0x832);
    rg[0]=PW(0x834);
    LaCache(0,0x836,PW(0x824));
    LaCache(1,0x83C,PW(0x822));
    LaCache(2,0x842,PW(0x820));
    LaCache(3,0x848,PW(0x81E));
    dtr[1]=PW(0x84E);
    dtr[2]=RD(0x850);
    dtr[0]=PW(0x852);
    ldtB=PW(0x854)|(RD(0x856)<<16);
    ldtL=PW(0x858);
    dtr[4]=PW(0x85A);
    dtr[5]=RD(0x85C);
    dtr[3]=PW(0x85E);
    idtBase=dtr[4]|(dtr[5]<<16);
    trB=PW(0x860)|(RD(0x862)<<16);
    trL=PW(0x864);
    cpl=(sacc[2]>>5)&3;
}
'''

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
            if(pe!=0)
            {
                PmCall(k,v);
                cT+=53;
                return;
            }
            Push(sr[1]);
            Push(ip);
            ip=v;
            SETCS(k)
            cT+=53;
            return;
        case 4:
            ip=v;
            cT+=15;
            return;
        case 5:
            LW(k,eaSeg,eaOff+2)
            if(pe!=0)
            {
                PmJmp(k,v);
                cT+=32;
                return;
            }
            ip=v;
            SETCS(k)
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
    csb=SB(1);
    cpuC0=cT;
    CpuLimit();
    return v;
}

void CpuOut(int port, int v)
{
    CpuSync();
    PortOut(port,v);
    csb=SB(1);
    cpuC0=cT;
    CpuLimit();
}

// a word port: the machine's PortInW, PortOutW (the bytes at port and
// port+1, but where a device has a 16 bit port)
int CpuInW(int port)
{
    CpuSync();
    int v=PortInW(port);
    csb=SB(1);
    cpuC0=cT;
    CpuLimit();
    return v;
}

void CpuOutW(int port, int v)
{
    CpuSync();
    PortOutW(port,v);
    csb=SB(1);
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
w(PM)

w(r'''
// the length of the instruction at IP after its opcode op (for the 286's
// limit of 10 bytes; only needed with 5 prefixes or more)
int InsnLen(int op)
{
    int n=0;
    int m=0;
    int imm=0;
    int rm=0;
    int a=(csb+ip)&AMASK;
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
    IOCHK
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
            a=CpuInW(rg[2]);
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
            CpuOutW(rg[2],a);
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
        CPL0CHK
        msw=msw&~8;
        cT+=2;
        return;
    }
#ifdef PMODE
    if(b==5)
    {
        CPL0CHK
        Loadall();
        cT+=195;
        return;
    }
    if((b==0)||(b==2)||(b==3))
    {
        // the protected mode ones: exception 6 in real mode
        if(pe==0)
        {
            faultN=6;
            return;
        }
        FB(m)
        if(b==0)Op0F00(m); else LarLsl(b,m);
        return;
    }
#endif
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
        CPL0CHK
        if(m>=192)v=rg[m&7];
        else
        {
            DecodeEA(m);
            LW(v,eaSeg,eaOff)
        }
        msw=0xFFF0|(msw&1)|(v&15);
#ifdef PMODE
        pe=msw&1;
#endif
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
        CPL0CHK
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
    csb=SB(1);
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
                        Exception(k);
                    }
                    if((slow&TFL)!=0)
                    {
                        IntExt(1);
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
                        IntExt(IrqAck());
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
assert 'sr[1]=' not in text.replace('sr[1]=0xFFFF', '').replace('sr[1]=(v)', '')
print(text)
