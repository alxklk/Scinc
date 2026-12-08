#!/usr/bin/env python3
"""Generates cpu386.h, the 80386 CPU core of the AT emulator pcat386.cpp,
in Scinc (and plain C++: the same file builds natively with g++).

    python3 gen_386.py > cpu386.h

The 386 whole: real mode, protected mode with 16 and 32 bit segments, gates
and task state segments, paging, virtual 8086 mode, the 32 bit registers,
operand and address sizes (the 66h and 67h prefixes, the code segment's D
bit), ModR/M with SIB, and the 386's new instructions (MOVZX MOVSX SETcc
BT BTS BTR BTC BSF BSR SHLD SHRD IMUL r,r/m, Jcc near, PUSH/POP FS GS, LFS
LGS LSS, MOV to and from CR0 CR2 CR3 DR0-7 TR6 TR7). Not the 486's (BSWAP
XADD CMPXCHG INVLPG CPUID: exception 6) and not the 386's LOADALL.

The design is the 8088/286 core's (gen_8088.py): one big switch over the
opcodes in a loop, with the common paths inline; but here the switch is
over the opcode and the operand size (a case for each), so the 16 and 32
bit forms are each simple code. An exception that comes back to the
instruction (a fault) sets faultN (and faultE, its error code) and the
instruction stops (FAULTEXIT: a break in the run loop's switch, a return in
the functions); the run loop starts the exception with EIP, ESP and EFLAGS
as they were when the instruction began. So an instruction checks (reads,
probes the pages it will write) before it changes anything.

Memory: an access to segment s at offset o checks the offset against the
segment's limit (a fast test against rx[], precomputed per segment and
size, else SegChk: expand-down segments, access rights, the right
exception), adds the base, translates the linear address through the page
tables when CR0.PG is set (tlb[]: a translation per 4K linear page, with
the user and write rights it allows and whether the page is dirty; a miss
walks the tables, sets the accessed and dirty bits, or raises #PF with CR2),
and reads or writes the machine's memory: mem[] directly for RAM, else the
machine's RD/WR/BusRd (video memory, the ROMs).

Registers are rg[0..7] = EAX ECX EDX EBX ESP EBP ESI EDI (rg[8]=0 for the
address decoding), sr[0..5] = ES CS SS DS FS GS with their descriptor
caches sb (base), sl (the limit in bytes), sa (the access byte, and the
D/B and G bits as 0x4000 and 0x8000). ip is EIP, fl is EFLAGS.

Timing: cT counts the 386's clocks, roughly (a typical count per
instruction, not the exact one); cpuMul (in 256ths) turns them into the
machine's time, as on the 286.

The including file must define, before including cpu386.h:
    mem[]        the machine's memory, one int per byte, MEMSIZE of it
    MEMSIZE      its size (the physical address space: 16M on the AT)
    amask        the address lines (MEMSIZE-1, and A20 off clears bit 20)
    RD(a)        read a byte at physical address a (instruction fetches,
                 the stack, the tables)
    BusRd(a)     a data read in A0000-BFFFF (video memory)
    WR(a, v)     write a byte (a block statement)
    RAMLO        the end of the RAM below 1M where reads and writes can use
                 mem[] directly (A0000: the video memory starts there)
    int PortIn(int port);  void PortOut(int port, int v);
    int PortInW(int port);  void PortOutW(int port, int v);
    int irqLine  nonzero while the interrupt controller has a request
    int IrqAck() the vector of the pending request
    void CpuShutdown()   a triple fault
and with FPU defined, void FpuEsc(int o, int m) (the ESC instructions).
"""

import sys

OUT = []


def w(s):
    OUT.append(s)


# ---------------------------------------------------------------- the state, memory, paging

PRE = r'''
int rg[9];          // EAX ECX EDX EBX ESP EBP ESI EDI, and rg[8]=0
int sr[6];          // ES CS SS DS FS GS: the selectors
int sb[6];          // their descriptor caches: base,
int sl[6];          //  limit (in bytes, after G),
int sa[6];          //  access byte | D/B 0x4000 | G 0x8000
int rv[6];          // the fast paths of reads (rv: 1) and writes (wv): an
int wv[6];          //  offset o of a b byte access is inside when
int rx[24];         //  (o^MINI) <= rx[s*4+b-1] (the limit-(b-1), flipped)
int ip=0;           // EIP
int csb=0;          // sb[1]
int fl=2;           // EFLAGS
int cT=0;           // clock cycles
int halted=0;
int ovr=-1;         // segment override (an sr index) or -1
int rep=0;          // the repeat prefix: 0, 0xF2, 0xF3
int lck=0;          // a LOCK prefix
int osz=0;          // this instruction's operand size: 0 16 bit, 1 32 bit
int asz=0;          // and address size
int dsz=0;          // the code segment's (its D bit)
int smask=65535;    // the stack's offsets: 65535 (SP) or -1 (ESP, SS's B bit)
int eaOff=0;        // the last effective address: offset and segment
int eaSeg=0;
int inhibit=0;      // 1: no interrupt after this instruction (MOV/POP SS)
int pzs8[256];      // parity, zero and sign flags of a byte
int pzs16[65536];   // the same of a word
int cpuOp=0;        // the last opcode (the tests)
int cpuIP=0;        // where the last instruction started (its prefixes)
int cpuStep=0;      // 1: CpuRun runs one whole instruction (the tests)
int faultN=-1;      // an exception the instruction raised, or -1
int faultE=-1;      // its error code, or -1
int sp0=0;          // ESP when the instruction started
int fl0=0;          // EFLAGS when it started
int cr0=0x7FFFFFE0;  // CR0 (ET set when there is a coprocessor)
int cr2=0;
int cr3=0;
int dr[8];          // DR0-DR7
int tr6=0;
int tr7=0;
int pg=0;           // paging (CR0.PG and PE)
int pe=0;           // protected mode (CR0.PE)
int v86=0;          // virtual 8086 mode (EFLAGS.VM)
int cpl=0;          // the privilege level
int usr=0;          // accesses are a user's (CPL 3; 0 for the tables)
int gdtB=0;         // GDTR, IDTR
int gdtL=0;
int idtB=0;
int idtL=1023;
int ldtS=0;         // LDTR: selector, base, limit
int ldtB=0;
int ldtL=0;
int trS=0;          // TR: selector, base, limit, type (1 or 9: 286 or 386 TSS)
int trB=0;
int trL=0;
int trT=0;
int cpuMul=256;     // the 386's clocks to the machine's time, in 256ths
int cyAcc=0;        // the fraction of a cycle left over
int cpuC0=0;        // the time the unscaled count started at
int cpuLim=0;       // the end of the time slice, unscaled
int tSlice=0;       // the end of the time slice: a long REP stops there
int fpLa=-1;        // the code page: its linear and physical base (fetches)
int fpPa=0;
int tlb[1048576];   // a linear page's physical page | 1 valid, 2 user may,
                    // 4 writable for the user, 8 dirty
int tlbUsed[4096];  // the entries filled (flushed one by one: a CR3 load)
int tlbN=0;
int cpu387=0;       // the coprocessor (CR0.ET)

#define MINI (-2147483647-1)
// unsigned comparisons of 32 bit values
#define ULT(a,b) (((a)^MINI)<((b)^MINI))
#define ULE(a,b) (((a)^MINI)<=((b)^MINI))
// a logical shift right by n (0..31)
int lsrM[33];
#define LSR(v,n) (((v)>>(n))&lsrM[n])

#define FAULTEXIT return;
#define CHK if(faultN>=0){ FAULTEXIT }

#define CF 1
#define PF 4
#define AF 16
#define ZF 64
#define SF 128
#define TFL 256
#define IFL 512
#define DF 1024
#define OF 2048
#define NTF 0x4000
#define RFL 0x10000
#define VMF 0x20000
#define ARITH 2261      // O S Z A P C

#define GET8(r) ((rg[(r)&3]>>(((r)&4)<<1))&255)
#define SET8(r,v) { int i8_=(r)&3; int s8_=((r)&4)<<1; rg[i8_]=(rg[i8_]&~(255<<s8_))|(((v)&255)<<s8_); }
#define SET16(r,v) { rg[r]=(rg[r]&-65536)|((v)&65535); }
// the flags P Z S of a word, a dword
#define PZS16(r) pzs16[(r)&65535]
#define PZS32(r) ((pzs8[(r)&255]&PF)|(((r)==0)<<6)|(((r)>>24)&SF))

void CpuSync();
void CpuLimit();
int SegChk(int s, int o, int n, int wr);
int WrProbe(int s, int o, int n);
int LoadSeg(int s, int v);
void PmInt(int n, int e, int kind, int nip);
void CpuShutdown();
#ifdef FPU
void FpuEsc(int o, int m);
#endif

// ---------------------------------------------------------------- physical memory

// the RAM mem[] holds directly: below RAMLO, and from 1M up
#define PHRAM(a) (((a)<RAMLO)|((a)>=0x100000))

int PhRd8(int a)
{
    if((a>>17)==5)return BusRd(a);
    return RD(a);
}

void PhWr8(int a, int v)
{
    WR(a,v&255)
}

int PhRd32(int a)
{
    return PhRd8(a&amask)|(PhRd8((a+1)&amask)<<8)|(PhRd8((a+2)&amask)<<16)|(PhRd8((a+3)&amask)<<24);
}

void PhWr32(int a, int v)
{
    PhWr8(a&amask,v);
    PhWr8((a+1)&amask,v>>8);
    PhWr8((a+2)&amask,v>>16);
    PhWr8((a+3)&amask,v>>24);
}

// ---------------------------------------------------------------- paging

void TlbFlush()
{
    if(tlbN>4095)
    {
        for(int i=0;i<1048576;i++)tlb[i]=0;
    }
    else
    {
        for(int i=0;i<tlbN;i++)tlb[tlbUsed[i]]=0;
    }
    tlbN=0;
    fpLa=-1;
}

// a page fault at linear address la (p: a protection fault, else the page
// is not present); returns -1
int PageFault(int la, int wr, int p)
{
    cr2=la;
    faultN=14;
    faultE=p|(wr<<1)|(usr<<2);
    return -1;
}

// walks the page tables for linear address la (wr: a write): the physical
// address, or -1 with #PF set
int PageWalk(int la, int wr)
{
    int pdA=((cr3&-4096)+(LSR(la,22)<<2))&amask;
    int pde=PhRd32(pdA);
    if((pde&1)==0)return PageFault(la,wr,0);
    int ptA=((pde&-4096)+(((la>>12)&1023)<<2))&amask;
    int pte=PhRd32(ptA);
    if((pte&1)==0)return PageFault(la,wr,0);
    int u=(pde&pte&4)>>2;
    int wb=(pde&pte&2)>>1;
    if(usr!=0)
    {
        if(u==0)return PageFault(la,wr,1);
        if((wr!=0)&(wb==0))return PageFault(la,wr,1);
    }
    if((pde&0x20)==0)PhWr32(pdA,pde|0x20);
    int np=pte|0x20;
    if(wr!=0)np=np|0x40;
    if(np!=pte)PhWr32(ptA,np);
    int lp=LSR(la,12);
    if(tlb[lp]==0)
    {
        if(tlbN<4096)tlbUsed[tlbN]=lp;
        tlbN++;
    }
    tlb[lp]=(np&-4096)|1|(u<<1)|(wb<<2)|((np&0x40)>>3);
    return ((np&-4096)|(la&4095))&amask;
}

// linear address la to physical (wr: for a write): -1 and faultN set when
// it faults
int Xlat(int la, int wr)
{
    if(pg==0)return la&amask;
    int e=tlb[LSR(la,12)];
    int req=1|(usr<<1)|(wr<<3)|((wr&usr)<<2);
    if((e&req)==req)return ((e&-4096)|(la&4095))&amask;
    return PageWalk(la,wr);
}

// ---------------------------------------------------------------- linear memory

int LRd8(int la)
{
    int a=Xlat(la,0);
    if(a<0)return 0;
    return PhRd8(a);
}

int LRd16(int la)
{
    if(((la&4095)!=4095)&(pg==0))
    {
        int a=la&amask;
        if(PHRAM(a))return mem[a]|(mem[a+1]<<8);
        return PhRd8(a)|(PhRd8((a+1)&amask)<<8);
    }
    if((la&4095)!=4095)
    {
        int a=Xlat(la,0);
        if(a<0)return 0;
        if(PHRAM(a))return mem[a]|(mem[a+1]<<8);
        return PhRd8(a)|(PhRd8(a+1)<<8);
    }
    int b0=LRd8(la);
    if(faultN>=0)return 0;
    int b1=LRd8(la+1);
    return b0|(b1<<8);
}

int LRd32(int la)
{
    if((la&4095)<=4092)
    {
        int a=la&amask;
        if(pg!=0)
        {
            a=Xlat(la,0);
            if(a<0)return 0;
        }
        if(PHRAM(a))return mem[a]|(mem[a+1]<<8)|(mem[a+2]<<16)|(mem[a+3]<<24);
        return PhRd8(a)|(PhRd8((a+1)&amask)<<8)|(PhRd8((a+2)&amask)<<16)|(PhRd8((a+3)&amask)<<24);
    }
    int lo=LRd16(la);
    if(faultN>=0)return 0;
    int hi=LRd16(la+2);
    return lo|(hi<<16);
}

void LWr8(int la, int v)
{
    int a=Xlat(la,1);
    if(a<0)return;
    PhWr8(a,v);
}

// a write that may cross a page: both pages checked first
int LProbe(int la, int n)
{
    if(pg==0)return 0;
    if(Xlat(la,1)<0)return 1;
    if(Xlat(la+n-1,1)<0)return 1;
    return 0;
}

void LWr16(int la, int v)
{
    if((la&4095)!=4095)
    {
        int a=la&amask;
        if(pg!=0)
        {
            a=Xlat(la,1);
            if(a<0)return;
        }
        if((a<RAMLO-1)|(a>=0x100000))
        {
            mem[a]=v&255;
            mem[a+1]=(v>>8)&255;
            return;
        }
        PhWr8(a,v);
        PhWr8((a+1)&amask,v>>8);
        return;
    }
    if(LProbe(la,2)!=0)return;
    LWr8(la,v);
    LWr8(la+1,v>>8);
}

void LWr32(int la, int v)
{
    if((la&4095)<=4092)
    {
        int a=la&amask;
        if(pg!=0)
        {
            a=Xlat(la,1);
            if(a<0)return;
        }
        if((a<RAMLO-3)|(a>=0x100000))
        {
            mem[a]=v&255;
            mem[a+1]=(v>>8)&255;
            mem[a+2]=(v>>16)&255;
            mem[a+3]=(v>>24)&255;
            return;
        }
        PhWr8(a,v);
        PhWr8((a+1)&amask,v>>8);
        PhWr8((a+2)&amask,v>>16);
        PhWr8((a+3)&amask,v>>24);
        return;
    }
    if(LProbe(la,4)!=0)return;
    LWr8(la,v);
    LWr8(la+1,v>>8);
    LWr8(la+2,v>>16);
    LWr8(la+3,v>>24);
}

// the system's own accesses (descriptor tables, the TSS): supervisor ones
int SRd8(int la)
{
    int u=usr;
    usr=0;
    int v=LRd8(la);
    usr=u;
    return v;
}

int SRd16(int la)
{
    int u=usr;
    usr=0;
    int v=LRd16(la);
    usr=u;
    return v;
}

int SRd32(int la)
{
    int u=usr;
    usr=0;
    int v=LRd32(la);
    usr=u;
    return v;
}

void SWr8(int la, int v)
{
    int u=usr;
    usr=0;
    LWr8(la,v);
    usr=u;
}

void SWr16(int la, int v)
{
    int u=usr;
    usr=0;
    LWr16(la,v);
    usr=u;
}

void SWr32(int la, int v)
{
    int u=usr;
    usr=0;
    LWr32(la,v);
    usr=u;
}

// ---------------------------------------------------------------- segments

// the fast paths of segment s from its cache
void SegFast(int s)
{
    int acc=sa[s];
    int lim=sl[s];
    int r=1;
    int wr=1;
    if((acc&0x90)!=0x90)
    {
        r=0;
        wr=0;
    }
    if((acc&8)!=0)
    {
        wr=0;
        if((acc&2)==0)r=0;
    }
    else
    {
        if((acc&2)==0)wr=0;
        if((acc&4)!=0)
        {
            r=0;
            wr=0;
        }
    }
    if(ULT(lim,3))
    {
        r=0;
        wr=0;
    }
    rv[s]=r;
    wv[s]=wr;
    for(int b=0;b<4;b++)rx[s*4+b]=(lim-b)^MINI;
    if(s==1)
    {
        csb=sb[1];
        dsz=(acc>>14)&1;
        fpLa=-1;
    }
    if(s==2)
    {
        smask=65535;
        if((acc&0x4000)!=0)smask=-1;
    }
}

// segment register s: selector v and its cache
void SegSet(int s, int v, int base, int lim, int acc)
{
    sr[s]=v;
    sb[s]=base;
    sl[s]=lim;
    sa[s]=acc;
    SegFast(s);
}

// a real mode or virtual 8086 mode load: the base only (in V86 mode the
// cache becomes a 64K data segment, of level 3)
void SegReal(int s, int v)
{
    sr[s]=v&65535;
    sb[s]=(v&65535)<<4;
    if(v86!=0)
    {
        sl[s]=65535;
        sa[s]=0xF3;
        if(s==1)sa[s]=0xFB;
        SegFast(s);
        return;
    }
    if(s==1)
    {
        csb=sb[1];
        fpLa=-1;
    }
    else if(rv[s]==0)SegFast(s);
}

#define FASTR(s,o,b) (rv[s]&(((o)^MINI)<=rx[(s)*4+(b)-1]))
#define FASTW(s,o,b) (wv[s]&(((o)^MINI)<=rx[(s)*4+(b)-1]))

// data reads and writes at offset o of segment s: a fault sets faultN
// (and a read returns 0, a write does nothing)
int Rd8(int s, int o)
{
    if(FASTR(s,o,1)==0)
    {
        if(SegChk(s,o,1,0)!=0)return 0;
    }
    return LRd8(sb[s]+o);
}

int Rd16(int s, int o)
{
    if(FASTR(s,o,2)==0)
    {
        if(SegChk(s,o,2,0)!=0)return 0;
    }
    return LRd16(sb[s]+o);
}

int Rd32(int s, int o)
{
    if(FASTR(s,o,4)==0)
    {
        if(SegChk(s,o,4,0)!=0)return 0;
    }
    return LRd32(sb[s]+o);
}

void Wr8(int s, int o, int v)
{
    if(FASTW(s,o,1)==0)
    {
        if(SegChk(s,o,1,1)!=0)return;
    }
    LWr8(sb[s]+o,v);
}

void Wr16(int s, int o, int v)
{
    if(FASTW(s,o,2)==0)
    {
        if(SegChk(s,o,2,1)!=0)return;
    }
    LWr16(sb[s]+o,v);
}

void Wr32(int s, int o, int v)
{
    if(FASTW(s,o,4)==0)
    {
        if(SegChk(s,o,4,1)!=0)return;
    }
    LWr32(sb[s]+o,v);
}

// may n bytes at offset o of segment s be written (segment and pages)?
// 0: yes; else faultN is set
int WrProbe(int s, int o, int n)
{
    if(FASTW(s,o,n)==0)
    {
        if(SegChk(s,o,n,1)!=0)return 1;
    }
    return LProbe(sb[s]+o,n);
}

// an exception n with error code e (returns 1: "it faulted")
int Fault(int n, int e)
{
    faultN=n;
    faultE=e;
    return 1;
}

// may n bytes at offset o of segment s be read (wr 0) or written (wr 1)?
// 1: no, the fault is set (#SS for SS, else #GP); in real mode the limit
// counts too (a word at FFFFh is #GP 13, or #SS 12)
int SegChk(int s, int o, int n, int wr)
{
    int acc=sa[s];
    int e=13;
    if(s==2)e=12;
    int lim=sl[s];
    int last=o+n-1;
    if((pe==0)|(v86!=0))
    {
        if(ULT(last,o)|ULT(lim,last))return Fault(e,0);
        return 0;
    }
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
    if((acc&0x0C)==4)
    {
        // expand-down: above the limit, to FFFFh or FFFFFFFFh (B bit)
        int top=65535;
        if((acc&0x4000)!=0)top=-1;
        if(ULE(o,lim)|ULT(top,last)|ULT(last,o))return Fault(e,0);
    }
    else if(ULT(lim,last)|ULT(last,o))return Fault(e,0);
    return 0;
}

// ---------------------------------------------------------------- instruction fetch

// a byte at CS:EIP, the slow way: the limit, the page (which becomes the
// code page of the fast path)
int FetchSlow()
{
    if(ULT(sl[1],ip))
    {
        Fault(13,0);
        return 0;
    }
    int la=csb+ip;
    int a=Xlat(la,0);
    if(a<0)return 0;
    if(PHRAM(a))
    {
        fpLa=la&-4096;
        fpPa=a&-4096;
        return mem[a];
    }
    return PhRd8(a);
}

// the next byte, word, dword of the instruction into x (the instruction
// stops if the fetch faults)
#define FB(x) { int fa_=csb+ip; if(((fa_&-4096)==fpLa)&ULE(ip,sl[1]))x=mem[fpPa|(fa_&4095)]; else { x=FetchSlow(); if(faultN>=0){ FAULTEXIT } } ip=ip+1; }
#define FW(x) { int fw0_=0; int fw1_=0; FB(fw0_) FB(fw1_) x=fw0_|(fw1_<<8); }
#define FD(x) { int fd0_=0; int fd1_=0; FW(fd0_) FW(fd1_) x=fd0_|(fd1_<<16); }
// a word or dword immediate by the operand size
#define FV(x) { if(osz!=0){ FD(x) } else { FW(x) } }

// ---------------------------------------------------------------- the stack

// pushes and pops: SP or ESP by SS's B bit; v is the value, size 2 or 4
#define PUSH16(x) { int pv_=(x); int po_=(rg[4]-2)&smask; Wr16(2,po_,pv_); if(faultN>=0){ FAULTEXIT } rg[4]=(rg[4]&~smask)|po_; }
#define PUSH32(x) { int pv_=(x); int po_=(rg[4]-4)&smask; Wr32(2,po_,pv_); if(faultN>=0){ FAULTEXIT } rg[4]=(rg[4]&~smask)|po_; }
#define POP16(x) { int po_=rg[4]&smask; int pv_=Rd16(2,po_); if(faultN>=0){ FAULTEXIT } rg[4]=(rg[4]&~smask)|((po_+2)&smask); x=pv_; }
#define POP32(x) { int po_=rg[4]&smask; int pv_=Rd32(2,po_); if(faultN>=0){ FAULTEXIT } rg[4]=(rg[4]&~smask)|((po_+4)&smask); x=pv_; }
// a segment register with a 32 bit operand size: a word, ESP by 4
#define PUSHS32(x) { int pv_=(x); int po_=(rg[4]-4)&smask; Wr16(2,po_,pv_); if(faultN>=0){ FAULTEXIT } rg[4]=(rg[4]&~smask)|po_; }
#define POPS32(x) { int po_=rg[4]&smask; int pv_=Rd16(2,po_); if(faultN>=0){ FAULTEXIT } rg[4]=(rg[4]&~smask)|((po_+4)&smask); x=pv_; }
#define PUSHV(x) { if(osz!=0){ PUSH32(x) } else { PUSH16(x) } }
#define POPV(x) { if(osz!=0){ POP32(x) } else { POP16(x) } }

void Push16(int v)
{
    PUSH16(v)
}

void Push32(int v)
{
    PUSH32(v)
}

// the stack's word or dword i bytes above ESP (no limit check)
int SPeek16(int i)
{
    return Rd16(2,(rg[4]+i)&smask);
}

int SPeek32(int i)
{
    return Rd32(2,(rg[4]+i)&smask);
}
'''

w(PRE)


# ---------------------------------------------------------------- addressing, helpers

HELP = r"""
// the 16 bit ModR/M forms (r/m 0-7): base registers (rg[8] is 0)
int eaRa[8]={3,3,5,5,6,7,5,3};
int eaRb[8]={6,7,6,7,8,8,8,8};

// the memory operand of ModR/M byte m (mod != 3) into eaOff and eaSeg,
// by the address size (16: the 8086's forms; 32: a base, a scaled index
// from the SIB byte, a displacement); a fetch may fault
void EA(int m)
{
    int md=m>>6;
    int r=m&7;
    int d=0;
    int seg=3;
    if(asz==0)
    {
        int off=rg[eaRa[r]]+rg[eaRb[r]];
        if((r==2)|(r==3))seg=2;
        if(md==0)
        {
            if(r==6)
            {
                FW(off)
                seg=3;
            }
        }
        else if(md==1)
        {
            FB(d)
            off=off+((d^128)-128);
            if(r==6)seg=2;
        }
        else
        {
            FW(d)
            off=off+d;
            if(r==6)seg=2;
        }
        eaOff=off&65535;
        if(ovr>=0)seg=ovr;
        eaSeg=seg;
        cT+=1;
        return;
    }
    int off=0;
    if(r==4)
    {
        int sib=0;
        FB(sib)
        int ss=sib>>6;
        int ix=(sib>>3)&7;
        int bs=sib&7;
        if((bs==5)&(md==0))
        {
            FD(off)
        }
        else
        {
            off=rg[bs];
            if((bs==4)|(bs==5))seg=2;
        }
        // no index (100): the 386 scales the base instead
        if(ix!=4)off=off+(rg[ix]<<ss);
        else off=off<<ss;
        cT+=1;
    }
    else if((r==5)&(md==0))
    {
        FD(off)
    }
    else
    {
        off=rg[r];
        if(r==5)seg=2;
    }
    if(md==1)
    {
        FB(d)
        off=off+((d^128)-128);
    }
    else if(md==2)
    {
        FD(d)
        off=off+d;
    }
    eaOff=off;
    if(ovr>=0)seg=ovr;
    eaSeg=seg;
    cT+=1;
}

#define DecodeEA(m) { EA(m); if(faultN>=0){ FAULTEXIT } }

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
    lsrM[0]=-1;
    for(int i=1;i<33;i++)lsrM[i]=2147483647>>(i-1);
    rg[8]=0;
    for(int i=0;i<1048576;i++)tlb[i]=0;
    tlbN=0;
}

void CpuReset()
{
    for(int i=0;i<9;i++)rg[i]=0;
    rg[2]=0x0308;       // DX: a 386, stepping D
    pe=0;
    v86=0;
    pg=0;
    cpl=0;
    usr=0;
    cr0=0x7FFFFFE0;
    if(cpu387!=0)cr0=cr0|0x10;
    cr2=0;
    cr3=0;
    for(int i=0;i<8;i++)dr[i]=0;
    dr[6]=0xFFFF0FF0;
    dr[7]=0x400;
    for(int i=0;i<6;i++)SegSet(i,0,0,65535,0x93);
    // CS's base: F0000 (a real 386's FFFF0000 is the AT's BIOS ROM too, but
    // this machine's address lines stop at 16M)
    SegSet(1,0xF000,0xF0000,65535,0x9B);
    ip=0xFFF0;
    fl=2;
    gdtB=0;
    gdtL=65535;
    idtB=0;
    idtL=1023;
    ldtS=0;
    ldtB=0;
    ldtL=65535;
    trS=0;
    trB=0;
    trL=65535;
    trT=9;
    faultN=-1;
    faultE=-1;
    halted=0;
    ovr=-1;
    rep=0;
    lck=0;
    inhibit=0;
    TlbFlush();
}

// EFLAGS from v (POPF, IRET): what may change at this level
void SetFlags(int v, int sz)
{
    int m=0x4DD5;
    if(sz!=0)m=m|0x40000000;
    if(pe==0)m=m|0x3200;
    else
    {
        if(cpl==0)m=m|0x3000;
        if(cpl<=((fl>>12)&3))m=m|IFL;
    }
    m=m&0x7FD5;
    if(v86!=0)m=m&~0x3000;
    fl=(fl&~m)|(v&m)|2;
}

// real mode interrupt n: the IVT at idtB; nip the return address
void RealInt(int n, int nip)
{
    int a=idtB+n*4;
    if(ULT(idtL,n*4+3))
    {
        CpuShutdown();
        return;
    }
    int no=SRd16(a);
    int ncs=SRd16(a+2);
    if(faultN>=0)return;
    int o=(rg[4]-6)&smask;
    if(WrProbe(2,o,6)!=0)return;
    Wr16(2,(o+4)&smask,fl);
    Wr16(2,(o+2)&smask,sr[1]);
    Wr16(2,o,nip);
    rg[4]=(rg[4]&~smask)|o;
    fl=fl&~(IFL|TFL|RFL);
    SegReal(1,ncs);
    ip=no;
    halted=0;
    cT+=37;
}

// an interrupt or exception n (kind 0: an exception or a device's, 1: INT
// n, INT 3, INTO, which the gate's DPL may refuse), error code e or -1;
// nip: the return address
void Interrupt(int n, int e, int kind, int nip)
{
    if(pe==0)RealInt(n,nip);
    else PmInt(n,e,kind,nip);
}

// ALU operation k (ADD OR ADC SBB AND SUB XOR CMP) of width nb (8 16 32):
// the result, and the flags
int Alu(int k, int nb, int a, int b)
{
    int t=0;
    int c=fl&CF;
    int msk=255;
    if(nb==16)msk=65535;
    if(nb==32)msk=-1;
    int top=1<<(nb-1);
    int f=0;
    if((k==0)|(k==2))
    {
        if(k==0)c=0;
        t=a+b+c;
        if(nb==32)f=ULT(t,a)|((t==a)&c);
        else f=(t>>nb)&1;
        f=f|((a^b^t)&AF);
        if((((a^t)&(b^t))&top)!=0)f=f|OF;
    }
    else if((k==3)|(k==5)|(k==7))
    {
        if(k!=3)c=0;
        t=a-b-c;
        if(nb==32)f=ULT(a,b)|((a==b)&c);
        else f=(t>>nb)&1;
        f=f|((a^b^t)&AF);
        if((((a^b)&(a^t))&top)!=0)f=f|OF;
    }
    else if(k==1)t=a|b;
    else if(k==4)t=a&b;
    else t=a^b;
    t=t&msk;
    if(nb==8)f=f|pzs8[t];
    else if(nb==16)f=f|pzs16[t];
    else f=f|PZS32(t);
    fl=(fl&~ARITH)|f;
    if(k==7)return a;
    return t;
}

// INC (d 1) and DEC (d -1): CF stays
int IncDec(int nb, int a, int d)
{
    int msk=255;
    if(nb==16)msk=65535;
    if(nb==32)msk=-1;
    int top=1<<(nb-1);
    int t=(a+d)&msk;
    int f=(a^t)&AF;
    if(d>0)
    {
        if(t==top)f=f|OF;
    }
    else if(t==((top-1)&msk))f=f|OF;
    if(nb==8)f=f|pzs8[t];
    else if(nb==16)f=f|pzs16[t];
    else f=f|PZS32(t);
    fl=(fl&~(ARITH-CF))|f;
    return t;
}

// shift or rotate k (ROL ROR RCL RCR SHL SHR SETMO SAR) of width nb by n
// (already taken mod 32), one bit at a time
int Shift(int k, int nb, int v, int n)
{
    if(n==0)return v;
    int msk=255;
    if(nb==16)msk=65535;
    if(nb==32)msk=-1;
    int top=1<<(nb-1);
    v=v&msk;
    int c=fl&CF;
    int o=0;
    int a=0;
    int cnt=n;
    if((k==0)|(k==1))
    {
        cnt=n&(nb-1);
        if(cnt==0)
        {
            // a whole turn: CF and OF from the value as it is
            if(k==0)
            {
                c=v&1;
                o=((v&top)!=0)^c;
            }
            else
            {
                c=((v&top)!=0);
                o=(((v<<1)^v)&top)!=0;
            }
            fl=(fl&~(CF|OF))|c|(o<<11);
            return v;
        }
    }
    if((k==2)|(k==3))
    {
        if(nb==8)cnt=n%9;
        if(nb==16)cnt=n%17;
    }
    if(k==6)k=4;    // /6 is SHL again
    int f=fl;
    int v0=v;
    for(int i=0;i<cnt;i++)
    {
        int old=v;
        switch(k)
        {
            case 0:
                c=((v&top)!=0);
                v=((v<<1)|c)&msk;
                break;
            case 1:
                c=v&1;
                v=LSR(v,1)&msk;
                if(c!=0)v=v|top;
                break;
            case 2:
                a=((v&top)!=0);
                v=((v<<1)|c)&msk;
                c=a;
                break;
            case 3:
                a=v&1;
                v=LSR(v,1)&msk;
                if(c!=0)v=v|top;
                c=a;
                break;
            case 4:
                c=((v&top)!=0);
                v=(v<<1)&msk;
                break;
            case 5:
                c=v&1;
                v=LSR(v,1)&msk;
                break;
            case 7:
                c=v&1;
                v=(LSR(v,1)|(v&top))&msk;
                break;
        }
        o=((old^v)&top)!=0;
    }
    if((k==0)|(k==2)|(k==4))o=((v&top)!=0)^c;
    if((k==1)|(k==3))o=(((v<<1)^v)&top)!=0;
    if((nb==8)&((k==4)|(k==5))&(n>8))
    {
        // a byte shifted by more than 8: CF as by 8 when the count is a
        // multiple of 8 (16 or 24), else 0
        c=0;
        if((n&7)==0)
        {
            if(k==4)c=v0&1;
            else c=(v0>>7)&1;
        }
        if(k==4)o=c;
    }
    if(k==5)
    {
        if(cnt==1)o=((v<<1)&top)!=0;
    }
    if(k==7)o=0;
    f=f&~(CF|OF);
    f=f|c|(o<<11);
    if(k>=4)
    {
        f=f&~(SF|ZF|PF|AF);
        if(nb==8)f=f|pzs8[v];
        else if(nb==16)f=f|pzs16[v];
        else f=f|PZS32(v);
    }
    fl=f;
    return v;
}

// the 64 bit product of two 32 bit values, unsigned: mulLo, mulHi
int mulLo=0;
int mulHi=0;

void Mul32(int a, int b)
{
    int al=a&65535;
    int ah=(a>>16)&65535;
    int bl=b&65535;
    int bh=(b>>16)&65535;
    int p0=al*bl;
    int m1=ah*bl;
    int m2=al*bh;
    int mid=((p0>>16)&65535)+(m1&65535)+(m2&65535);
    mulLo=(p0&65535)|(mid<<16);
    mulHi=ah*bh+((m1>>16)&65535)+((m2>>16)&65535)+((mid>>16)&65535);
}

// signed: the unsigned product corrected
void Imul32(int a, int b)
{
    Mul32(a,b);
    if(a<0)mulHi=mulHi-b;
    if(b<0)mulHi=mulHi-a;
}

// the 64 by 32 bit unsigned division hi:lo / d: divQ, divR; 1 if the
// quotient does not fit
int divQ=0;
int divR=0;

int Div64(int hi, int lo, int d)
{
    if(ULE(d,hi))return 1;
    int r=hi;
    int q=0;
    for(int i=0;i<32;i++)
    {
        int top=r<0;
        r=(r<<1)|LSR(lo,31);
        lo=lo<<1;
        q=q<<1;
        if((top!=0)|ULE(d,r))
        {
            r=r-d;
            q=q|1;
        }
    }
    divQ=q;
    divR=r;
    return 0;
}

// MUL IMUL DIV IDIV (k 4-7) of width nb with operand v: 1 if a divide
// error (#DE: nothing changed)
int MulDiv(int k, int nb, int v)
{
    int a=0;
    int b=0;
    int r=0;
    int q=0;
    if(nb==8)
    {
        a=rg[0]&255;
        if(k==4)
        {
            r=a*v;
            SET16(0,r)
            fl=fl&~(CF|OF|ZF|SF|PF|AF);
            fl=fl|(pzs8[r&255]&(PF|SF|ZF));
            if((r>>8)!=0)fl=fl|CF|OF;
            cT+=12;
            return 0;
        }
        if(k==5)
        {
            r=((a^128)-128)*((v^128)-128);
            SET16(0,r)
            fl=fl&~(CF|OF|ZF|SF|PF|AF);
            fl=fl|(pzs8[r&255]&(PF|SF|ZF));
            if(((r+128)>>8)!=0)fl=fl|CF|OF;
            cT+=12;
            return 0;
        }
        a=rg[0]&65535;
        if(v==0)return 1;
        if(k==6)
        {
            q=a/v;
            if(q>255)return 1;
            r=a%v;
        }
        else
        {
            a=(a^32768)-32768;
            b=(v^128)-128;
            q=a/b;
            if((q>127)|(q<-128))return 1;
            r=a%b;
        }
        SET16(0,(q&255)|((r&255)<<8))
        cT+=19;
        return 0;
    }
    if(nb==16)
    {
        a=rg[0]&65535;
        if(k==4)
        {
            r=a*v;
            SET16(0,r)
            SET16(2,LSR(r,16))
            fl=fl&~(CF|OF|ZF|SF|PF|AF);
            fl=fl|(pzs16[r&65535]&(PF|SF|ZF));
            if(LSR(r,16)!=0)fl=fl|CF|OF;
            cT+=20;
            return 0;
        }
        if(k==5)
        {
            r=((a^32768)-32768)*((v^32768)-32768);
            SET16(0,r)
            SET16(2,r>>16)
            fl=fl&~(CF|OF|ZF|SF|PF|AF);
            fl=fl|(pzs16[r&65535]&(PF|SF|ZF));
            if(((r+32768)>>16)!=0)fl=fl|CF|OF;
            cT+=20;
            return 0;
        }
        a=(rg[0]&65535)|((rg[2]&65535)<<16);
        if(v==0)return 1;
        if(k==6)
        {
            if(Div64(0,a,v)!=0)return 1;
            q=divQ;
            r=divR;
            if(ULT(65535,q))return 1;
        }
        else
        {
            b=(v^32768)-32768;
            if((a==MINI)&(b==-1))return 1;
            q=a/b;
            if((q>32767)|(q<-32768))return 1;
            r=a%b;
        }
        SET16(0,q)
        SET16(2,r)
        cT+=27;
        return 0;
    }
    a=rg[0];
    if(k==4)
    {
        Mul32(a,v);
        rg[0]=mulLo;
        rg[2]=mulHi;
        fl=fl&~(CF|OF|ZF|SF|PF|AF);
        fl=fl|(PZS32(mulLo)&(PF|SF|ZF));
        if(mulHi!=0)fl=fl|CF|OF;
        cT+=38;
        return 0;
    }
    if(k==5)
    {
        Imul32(a,v);
        rg[0]=mulLo;
        rg[2]=mulHi;
        fl=fl&~(CF|OF|ZF|SF|PF|AF);
        fl=fl|(PZS32(mulLo)&(PF|SF|ZF));
        if(mulHi!=(mulLo>>31))fl=fl|CF|OF;
        cT+=38;
        return 0;
    }
    if(v==0)return 1;
    int hi=rg[2];
    int lo=rg[0];
    if(k==6)
    {
        if(Div64(hi,lo,v)!=0)return 1;
        rg[0]=divQ;
        rg[2]=divR;
        cT+=43;
        return 0;
    }
    // signed: on the magnitudes
    int neg=0;
    if(hi<0)
    {
        lo=-lo;
        hi=~hi;
        if(lo==0)hi=hi+1;
        neg=1;
    }
    int dv=v;
    int dn=0;
    if(dv<0)
    {
        dv=-dv;
        dn=1;
    }
    if(Div64(hi,lo,dv)!=0)return 1;
    q=divQ;
    r=divR;
    if((neg^dn)!=0)
    {
        if(ULT(MINI,q))return 1;
        q=-q;
    }
    else if(q<0)return 1;
    if(neg!=0)r=-r;
    rg[0]=q;
    rg[2]=r;
    cT+=43;
    return 0;
}

// the 2 and 3 operand IMUL of width nb: a*b, the flags
int Imul2(int nb, int a, int b)
{
    int r=0;
    fl=fl&~(CF|OF|ZF|SF|PF|AF);
    if(nb==16)
    {
        r=((a^32768)-32768)*((b^32768)-32768);
        if(((r+32768)>>16)!=0)fl=fl|CF|OF;
        r=r&65535;
        fl=fl|(pzs16[r]&(PF|SF|ZF));
        cT+=20;
        return r;
    }
    Imul32(a,b);
    if(mulHi!=(mulLo>>31))fl=fl|CF|OF;
    fl=fl|(PZS32(mulLo)&(PF|SF|ZF));
    cT+=30;
    return mulLo;
}

// DAA DAS AAA AAS AAM AAD (o: the opcode; b: AAM's and AAD's base)
int Bcd(int o, int b)
{
    int a=rg[0]&255;
    int c=fl&CF;
    int af=fl&AF;
    int v=a;
    if(o==0x27)
    {
        fl=fl&~(CF|AF);
        if(((a&15)>9)|(af!=0))
        {
            v=v+6;
            fl=fl|AF;
            if(v>255)fl=fl|CF;
        }
        if((a>0x99)|(c!=0))
        {
            v=v+0x60;
            fl=fl|CF;
        }
        v=v&255;
        fl=(fl&~(SF|ZF|PF|OF))|pzs8[v];
        if((((a^v)&(v^0x66))&128)!=0)fl=fl|OF;
        SET8(0,v)
        return 0;
    }
    if(o==0x2F)
    {
        fl=fl&~(CF|AF);
        if(((a&15)>9)|(af!=0))
        {
            v=v-6;
            fl=fl|AF;
            if(v<0)fl=fl|CF;
        }
        if((a>0x99)|(c!=0))
        {
            v=v-0x60;
            fl=fl|CF;
        }
        v=v&255;
        fl=(fl&~(SF|ZF|PF|OF))|pzs8[v];
        if((((a^v)&(a^0x66))&128)!=0)fl=fl|OF;
        SET8(0,v)
        return 0;
    }
    if((o==0x37)|(o==0x3F))
    {
        int ax=rg[0]&65535;
        fl=fl&~(CF|AF);
        if(((a&15)>9)|(af!=0))
        {
            if(o==0x37)ax=ax+0x106;
            else ax=ax-0x106;
            fl=fl|CF|AF;
        }
        ax=ax&0xFF0F;
        SET16(0,ax)
        int t=(ax&255);
        fl=(fl&~(SF|ZF|PF|OF))|pzs8[t];
        return 0;
    }
    if(o==0xD4)
    {
        if(b==0)return 1;
        int h=a/b;
        int l=a%b;
        SET16(0,(h<<8)|l)
        fl=(fl&~(SF|ZF|PF|OF|AF|CF))|pzs8[l];
        cT+=17;
        return 0;
    }
    // AAD
    int ah=(rg[0]>>8)&255;
    int r=(ah*b+a)&255;
    SET16(0,r)
    fl=(fl&~(SF|ZF|PF|OF|AF|CF))|pzs8[r];
    cT+=19;
    return 0;
}

// BSF (k 0) and BSR (k 1) of v: the index, ZF if v is 0 (then -1)
int Bsx(int k, int v)
{
    if(v==0)
    {
        fl=fl|ZF;
        return -1;
    }
    fl=fl&~ZF;
    int i=0;
    if(k==0)
    {
        while(((v>>i)&1)==0)i++;
        cT+=11+i;
        return i;
    }
    i=31;
    while(((v>>i)&1)==0)i--;
    cT+=11+(31-i);
    return i;
}

// SHLD (k 0), SHRD (k 1) of width nb: d with bits from s, by n (mod 32)
int Shxd(int k, int nb, int d, int s, int n)
{
    if(n==0)return d;
    int r=0;
    int c=0;
    if(nb==16)
    {
        int dd=d&65535;
        int ss=s&65535;
        // as a 32 bit value of d and s (and beyond 16: s again)
        if(k==0)
        {
            int x=(dd<<16)|ss;
            if(n<=16)
            {
                r=LSR(x,16-n)&65535;
                c=(LSR(x,32-n))&1;
            }
            else
            {
                // past 16 the 386 shifts in the source again (d:s:s)
                int m2=n-16;
                r=((ss<<m2)|(ss>>(16-m2)))&65535;
                c=(ss>>(16-m2))&1;
            }
        }
        else
        {
            int x=(ss<<16)|dd;
            if(n<=16)
            {
                r=LSR(x,n)&65535;
                c=LSR(x,n-1)&1;
            }
            else
            {
                // s:s:d
                int m2=n-16;
                r=((ss>>m2)|(ss<<(16-m2)))&65535;
                c=(ss>>(m2-1))&1;
            }
        }
        fl=fl&~(CF|OF|SF|ZF|PF|AF);
        fl=fl|c|(pzs16[r]);
        if(((r^dd)&32768)!=0)fl=fl|OF;
        cT+=3;
        return r;
    }
    if(k==0)
    {
        r=(d<<n)|LSR(s,32-n);
        c=LSR(d,32-n)&1;
    }
    else
    {
        r=LSR(d,n)|(s<<(32-n));
        c=LSR(d,n-1)&1;
    }
    fl=fl&~(CF|OF|SF|ZF|PF|AF);
    fl=fl|c|PZS32(r);
    if(((r^d)&MINI)!=0)fl=fl|OF;
    cT+=3;
    return r;
}
"""
w(HELP)


# ---------------------------------------------------------------- protected mode

PM = r"""
// ---------------------------------------------------------------- protected mode
// Descriptors (8 bytes: limit 20 bits, base 32, the access byte, G and
// D/B), privilege levels, the gates (286 and 386 call, interrupt and trap
// gates, task gates) and task switches through 286 and 386 TSSs, the I/O
// permission bitmap, virtual 8086 mode. The functions check first and
// change the state after, so a fault (faultN, faultE) leaves the
// instruction undone. The tables are read with the system's (supervisor)
// accesses, which may page fault too.

// the descriptor last read: its linear address, the two dwords, decoded
int qAddr=0;
int qW0=0;
int qW1=0;
int qBase=0;
int qLim=0;
int qAcc=0;

// selector v's descriptor into qAddr qW0 qW1 qBase qLim qAcc: 0, or 1
// when it is past its table's limit (or in an LDT that is not loaded); a
// page fault sets faultN (the caller checks)
int ReadDesc(int v)
{
    int i=v&0xFFF8;
    int a=0;
    if((v&4)!=0)
    {
        if((ldtS&0xFFFC)==0)return 1;
        if(ULT(ldtL,i+7))return 1;
        a=ldtB+i;
    }
    else
    {
        if(ULT(gdtL,i+7))return 1;
        a=gdtB+i;
    }
    qAddr=a;
    qW0=SRd32(a);
    qW1=SRd32(a+4);
    qBase=LSR(qW0,16)|((qW1&255)<<16)|(qW1&-16777216);
    qLim=(qW0&65535)|(qW1&0xF0000);
    if((qW1&0x800000)!=0)qLim=(qLim<<12)|4095;
    qAcc=((qW1>>8)&255)|(((qW1>>20)&15)<<12);
    return 0;
}

// segment register s from the descriptor read (and its accessed bit set)
void SegLoadD(int s, int v)
{
    if((qAcc&1)==0)
    {
        qAcc=qAcc|1;
        SWr8(qAddr+5,qAcc&255);
    }
    SegSet(s,v,qBase,qLim,qAcc);
}

// MOV POP LDS... to ES SS DS FS GS (s) with selector v; 1: it faulted
int LoadSeg(int s, int v)
{
    v=v&65535;
    if((pe==0)|(v86!=0))
    {
        SegReal(s,v);
        return 0;
    }
    int x=v&0xFFFC;
    if(x==0)
    {
        if(s==2)return Fault(13,0);
        SegSet(s,v,0,0,0);
        return 0;
    }
    if(ReadDesc(v)!=0)return Fault(13,x);
    if(faultN>=0)return 1;
    int acc=qAcc;
    int dpl=(acc>>5)&3;
    if(s==2)
    {
        if(((v&3)!=cpl)|(dpl!=cpl)|((acc&0x1A)!=0x12))return Fault(13,x);
        if((acc&128)==0)return Fault(12,x);
    }
    else
    {
        // data, or readable code; not more privileged (but conforming code)
        if((acc&0x10)==0)return Fault(13,x);
        if((acc&0x0A)==0x08)return Fault(13,x);
        if((acc&0x0C)!=0x0C)
        {
            if((dpl<cpl)|(dpl<(v&3)))return Fault(13,x);
        }
        if((acc&128)==0)return Fault(11,x);
    }
    SegLoadD(s,v);
    return faultN>=0;
}

// the ring changed: user or supervisor accesses
void SetCpl(int c)
{
    cpl=c;
    usr=(c==3);
}

// the TSS's stack for level r (SS:ESP): tssSS, tssSP; 1 if it faulted
int tssSS=0;
int tssSP=0;

int TssStack(int r)
{
    if((trT&8)!=0)
    {
        if(ULT(trL,r*8+11))return Fault(10,trS&0xFFFC);
        tssSP=SRd32(trB+4+r*8);
        tssSS=SRd16(trB+8+r*8);
    }
    else
    {
        if(ULT(trL,r*4+5))return Fault(10,trS&0xFFFC);
        tssSP=SRd16(trB+2+r*4);
        tssSS=SRd16(trB+4+r*4);
    }
    return faultN>=0;
}

// SS and ESP kept while a new stack is tried
int ssv[6];

void SsSave()
{
    ssv[0]=sr[2];
    ssv[1]=sb[2];
    ssv[2]=sl[2];
    ssv[3]=sa[2];
    ssv[4]=rg[4];
    ssv[5]=cpl;
}

void SsRestore()
{
    SegSet(2,ssv[0],ssv[1],ssv[2],ssv[3]);
    rg[4]=ssv[4];
    SetCpl(ssv[5]);
}

// the stack (pushes after StkRoom checked them: they cannot fault)
void SPush(int v, int sz)
{
    if(sz!=0)
    {
        rg[4]=(rg[4]&~smask)|((rg[4]-4)&smask);
        Wr32(2,rg[4]&smask,v);
    }
    else
    {
        rg[4]=(rg[4]&~smask)|((rg[4]-2)&smask);
        Wr16(2,rg[4]&smask,v);
    }
}

// room for n bytes below ESP (and the pages writable)? 1: no (#SS(0), or
// #PF, set)
int StkRoom(int n)
{
    int o=(rg[4]-n)&smask;
    if(SegChk(2,o,n,1)!=0)return 1;
    return LProbe(sb[2]+o,n);
}

// a JMP or CALL straight to a code segment (selector v, the descriptor
// read): conforming, DPL <= CPL; else RPL <= CPL and DPL == CPL
int CodeDirect(int v)
{
    int x=v&0xFFFC;
    int dpl=(qAcc>>5)&3;
    if((qAcc&4)!=0)
    {
        if(dpl>cpl)return Fault(13,x);
    }
    else if(((v&3)>cpl)|(dpl!=cpl))return Fault(13,x);
    if((qAcc&128)==0)return Fault(11,x);
    return 0;
}

// a gate's code segment (selector v) into the descriptor: 1 faulted; it
// may not be less privileged than CPL
int GateCode(int v, int ext)
{
    int x=v&0xFFFC;
    if(x==0)return Fault(13,ext);
    if(ReadDesc(v)!=0)return Fault(13,x+ext);
    if(faultN>=0)return 1;
    if(((qAcc&0x18)!=0x18)|(((qAcc>>5)&3)>cpl))return Fault(13,x+ext);
    if((qAcc&128)==0)return Fault(11,x+ext);
    return 0;
}

// the stack segment v for level r: 1 faulted (e for a wrong one: 13 from
// a RET, 10 (#TS) from a TSS; #SS if not present); else the descriptor
int StackSeg(int v, int r, int e)
{
    int x=v&0xFFFC;
    if(x==0)return Fault(e,0);
    if(ReadDesc(v)!=0)return Fault(e,x);
    if(faultN>=0)return 1;
    if(((v&3)!=r)|(((qAcc>>5)&3)!=r)|((qAcc&0x1A)!=0x12))return Fault(e,x);
    if((qAcc&128)==0)return Fault(12,x);
    return 0;
}

void TaskSwitch(int v, int kind, int nip);

// a code descriptor's (just read) limit: EIP must be inside
int ChkEip(int off)
{
    if(ULT(qLim,off))return Fault(13,0);
    return 0;
}

// JMP far: a code segment, a call gate (no change of level), a task gate
// or a TSS
void PmJmp(int v, int off, int nip)
{
    int x=v&0xFFFC;
    if(x==0)
    {
        Fault(13,0);
        return;
    }
    if(ReadDesc(v)!=0)
    {
        Fault(13,x);
        return;
    }
    if(faultN>=0)return;
    int acc=qAcc;
    int dpl=(acc>>5)&3;
    if((acc&0x18)==0x18)
    {
        if(CodeDirect(v)!=0)return;
        if(ChkEip(off)!=0)return;
        SegLoadD(1,x|cpl);
        ip=off;
        cT+=17;
        return;
    }
    int t=acc&31;
    if((t!=1)&(t!=4)&(t!=5)&(t!=9)&(t!=12))
    {
        Fault(13,x);
        return;
    }
    if((dpl<cpl)|(dpl<(v&3)))
    {
        Fault(13,x);
        return;
    }
    if((acc&128)==0)
    {
        Fault(11,x);
        return;
    }
    if((t==4)|(t==12))
    {
        int gv=LSR(qW0,16);
        int go=qW0&65535;
        if(t==12)go=go|(qW1&-65536);
        if(GateCode(gv,0)!=0)return;
        if((qAcc&4)==0)
        {
            if(((qAcc>>5)&3)!=cpl)
            {
                Fault(13,gv&0xFFFC);
                return;
            }
        }
        if(ChkEip(go)!=0)return;
        SegLoadD(1,(gv&0xFFFC)|cpl);
        ip=go;
        cT+=31;
        return;
    }
    if(t==5)v=LSR(qW0,16);
    TaskSwitch(v,0,nip);
}

// CALL far (sz: the call's operand size, 1 for 32 bit; nip: the return
// EIP): as JMP, and a call gate to a more privileged level switches to
// that level's stack (from the TSS), copying the gate's parameters
void PmCall(int v, int off, int sz, int nip)
{
    int x=v&0xFFFC;
    if(x==0)
    {
        Fault(13,0);
        return;
    }
    if(ReadDesc(v)!=0)
    {
        Fault(13,x);
        return;
    }
    if(faultN>=0)return;
    int acc=qAcc;
    int dpl=(acc>>5)&3;
    if((acc&0x18)==0x18)
    {
        if(CodeDirect(v)!=0)return;
        if(ChkEip(off)!=0)return;
        if(StkRoom(4<<sz)!=0)return;
        int ocs=sr[1];
        SegLoadD(1,x|cpl);
        SPush(ocs,sz);
        SPush(nip,sz);
        ip=off;
        cT+=17;
        return;
    }
    int t=acc&31;
    if((t!=1)&(t!=4)&(t!=5)&(t!=9)&(t!=12))
    {
        Fault(13,x);
        return;
    }
    if((dpl<cpl)|(dpl<(v&3)))
    {
        Fault(13,x);
        return;
    }
    if((acc&128)==0)
    {
        Fault(11,x);
        return;
    }
    if((t!=4)&(t!=12))
    {
        if(t==5)v=LSR(qW0,16);
        TaskSwitch(v,1,nip);
        return;
    }
    int gsz=0;
    if(t==12)gsz=1;
    int gv=LSR(qW0,16);
    int go=qW0&65535;
    if(gsz!=0)go=go|(qW1&-65536);
    int n=(qW1>>0)&31;
    if(GateCode(gv,0)!=0)return;
    int gdpl=(qAcc>>5)&3;
    if(ChkEip(go)!=0)return;
    int cW0=qW0;
    int cW1=qW1;
    int cAddr=qAddr;
    int cBase=qBase;
    int cLim=qLim;
    int cAcc=qAcc;
    int ocs=sr[1];
    if(((cAcc&4)==0)&(gdpl<cpl))
    {
        // to an inner level: its stack from the TSS, the parameters copied
        if(TssStack(gdpl)!=0)return;
        int nsp=tssSP;
        int nss=tssSS;
        if(StackSeg(nss,gdpl,10)!=0)return;
        int ps=2<<gsz;
        int prm[32];
        for(int i=0;i<n;i++)
        {
            if(gsz!=0)prm[i]=SPeek32(ps*i);
            else prm[i]=SPeek16(ps*i);
        }
        if(faultN>=0)return;
        int osp=rg[4];
        int oss=sr[2];
        SsSave();
        SegLoadD(2,nss);
        if((sa[2]&0x4000)==0)nsp=nsp&65535;
        rg[4]=nsp;
        SetCpl(gdpl);
        if(StkRoom(ps*(4+n))!=0)
        {
            SsRestore();
            if(faultN==12)faultE=nss&0xFFFC;
            return;
        }
        SPush(oss,gsz);
        SPush(osp,gsz);
        for(int i=n-1;i>=0;i--)SPush(prm[i],gsz);
        cT+=86;
    }
    else if(StkRoom(4<<gsz)!=0)return;
    qW0=cW0;
    qW1=cW1;
    qAddr=cAddr;
    qBase=cBase;
    qLim=cLim;
    qAcc=cAcc;
    SegLoadD(1,(gv&0xFFFC)|cpl);
    SPush(ocs,gsz);
    SPush(nip,gsz);
    ip=go;
    cT+=41;
}

// the code segment a RET or IRET goes back to (selector v): 1 faulted
int RetCode(int v)
{
    int x=v&0xFFFC;
    if(x==0)return Fault(13,0);
    if(ReadDesc(v)!=0)return Fault(13,x);
    if(faultN>=0)return 1;
    int r=v&3;
    int dpl=(qAcc>>5)&3;
    if(((qAcc&0x18)!=0x18)|(r<cpl))return Fault(13,x);
    if((qAcc&4)!=0)
    {
        if(dpl>r)return Fault(13,x);
    }
    else if(dpl!=r)return Fault(13,x);
    if((qAcc&128)==0)return Fault(11,x);
    return 0;
}

// back at an outer level: the data segments it may not use become null
void DropSegs()
{
    for(int s=0;s<6;s++)
    {
        if((s==1)|(s==2))continue;
        int a=sa[s];
        if((sr[s]&0xFFFC)!=0)
        {
            if((((a&0x0C)!=0x0C)|((a&8)==0))&(((a>>5)&3)<cpl))SegSet(s,0,0,0,0);
        }
    }
}

// RETF n (sz: the operand size)
void PmRet(int n, int sz)
{
    int ps=2<<sz;
    if(SegChk(2,rg[4]&smask,2*ps,0)!=0)return;
    int nip=0;
    int ncs=0;
    if(sz!=0)
    {
        nip=SPeek32(0);
        ncs=SPeek32(4)&65535;
    }
    else
    {
        nip=SPeek16(0);
        ncs=SPeek16(2);
    }
    if(faultN>=0)return;
    if(RetCode(ncs)!=0)return;
    if(ChkEip(nip)!=0)return;
    int r=ncs&3;
    if(r==cpl)
    {
        SegLoadD(1,ncs);
        ip=nip;
        rg[4]=(rg[4]&~smask)|((rg[4]+2*ps+n)&smask);
        return;
    }
    // to an outer level: its SS:ESP were pushed too
    int cW0=qW0;
    int cW1=qW1;
    int cAddr=qAddr;
    int cBase=qBase;
    int cLim=qLim;
    int cAcc=qAcc;
    int o=(rg[4]+2*ps+n)&smask;
    if(SegChk(2,o,2*ps,0)!=0)return;
    int nsp=0;
    int nss=0;
    if(sz!=0)
    {
        nsp=SPeek32(2*ps+n);
        nss=SPeek32(3*ps+n)&65535;
    }
    else
    {
        nsp=SPeek16(2*ps+n);
        nss=SPeek16(3*ps+n);
    }
    if(faultN>=0)return;
    if(StackSeg(nss,r,13)!=0)return;
    SetCpl(r);
    SegLoadD(2,nss);
    if((sa[2]&0x4000)==0)nsp=nsp&65535;
    qW0=cW0;
    qW1=cW1;
    qAddr=cAddr;
    qBase=cBase;
    qLim=cLim;
    qAcc=cAcc;
    SegLoadD(1,ncs);
    ip=nip;
    rg[4]=(rg[4]&~smask)|((nsp+n)&smask);
    DropSegs();
    cT+=68;
}

// the six segments of a virtual 8086 mode task, from selectors
void V86Segs(int es, int cs, int ss, int ds, int fs, int gs)
{
    v86=1;
    SetCpl(3);
    SegReal(0,es);
    SegReal(1,cs);
    SegReal(2,ss);
    SegReal(3,ds);
    SegReal(4,fs);
    SegReal(5,gs);
}

// IRET (sz: operand size): back from a nested task (NT), to virtual 8086
// mode (a 32 bit IRET at level 0 with VM set in the flags popped), or as
// RETF with the flags (which the old level may change as POPF)
void PmIret(int sz, int nip)
{
    if((fl&NTF)!=0)
    {
        int back=SRd16(trB);
        if(faultN>=0)return;
        TaskSwitch(back,2,nip);
        return;
    }
    int ps=2<<sz;
    if(SegChk(2,rg[4]&smask,3*ps,0)!=0)return;
    int nip2=0;
    int ncs=0;
    int nfl=0;
    if(sz!=0)
    {
        nip2=SPeek32(0);
        ncs=SPeek32(4)&65535;
        nfl=SPeek32(8);
    }
    else
    {
        nip2=SPeek16(0);
        ncs=SPeek16(2);
        nfl=SPeek16(4)|(fl&-65536);
    }
    if(faultN>=0)return;
    if((sz!=0)&(cpl==0)&((nfl&VMF)!=0))
    {
        // to virtual 8086 mode: ESP SS ES DS FS GS popped too
        if(SegChk(2,rg[4]&smask,36,0)!=0)return;
        int nsp=SPeek32(12);
        int nss=SPeek32(16);
        int nes=SPeek32(20);
        int nds=SPeek32(24);
        int nfs=SPeek32(28);
        int ngs=SPeek32(32);
        if(faultN>=0)return;
        fl=(nfl&0x37FD5)|2;
        V86Segs(nes,ncs,nss,nds,nfs,ngs);
        ip=nip2&65535;
        rg[4]=nsp;
        cT+=60;
        return;
    }
    if(RetCode(ncs)!=0)return;
    if(ChkEip(nip2)!=0)return;
    int r=ncs&3;
    int cW0=qW0;
    int cW1=qW1;
    int cAddr=qAddr;
    int cBase=qBase;
    int cLim=qLim;
    int cAcc=qAcc;
    int nsp=0;
    int nss=0;
    if(r>cpl)
    {
        int o=(rg[4]+3*ps)&smask;
        if(SegChk(2,o,2*ps,0)!=0)return;
        if(sz!=0)
        {
            nsp=SPeek32(3*ps);
            nss=SPeek32(4*ps)&65535;
        }
        else
        {
            nsp=SPeek16(3*ps);
            nss=SPeek16(4*ps);
        }
        if(faultN>=0)return;
        if(StackSeg(nss,r,13)!=0)return;
    }
    int ocpl=cpl;
    SetFlags(nfl,sz);
    if(sz==0)fl=fl&65535|(fl&-65536);
    if(r>ocpl)
    {
        SetCpl(r);
        SegLoadD(2,nss);
        if((sa[2]&0x4000)==0)nsp=nsp&65535;
        rg[4]=(rg[4]&~smask)|(nsp&smask);
        if(smask==-1)rg[4]=nsp;
    }
    else rg[4]=(rg[4]&~smask)|((rg[4]+3*ps)&smask);
    qW0=cW0;
    qW1=cW1;
    qAddr=cAddr;
    qBase=cBase;
    qLim=cLim;
    qAcc=cAcc;
    SegLoadD(1,ncs);
    ip=nip2;
    if(r>ocpl)
    {
        DropSegs();
        cT+=60;
    }
    cT+=22;
}

// interrupt or exception n through the IDT (kind 0: an exception or a
// device's, 1: INT n, INT 3, INTO, which the gate's DPL may refuse), with
// error code e (or -1), nip: the return EIP
void PmInt(int n, int e, int kind, int nip)
{
    int ext=0;
    if(kind==0)ext=1;
    int gi=n*8;
    if(ULT(idtL,gi+7))
    {
        Fault(13,gi+2+ext);
        return;
    }
    int g=idtB+gi;
    int gw0=SRd32(g);
    int gw1=SRd32(g+4);
    if(faultN>=0)return;
    int acc=(gw1>>8)&255;
    int t=acc&31;
    if((t!=5)&(t!=6)&(t!=7)&(t!=14)&(t!=15))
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
        TaskSwitch(LSR(gw0,16),1,nip);
        if(faultN>=0)return;
        if(e>=0)
        {
            int esz=0;
            if((trT&8)!=0)esz=1;
            if(StkRoom(2<<esz)==0)SPush(e,esz);
        }
        return;
    }
    int gsz=0;
    if(t>=14)gsz=1;
    int v=LSR(gw0,16);
    int off=gw0&65535;
    if(gsz!=0)off=off|(gw1&-65536);
    if(GateCode(v,ext)!=0)return;
    int dpl=(qAcc>>5)&3;
    int x=v&0xFFFC;
    if(ULT(qLim,off))
    {
        Fault(13,ext);
        return;
    }
    int ps=2<<gsz;
    int need=3*ps;
    if(e>=0)need=need+ps;
    int of=fl;
    int cW0=qW0;
    int cW1=qW1;
    int cAddr=qAddr;
    int cBase=qBase;
    int cLim=qLim;
    int cAcc=qAcc;
    int ocs=sr[1];
    if(v86!=0)
    {
        // from virtual 8086 mode: to level 0 only, with the segments
        if(((cAcc&4)!=0)|(dpl!=0))
        {
            Fault(13,x+ext);
            return;
        }
        if(TssStack(0)!=0)return;
        int nsp=tssSP;
        int nss=tssSS;
        int osp=rg[4];
        int oss=sr[2];
        if(StackSeg(nss,0,10)!=0)return;
        SsSave();
        v86=0;
        SetCpl(0);
        SegLoadD(2,nss);
        if((sa[2]&0x4000)==0)nsp=nsp&65535;
        rg[4]=nsp;
        if(StkRoom(need+6*ps)!=0)
        {
            SsRestore();
            v86=1;
            SetCpl(3);
            if(faultN==12)faultE=nss&0xFFFC;
            return;
        }
        SPush(sr[5],gsz);
        SPush(sr[4],gsz);
        SPush(sr[3],gsz);
        SPush(sr[0],gsz);
        SPush(oss,gsz);
        SPush(osp,gsz);
        for(int s=0;s<6;s++)
        {
            if((s!=1)&(s!=2))SegSet(s,0,0,0,0);
        }
        cT+=100;
    }
    else if(((cAcc&4)==0)&(dpl<cpl))
    {
        // to an inner level: its stack from the TSS
        if(TssStack(dpl)!=0)return;
        int nsp=tssSP;
        int nss=tssSS;
        if(StackSeg(nss,dpl,10)!=0)return;
        int osp=rg[4];
        int oss=sr[2];
        SsSave();
        SegLoadD(2,nss);
        if((sa[2]&0x4000)==0)nsp=nsp&65535;
        rg[4]=nsp;
        SetCpl(dpl);
        if(StkRoom(need+2*ps)!=0)
        {
            SsRestore();
            if(faultN==12)faultE=nss&0xFFFC;
            return;
        }
        SPush(oss,gsz);
        SPush(osp,gsz);
        cT+=40;
    }
    else if(StkRoom(need)!=0)return;
    SPush(of,gsz);
    SPush(ocs,gsz);
    SPush(nip,gsz);
    if(e>=0)SPush(e,gsz);
    qW0=cW0;
    qW1=cW1;
    qAddr=cAddr;
    qBase=cBase;
    qLim=cLim;
    qAcc=cAcc;
    SegLoadD(1,x|cpl);
    ip=off;
    fl=fl&~(TFL|NTF|RFL|VMF);
    if((t&1)==0)fl=fl&~IFL;
    cT+=59;
}

// the exceptions that make a double fault when one comes while another
// starts (contributory: 0, 10-13; and a page fault after a page fault or
// a contributory one)
int Contrib(int k)
{
    return (k==0)|((k>=10)&(k<=13));
}

int Double(int k1, int k2)
{
    if((Contrib(k1)!=0)&(Contrib(k2)!=0))return 1;
    if((k1==14)&((Contrib(k2)!=0)|(k2==14)))return 1;
    return 0;
}

// exception k (the run loop's; faultE its error code; nip the address it
// returns to): a fault while it starts is the next, or a double fault
// (8); a fault in that shuts the CPU down (the machine resets it)
void Exception(int k, int nip)
{
    int e=faultE;
    if(pe==0)e=-1;
    for(int i=0;i<4;i++)
    {
        faultN=-1;
        faultE=-1;
        if(pe!=0)
        {
            if(e<0)
            {
                if((k==8)|((k>=10)&(k<=14)))e=0;
            }
        }
        Interrupt(k,e,0,nip);
        if(faultN<0)return;
        if(k==8)break;
        int k2=faultN;
        e=faultE;
        if(Double(k,k2)!=0)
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
// at once (at the same EIP)
void IntExt(int n)
{
    Interrupt(n,-1,0,ip);
    if(faultN>=0)
    {
        int k=faultN;
        Exception(k,ip);
    }
}

// LLDT (e 13) or a task switch (e 10): LDTR from selector v; 1 faulted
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
    if(ReadDesc(v)!=0)return Fault(e,x);
    if(faultN>=0)return 1;
    if((qAcc&31)!=2)return Fault(e,x);
    if((qAcc&128)==0)return Fault(11,x);
    ldtS=v;
    ldtB=qBase;
    ldtL=qLim;
    return 0;
}

// a fault loading the new task's segments: taken at once, in the new task
void TsFault()
{
    if(faultN==13)faultN=10;
    int k=faultN;
    Exception(k,ip);
}

// a task switch to TSS v (kind 0 JMP, 1 CALL or an interrupt: nested, 2
// IRET: back to the task it was nested in); nip: the old task's EIP.
// A 286 TSS (type 1/3): back link, SP:SS for levels 0-2, IP, flags, AX CX
// DX BX SP BP SI DI, ES CS SS DS, LDT. A 386 TSS (9/11): back link, ESP:SS
// for levels 0-2, CR3, EIP, EFLAGS, EAX-EDI, ES CS SS DS FS GS, LDT, the
// T bit and the I/O bitmap's offset.
void TaskSwitch(int v, int kind, int nip)
{
    int x=v&0xFFFC;
    int e=13;
    if(kind==2)e=10;
    if((x==0)|((v&4)!=0))
    {
        Fault(e,x);
        return;
    }
    if(ReadDesc(v)!=0)
    {
        Fault(e,x);
        return;
    }
    if(faultN>=0)return;
    int acc=qAcc;
    int t=acc&31;
    if(kind==2)
    {
        if((t!=3)&(t!=11))
        {
            Fault(10,x);
            return;
        }
    }
    else if((t!=1)&(t!=9))
    {
        Fault(13,x);
        return;
    }
    if((acc&128)==0)
    {
        Fault(11,x);
        return;
    }
    int lim=qLim;
    int big=(t&8)!=0;
    if((big!=0)&ULT(lim,0x67))
    {
        Fault(10,x);
        return;
    }
    if((big==0)&ULT(lim,43))
    {
        Fault(10,x);
        return;
    }
    int nb=qBase;
    int nd=qAddr;
    // the new TSS readable, the old writable (page faults before anything)
    int nn=44;
    if(big!=0)nn=104;
    SRd8(nb);
    SRd8(nb+nn-1);
    if(faultN>=0)return;
    int u=usr;
    usr=0;
    int on=44;
    if((trT&8)!=0)on=104;
    LProbe(trB,on);
    usr=u;
    if(faultN>=0)return;
    // the state into the old TSS
    int f=fl;
    if(kind==2)f=f&~NTF;
    if((trT&8)!=0)
    {
        SWr32(trB+0x20,nip);
        SWr32(trB+0x24,f);
        for(int i=0;i<8;i++)SWr32(trB+0x28+i*4,rg[i]);
        for(int i=0;i<6;i++)SWr16(trB+0x48+i*4,sr[i]);
    }
    else
    {
        SWr16(trB+14,nip);
        SWr16(trB+16,f);
        for(int i=0;i<8;i++)SWr16(trB+18+i*2,rg[i]);
        for(int i=0;i<4;i++)SWr16(trB+34+i*2,sr[i]);
    }
    if(kind!=1)
    {
        // the old task is not busy any more
        int sv=qAddr;
        if(ReadDesc(trS)==0)
        {
            SWr8(qAddr+5,(qW1>>8)&0xFD);
        }
        qAddr=sv;
    }
    if(kind==1)SWr16(nb,trS);
    if(kind!=2)SWr8(nd+5,(acc|2)&255);
    trS=v;
    trB=nb;
    trL=lim;
    trT=t|2;
    cr0=cr0|8;
    cT+=300;
    // the new task's state
    int nes=0;
    int ncs=0;
    int nss=0;
    int nds=0;
    int nfs=0;
    int ngs=0;
    int nldt=0;
    if(big!=0)
    {
        if(pg!=0)
        {
            cr3=SRd32(nb+0x1C);
            TlbFlush();
        }
        ip=SRd32(nb+0x20);
        f=SRd32(nb+0x24);
        for(int i=0;i<8;i++)rg[i]=SRd32(nb+0x28+i*4);
        nes=SRd16(nb+0x48);
        ncs=SRd16(nb+0x4C);
        nss=SRd16(nb+0x50);
        nds=SRd16(nb+0x54);
        nfs=SRd16(nb+0x58);
        ngs=SRd16(nb+0x5C);
        nldt=SRd16(nb+0x60);
    }
    else
    {
        ip=SRd16(nb+14);
        f=SRd16(nb+16)|(fl&-65536&~VMF);
        for(int i=0;i<8;i++)rg[i]=(rg[i]&-65536)|SRd16(nb+18+i*2);
        nes=SRd16(nb+34);
        ncs=SRd16(nb+36);
        nss=SRd16(nb+38);
        nds=SRd16(nb+40);
        nldt=SRd16(nb+42);
    }
    if(kind==1)f=f|NTF;
    fl=(f&0x37FD5)|2;
    v86=0;
    // until they load, the segments are null
    for(int s=0;s<6;s++)SegSet(s,0,0,0,0);
    sr[0]=nes;
    sr[1]=ncs;
    sr[2]=nss;
    sr[3]=nds;
    sr[4]=nfs;
    sr[5]=ngs;
    if(LoadLdt(nldt,10)!=0)
    {
        TsFault();
        return;
    }
    if((fl&VMF)!=0)
    {
        V86Segs(nes,ncs,nss,nds,nfs,ngs);
        return;
    }
    SetCpl(ncs&3);
    // CS: code, of its RPL (or conforming, more privileged)
    if(((ncs&0xFFFC)==0)|(ReadDesc(ncs)!=0))
    {
        Fault(10,ncs&0xFFFC);
        TsFault();
        return;
    }
    if(faultN>=0)
    {
        TsFault();
        return;
    }
    int cdpl=(qAcc>>5)&3;
    int bad=0;
    if((qAcc&0x18)!=0x18)bad=1;
    if((qAcc&4)!=0)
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
    if((qAcc&128)==0)
    {
        Fault(11,ncs&0xFFFC);
        TsFault();
        return;
    }
    SegLoadD(1,ncs);
    if(StackSeg(nss,cpl,10)!=0)
    {
        TsFault();
        return;
    }
    SegLoadD(2,nss);
    int segs[6];
    segs[0]=nes;
    segs[3]=nds;
    segs[4]=nfs;
    segs[5]=ngs;
    for(int s=0;s<6;s++)
    {
        if((s==1)|(s==2))continue;
        if(LoadSeg(s,segs[s])!=0)
        {
            TsFault();
            return;
        }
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
    if(ReadDesc(v)!=0)
    {
        Fault(13,x);
        return;
    }
    if(faultN>=0)return;
    int t=qAcc&31;
    if((t!=1)&(t!=9))
    {
        Fault(13,x);
        return;
    }
    if((qAcc&128)==0)
    {
        Fault(11,x);
        return;
    }
    SWr8(qAddr+5,(qAcc|2)&255);
    trS=v;
    trB=qBase;
    trL=qLim;
    trT=t|2;
}

// IN OUT INS OUTS: in protected mode above IOPL, and always in virtual 8086
// mode, the TSS's I/O permission bitmap decides; 1: #GP(0) set
int IoChk(int port, int n)
{
    if(pe==0)return 0;
    if((v86==0)&(cpl<=((fl>>12)&3)))return 0;
    if((trT&8)==0)return Fault(13,0);
    if(ULT(trL,0x67))return Fault(13,0);
    int mb=SRd16(trB+0x66);
    int a=mb+(port>>3);
    if(ULT(trL,a+1))return Fault(13,0);
    int bits=SRd16(trB+a);
    if(faultN>=0)return 1;
    int m=((1<<n)-1)<<(port&7);
    if((bits&m)!=0)return Fault(13,0);
    return 0;
}

// 0F 00: SLDT STR LLDT LTR VERR VERW (m: the ModR/M byte)
void Op0F00(int m)
{
    int k=(m>>3)&7;
    int v=0;
    if((pe==0)|(v86!=0))
    {
        faultN=6;
        return;
    }
    if(k<2)
    {
        if(k==0)v=ldtS;
        else v=trS;
        if(m>=192)
        {
            if(osz!=0)rg[m&7]=v;
            else SET16(m&7,v)
        }
        else
        {
            DecodeEA(m)
            Wr16(eaSeg,eaOff,v);
        }
        cT+=2;
        return;
    }
    if(k>5)
    {
        faultN=6;
        return;
    }
    if(m>=192)v=rg[m&7]&65535;
    else
    {
        DecodeEA(m)
        v=Rd16(eaSeg,eaOff);
        CHK
    }
    if(k==2)
    {
        if(cpl!=0)
        {
            Fault(13,0);
            return;
        }
        LoadLdt(v,13);
        cT+=20;
        return;
    }
    if(k==3)
    {
        if(cpl!=0)
        {
            Fault(13,0);
            return;
        }
        Ltr(v);
        cT+=23;
        return;
    }
    // VERR, VERW: ZF if the segment could be read (written) at this level
    fl=fl&~ZF;
    cT+=10;
    int x=v&0xFFFC;
    if(x==0)return;
    if(ReadDesc(v)!=0)return;
    CHK
    int acc=qAcc;
    if((acc&0x10)==0)return;
    int dpl=(acc>>5)&3;
    if(k==4)
    {
        if((acc&0x0A)==0x08)return;
        if((acc&0x0C)!=0x0C)
        {
            if((dpl<cpl)|(dpl<(v&3)))return;
        }
    }
    else
    {
        if((acc&0x0A)!=0x02)return;
        if((dpl<cpl)|(dpl<(v&3)))return;
    }
    fl=fl|ZF;
}

// LAR (b 2), LSL (b 3): the access rights or the limit of the
// descriptor, and ZF, if it is visible at this level
void LarLsl(int b, int m)
{
    int v=0;
    if((pe==0)|(v86!=0))
    {
        faultN=6;
        return;
    }
    if(m>=192)v=rg[m&7]&65535;
    else
    {
        DecodeEA(m)
        v=Rd16(eaSeg,eaOff);
        CHK
    }
    fl=fl&~ZF;
    cT+=15;
    int x=v&0xFFFC;
    if(x==0)return;
    if(ReadDesc(v)!=0)return;
    CHK
    int acc=qAcc;
    int dpl=(acc>>5)&3;
    if((acc&0x10)==0)
    {
        int t=acc&15;
        int ok=0;
        if((t==1)|(t==2)|(t==3)|(t==9)|(t==11))ok=1;
        if((b==2)&((t==4)|(t==5)|(t==12)))ok=1;
        if(ok==0)return;
        if((dpl<cpl)|(dpl<(v&3)))return;
    }
    else if((acc&0x1C)!=0x1C)
    {
        if((dpl<cpl)|(dpl<(v&3)))return;
    }
    int r=(m>>3)&7;
    int res=qLim;
    if(b==2)res=qW1&0x00FFFF00;
    if(osz!=0)rg[r]=res;
    else SET16(r,res)
    fl=fl|ZF;
}

// ARPL r/m16,r16: the RPL of r/m raised to the register's, ZF if it was
void Arpl(int m)
{
    int v=0;
    if((pe==0)|(v86!=0))
    {
        faultN=6;
        return;
    }
    if(m>=192)v=rg[m&7]&65535;
    else
    {
        DecodeEA(m)
        v=Rd16(eaSeg,eaOff);
        CHK
    }
    int r=rg[(m>>3)&7]&3;
    if((v&3)<r)
    {
        v=(v&0xFFFC)|r;
        if(m>=192)SET16(m&7,v)
        else
        {
            Wr16(eaSeg,eaOff,v);
            CHK
        }
        fl=fl|ZF;
    }
    else fl=fl&~ZF;
    cT+=20;
}
"""
w(PM)


# ---------------------------------------------------------------- functions the opcodes use

FUNCS = r"""
// MOVS CMPS STOS LODS SCAS (o: the opcode), with REP: they repeat until
// done, or until the time slice ends or an interrupt waits (then the
// instruction starts again: EIP back to its first prefix)
void StringOp(int o)
{
    int n=1;
    if((o&1)!=0)n=2<<osz;
    int nb=n*8;
    int am=65535;
    if(asz!=0)am=-1;
    int d=n;
    if((fl&DF)!=0)d=-n;
    int src=3;
    if(ovr>=0)src=ovr;
    int k=o&0xFE;
    int v=0;
    int a=0;
    while(1)
    {
        if(rep!=0)
        {
            if((rg[1]&am)==0)return;
        }
        // the iterations done stay done when one faults (their flags too)
        fl0=fl;
        int si=rg[6]&am;
        int di=rg[7]&am;
        if(k==0xA4)
        {
            if(n==1)v=Rd8(src,si);
            else if(n==2)v=Rd16(src,si);
            else v=Rd32(src,si);
            CHK
            if(n==1)Wr8(0,di,v);
            else if(n==2)Wr16(0,di,v);
            else Wr32(0,di,v);
            CHK
            rg[6]=(rg[6]&~am)|((si+d)&am);
            rg[7]=(rg[7]&~am)|((di+d)&am);
            cT+=7;
        }
        else if(k==0xA6)
        {
            if(n==1)
            {
                a=Rd8(src,si);
                v=Rd8(0,di);
            }
            else if(n==2)
            {
                a=Rd16(src,si);
                v=Rd16(0,di);
            }
            else
            {
                a=Rd32(src,si);
                v=Rd32(0,di);
            }
            CHK
            Alu(7,nb,a,v);
            rg[6]=(rg[6]&~am)|((si+d)&am);
            rg[7]=(rg[7]&~am)|((di+d)&am);
            cT+=10;
        }
        else if(k==0xAA)
        {
            if(n==1)Wr8(0,di,rg[0]);
            else if(n==2)Wr16(0,di,rg[0]);
            else Wr32(0,di,rg[0]);
            CHK
            rg[7]=(rg[7]&~am)|((di+d)&am);
            cT+=4;
        }
        else if(k==0xAC)
        {
            if(n==1)v=Rd8(src,si);
            else if(n==2)v=Rd16(src,si);
            else v=Rd32(src,si);
            CHK
            if(n==1)SET8(0,v)
            else if(n==2)SET16(0,v)
            else rg[0]=v;
            rg[6]=(rg[6]&~am)|((si+d)&am);
            cT+=5;
        }
        else
        {
            if(n==1)v=Rd8(0,di);
            else if(n==2)v=Rd16(0,di);
            else v=Rd32(0,di);
            CHK
            a=rg[0];
            if(n==1)a=a&255;
            if(n==2)a=a&65535;
            Alu(7,nb,a,v);
            rg[7]=(rg[7]&~am)|((di+d)&am);
            cT+=7;
        }
        if(rep==0)return;
        rg[1]=(rg[1]&~am)|((rg[1]-1)&am);
        if((k==0xA6)|(k==0xAE))
        {
            if(rep==0xF3)
            {
                if((fl&ZF)==0)return;
            }
            else if((fl&ZF)!=0)return;
        }
        if((rg[1]&am)==0)return;
        if(cpuStep==0)
        {
            if((cT>=cpuLim)|((irqLine!=0)&((fl&IFL)!=0)))
            {
                ip=cpuIP;
                return;
            }
        }
    }
}

// the ports, with the time right for the devices (which may end the slice)
int CpuIn(int port)
{
    CpuSync();
    int v=PortIn(port&65535);
    cpuC0=cT;
    CpuLimit();
    return v&255;
}

void CpuOut(int port, int v)
{
    CpuSync();
    PortOut(port&65535,v&255);
    cpuC0=cT;
    CpuLimit();
}

int CpuInW(int port)
{
    CpuSync();
    int v=PortInW(port&65535);
    cpuC0=cT;
    CpuLimit();
    return v&65535;
}

void CpuOutW(int port, int v)
{
    CpuSync();
    PortOutW(port&65535,v&65535);
    cpuC0=cT;
    CpuLimit();
}

// a port of n bytes (1 2 4)
int PortRd(int port, int n)
{
    if(n==1)return CpuIn(port);
    if(n==2)return CpuInW(port);
    int lo=CpuInW(port);
    int hi=CpuInW(port+2);
    return lo|(hi<<16);
}

void PortWr(int port, int v, int n)
{
    if(n==1)CpuOut(port,v);
    else if(n==2)CpuOutW(port,v);
    else
    {
        CpuOutW(port,v);
        CpuOutW(port+2,v>>16);
    }
}

// INS OUTS (o: 6C-6F), as StringOp
void StringIO(int o)
{
    int n=1;
    if((o&1)!=0)n=2<<osz;
    int am=65535;
    if(asz!=0)am=-1;
    int d=n;
    if((fl&DF)!=0)d=-n;
    int src=3;
    if(ovr>=0)src=ovr;
    int port=rg[2]&65535;
    if(IoChk(port,n)!=0)return;
    int v=0;
    while(1)
    {
        if(rep!=0)
        {
            if((rg[1]&am)==0)return;
        }
        if(o<0x6E)
        {
            int di=rg[7]&am;
            if(WrProbe(0,di,n)!=0)return;
            v=PortRd(port,n);
            if(n==1)Wr8(0,di,v);
            else if(n==2)Wr16(0,di,v);
            else Wr32(0,di,v);
            rg[7]=(rg[7]&~am)|((di+d)&am);
        }
        else
        {
            int si=rg[6]&am;
            if(n==1)v=Rd8(src,si);
            else if(n==2)v=Rd16(src,si);
            else v=Rd32(src,si);
            CHK
            PortWr(port,v,n);
            rg[6]=(rg[6]&~am)|((si+d)&am);
        }
        cT+=12;
        if(rep==0)return;
        rg[1]=(rg[1]&~am)|((rg[1]-1)&am);
        if((rg[1]&am)==0)return;
        if(cpuStep==0)
        {
            if((cT>=cpuLim)|((irqLine!=0)&((fl&IFL)!=0)))
            {
                ip=cpuIP;
                return;
            }
        }
    }
}

// LOCK before opcode o: #UD (1) unless it is one of the read-modify-write
// instructions on memory
int LockBad(int o)
{
    if((o==0x26)|(o==0x2E)|(o==0x36)|(o==0x3E)|(o==0x64)|(o==0x65))return 0;
    if((o==0x66)|(o==0x67)|(o==0xF0)|(o==0xF2)|(o==0xF3))return 0;
    int la=csb+ip;
    int m=LRd8(la);
    if(faultN>=0)return 0;
    if(o==0x0F)
    {
        int o2=m;
        m=LRd8(la+1);
        if(faultN>=0)return 0;
        if(m>=192)return 1;
        if((o2==0xAB)|(o2==0xB3)|(o2==0xBB))return 0;
        if((o2==0xBA)&(((m>>3)&7)>=5))return 0;
        return 1;
    }
    if(m>=192)return 1;
    int r=(m>>3)&7;
    if((o<0x38)&((o&7)<2))return 0;
    if((o>=0x80)&(o<=0x83)&(r!=7))return 0;
    if((o==0x86)|(o==0x87))return 0;
    if(((o==0xF6)|(o==0xF7))&((r==2)|(r==3)))return 0;
    if(((o==0xFE)|(o==0xFF))&(r<2))return 0;
    return 1;
}

// PUSHA PUSHAD (all checked first)
void Pusha()
{
    int n=2<<osz;
    int o=(rg[4]-8*n)&smask;
    int sp=rg[4];
    for(int i=0;i<8;i++)
    {
        if(WrProbe(2,(sp-(i+1)*n)&smask,n)!=0)return;
    }
    for(int i=0;i<8;i++)
    {
        int v=rg[i];
        if(i==4)v=sp;
        int a=(sp-(i+1)*n)&smask;
        if(n==2)Wr16(2,a,v);
        else Wr32(2,a,v);
    }
    rg[4]=(rg[4]&~smask)|o;
    cT+=18;
}

// POPA POPAD (SP is not loaded)
void Popa()
{
    int n=2<<osz;
    int o=rg[4]&smask;
    int v[8];
    for(int i=0;i<8;i++)
    {
        if(n==2)v[i]=Rd16(2,(o+i*n)&smask);
        else v[i]=Rd32(2,(o+i*n)&smask);
    }
    CHK
    for(int i=0;i<8;i++)
    {
        if(i==3)continue;
        if(n==2)SET16(7-i,v[i])
        else rg[7-i]=v[i];
    }
    rg[4]=(rg[4]&~smask)|((o+8*n)&smask);
    if((n==4)&(smask==65535))rg[4]=(v[3]&-65536)|(rg[4]&65535);
    cT+=24;
}

// BOUND r, m: #BR (5) outside
void Bound(int m)
{
    if(m>=192)
    {
        faultN=6;
        return;
    }
    DecodeEA(m)
    int r=(m>>3)&7;
    int lo=0;
    int hi=0;
    int v=0;
    if(osz!=0)
    {
        lo=Rd32(eaSeg,eaOff);
        hi=Rd32(eaSeg,(eaOff+4)&(asz*-65536|65535));
        v=rg[r];
    }
    else
    {
        lo=Rd16(eaSeg,eaOff);
        hi=Rd16(eaSeg,(eaOff+2)&(asz*-65536|65535));
        lo=(lo^32768)-32768;
        hi=(hi^32768)-32768;
        v=((rg[r]&65535)^32768)-32768;
    }
    CHK
    if((v<lo)|(v>hi))faultN=5;
    cT+=10;
}

// ENTER size, level
void Enter(int size, int level)
{
    level=level&31;
    int n=2<<osz;
    int bp=rg[5];
    int sp=rg[4];
    int need=n*(level+1)+size;
    if(WrProbe(2,(sp-need)&smask,need)!=0)return;
    sp=(sp-n)&smask;
    if(n==2)Wr16(2,sp,bp);
    else Wr32(2,sp,bp);
    int ft=sp;
    if(level>0)
    {
        int am=smask;
        for(int i=1;i<level;i++)
        {
            bp=(bp&~am)|((bp-n)&am);
            int v=0;
            if(n==2)v=Rd16(2,bp&am);
            else v=Rd32(2,bp&am);
            CHK
            sp=(sp-n)&smask;
            if(n==2)Wr16(2,sp,v);
            else Wr32(2,sp,v);
        }
        sp=(sp-n)&smask;
        if(n==2)Wr16(2,sp,ft);
        else Wr32(2,sp,ft);
    }
    if(n==2)SET16(5,ft)
    else rg[5]=ft;
    rg[4]=(rg[4]&~smask)|((sp-size)&smask);
    cT+=10+4*level;
}

// far CALL and JMP (call 1: a CALL) to v:off, real mode or V86 style
// unless protected mode; nip the return EIP
void FarJump(int v, int off, int call, int nip)
{
    if((pe!=0)&(v86==0))
    {
        if(call!=0)PmCall(v,off,osz,nip);
        else PmJmp(v,off,nip);
        return;
    }
    if(call!=0)
    {
        int n=2<<osz;
        int o=(rg[4]-2*n)&smask;
        if(WrProbe(2,o,2*n)!=0)return;
        if(n==2)
        {
            Wr16(2,(o+2)&smask,sr[1]);
            Wr16(2,o,nip);
        }
        else
        {
            Wr32(2,(o+4)&smask,sr[1]);
            Wr32(2,o,nip);
        }
        rg[4]=(rg[4]&~smask)|o;
    }
    SegReal(1,v);
    ip=off;
    if(osz==0)ip=ip&65535;
    cT+=12;
}

// RETF n: real mode or V86 style unless protected mode
void FarRet(int n)
{
    if((pe!=0)&(v86==0))
    {
        PmRet(n,osz);
        return;
    }
    int o=rg[4]&smask;
    int nip=0;
    int ncs=0;
    if(osz!=0)
    {
        nip=Rd32(2,o);
        ncs=Rd32(2,(o+4)&smask)&65535;
    }
    else
    {
        nip=Rd16(2,o);
        ncs=Rd16(2,(o+2)&smask);
    }
    CHK
    if(ULT(sl[1],nip))
    {
        Fault(13,0);
        return;
    }
    rg[4]=(rg[4]&~smask)|((o+(4<<osz)+n)&smask);
    SegReal(1,ncs);
    ip=nip;
    cT+=18;
}

// IRET: real mode (or V86 with IOPL 3) style unless protected mode
void Iret()
{
    if(pe!=0)
    {
        if(v86==0)
        {
            PmIret(osz,ip);
            return;
        }
        if(((fl>>12)&3)<3)
        {
            Fault(13,0);
            return;
        }
    }
    int o=rg[4]&smask;
    int nip=0;
    int ncs=0;
    int nfl=0;
    if(osz!=0)
    {
        nip=Rd32(2,o);
        ncs=Rd32(2,(o+4)&smask)&65535;
        nfl=Rd32(2,(o+8)&smask);
    }
    else
    {
        nip=Rd16(2,o);
        ncs=Rd16(2,(o+2)&smask);
        nfl=Rd16(2,(o+4)&smask)|(fl&-65536);
    }
    CHK
    if(osz==0)nip=nip&65535;
    if(ULT(sl[1],nip))
    {
        Fault(13,0);
        return;
    }
    rg[4]=(rg[4]&~smask)|((o+(6<<osz))&smask);
    SegReal(1,ncs);
    ip=nip;
    if(osz==0)ip=ip&65535;
    SetFlags(nfl,osz);
    cT+=22;
}

// INT n (kind 1) from the instruction; nip the return address
void SoftInt(int n, int nip)
{
    if(v86!=0)
    {
        if(((fl>>12)&3)<3)
        {
            Fault(13,0);
            return;
        }
    }
    Interrupt(n,-1,1,nip);
}

// MOV CRn, r (n 0 2 3)
void SetCr(int n, int v)
{
    if(n==0)
    {
        if((v<0)&((v&1)==0))
        {
            Fault(13,0);
            return;
        }
        int old=cr0;
        cr0=(v&0x8000001F)|0x7FFFFFE0;
        if(cpu387!=0)cr0=cr0|0x10;
        pe=cr0&1;
        pg=LSR(cr0,31);
        if(((old^cr0)&0x80000001)!=0)TlbFlush();
        fpLa=-1;
        return;
    }
    if(n==2)cr2=v;
    if(n==3)
    {
        cr3=v&-4096;
        TlbFlush();
    }
}

int GetCr(int n)
{
    if(n==0)return cr0;
    if(n==2)return cr2;
    if(n==3)return cr3;
    return 0;
}

// 0F 01: SGDT SIDT LGDT LIDT SMSW LMSW
void Op0F01(int m)
{
    int k=(m>>3)&7;
    if((k<4)&(m>=192))
    {
        faultN=6;
        return;
    }
    if((k==5)|(k==7))
    {
        faultN=6;
        return;
    }
    if(k==4)
    {
        // SMSW
        if(m>=192)
        {
            if(osz!=0)rg[m&7]=cr0;
            else SET16(m&7,cr0)
        }
        else
        {
            DecodeEA(m)
            Wr16(eaSeg,eaOff,cr0);
        }
        cT+=2;
        return;
    }
    int am=65535;
    if(asz!=0)am=-1;
    if(k==6)
    {
        // LMSW: PE may be set, not cleared
        if(pe!=0)
        {
            if((cpl!=0)|(v86!=0))
            {
                Fault(13,0);
                return;
            }
        }
        int v=0;
        if(m>=192)v=rg[m&7];
        else
        {
            DecodeEA(m)
            v=Rd16(eaSeg,eaOff);
            CHK
        }
        int nv=(cr0&~0xE)|(v&0xF)|(cr0&1);
        SetCr(0,nv);
        cT+=10;
        return;
    }
    DecodeEA(m)
    if(k<2)
    {
        int lim=gdtL;
        int base=gdtB;
        if(k==1)
        {
            lim=idtL;
            base=idtB;
        }
        if(WrProbe(eaSeg,eaOff,6)!=0)return;
        Wr16(eaSeg,eaOff,lim);
        if(osz==0)base=(base&0xFFFFFF);
        Wr32(eaSeg,(eaOff+2)&am,base);
        cT+=11;
        return;
    }
    if(pe!=0)
    {
        if((cpl!=0)|(v86!=0))
        {
            Fault(13,0);
            return;
        }
    }
    int lim=Rd16(eaSeg,eaOff);
    int base=Rd32(eaSeg,(eaOff+2)&am);
    CHK
    if(osz==0)base=base&0xFFFFFF;
    if(k==2)
    {
        gdtL=lim;
        gdtB=base;
    }
    else
    {
        idtL=lim;
        idtB=base;
    }
    cT+=11;
}

// the conditions of Jcc SETcc (cc 0-15)
int Cond(int cc)
{
    int r=0;
    switch(cc>>1)
    {
        case 0: r=(fl&OF)!=0; break;
        case 1: r=(fl&CF)!=0; break;
        case 2: r=(fl&ZF)!=0; break;
        case 3: r=(fl&(CF|ZF))!=0; break;
        case 4: r=(fl&SF)!=0; break;
        case 5: r=(fl&PF)!=0; break;
        case 6: r=((fl>>7)&1)!=((fl>>11)&1); break;
        case 7: r=((fl&ZF)!=0)|(((fl>>7)&1)!=((fl>>11)&1)); break;
    }
    return r^(cc&1);
}

// a jump to EIP v (16 bit operand size: v is cut to 16 bits); past the
// code segment's limit: #GP(0)
#define JUMP(v) { int jv_=(v); if(osz==0)jv_=jv_&65535; if(ULT(sl[1],jv_)){ faultN=13; faultE=0; FAULTEXIT } ip=jv_; }
"""
w(FUNCS)


# ---------------------------------------------------------------- the opcodes

LOOPHEAD = r"""
// cT back to the machine's time (cycles since cpuC0, scaled)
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

// cpuLim from tSlice (after CpuSync)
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

#undef FAULTEXIT
#define FAULTEXIT break;
#define CHKB if(faultN>=0)break;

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
    int r=0;
    int t=0;
    int slow=0;
    int pfx=0;          // 1: a prefix was taken, its instruction follows
    int nIns=0;
    tSlice=tEnd;
    cpuC0=cT;
    CpuLimit();
    while(1)
    {
        if(pfx==0)
        {
            if(((cT>=cpuLim)|irqLine|halted|slow|(faultN+1)|cpuStep)!=0)
            {
                if(faultN>=0)
                {
                    // a fault: back to the instruction as it was
                    ip=cpuIP;
                    rg[4]=sp0;
                    fl=fl0;
                    k=faultN;
                    Exception(k,cpuIP);
                    slow=0;
                }
                if((slow&TFL)!=0)
                {
                    if(inhibit==0)
                    {
                        dr[6]=dr[6]|0x4000;
                        IntExt(1);
                    }
                }
                slow=0;
                if((cpuStep!=0)&(nIns>0))
                {
                    cpuOp=op;
                    break;
                }
                if(cT>=cpuLim)break;
                if((irqLine!=0)&(inhibit==0))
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
            inhibit=0;
            nIns++;
            slow=fl&TFL;
            cpuIP=ip;
            sp0=rg[4];
            fl0=fl;
            ovr=-1;
            rep=0;
            lck=0;
            osz=dsz;
            asz=dsz;
        }
        pfx=0;
        {
            int fa_=csb+ip;
            if(((fa_&-4096)==fpLa)&ULE(ip,sl[1]))op=mem[fpPa|(fa_&4095)];
            else op=FetchSlow();
            ip=ip+1;
        }
        if(lck!=0)
        {
            if(LockBad(op)!=0)faultN=6;
        }
        if(faultN>=0)continue;
        switch(op|(osz<<8))
        {
"""

LOOPTAIL = r"""
        }
    }
    CpuSync();
}
"""

CASES = {}      # (op, osz) -> code
CASES0F = {}


def op(o, code16, code32=None, tab=CASES):
    if code32 is None:
        code32 = code16
    tab[(o, 0)] = code16
    tab[(o, 1)] = code32


def opw(o, f, tab=CASES):
    """f(W) gives the code for width W (16 or 32)"""
    op(o, f(16), f(32), tab)


def REG(W, r):
    if W == 8:
        return 'GET8(%s)' % r
    if W == 16:
        return '(rg[%s]&65535)' % r
    return 'rg[%s]' % r


def SETREG(W, r, v):
    if W == 8:
        return 'SET8(%s,%s)' % (r, v)
    if W == 16:
        return 'SET16(%s,%s)' % (r, v)
    return 'rg[%s]=%s;' % (r, v)


def RDM(W):
    return 'Rd%d(eaSeg,eaOff)' % W


def WRM(W, v):
    return 'Wr%d(eaSeg,eaOff,%s);' % (W, v)


def RM(W, dst='v'):
    """the r/m operand of ModR/M byte m into dst"""
    return 'if(m>=192)%s=%s; else { DecodeEA(m) %s=%s; CHKB } ' % (dst, REG(W, 'm&7'), dst, RDM(W))


def IMM(W, dst):
    if W == 8:
        return 'FB(%s) ' % dst
    if W == 16:
        return 'FW(%s) ' % dst
    return 'FD(%s) ' % dst


def SX8(x):
    return '((%s^128)-128)' % x


MASK = {8: '255', 16: '65535', 32: '-1'}

# ALU 00-3F
for k in range(8):
    base = k * 8

    def f0(W, k=k):
        return ('FB(m) r=(m>>3)&7; if(m>=192){ v=Alu(%d,%d,%s,%s); %s cT+=2; } else { DecodeEA(m) a=%s; CHKB v=Alu(%d,%d,a,%s); %s cT+=7; } '
                % (k, W, REG(W, 'm&7'), REG(W, 'r'), SETREG(W, 'm&7', 'v') if k != 7 else '', RDM(W), k, W, REG(W, 'r'),
                   WRM(W, 'v') if k != 7 else ''))

    def f2(W, k=k):
        return ('FB(m) r=(m>>3)&7; %s v=Alu(%d,%d,%s,v); %s cT+=2; '
                % (RM(W), k, W, REG(W, 'r'), SETREG(W, 'r', 'v') if k != 7 else ''))

    def f4(W, k=k):
        return '%s v=Alu(%d,%d,%s,a); %s cT+=2; ' % (IMM(W, 'a'), k, W, REG(W, '0'), SETREG(W, '0', 'v') if k != 7 else '')

    op(base, f0(8))
    opw(base + 1, f0)
    op(base + 2, f2(8))
    opw(base + 3, f2)
    op(base + 4, f4(8))
    opw(base + 5, f4)

# PUSH POP of ES CS SS DS
for o, s in ((0x06, 0), (0x0E, 1), (0x16, 2), (0x1E, 3)):
    op(o, 'PUSH16(sr[%d]) cT+=2; ' % s, 'PUSHS32(sr[%d]) cT+=2; ' % s)
for o, s in ((0x07, 0), (0x17, 2), (0x1F, 3)):
    tail = ' inhibit=1;' if s == 2 else ''
    op(o, 'POP16(v) if(LoadSeg(%d,v)!=0)break;%s cT+=7; ' % (s, tail),
       'POPS32(v) if(LoadSeg(%d,v)!=0)break;%s cT+=7; ' % (s, tail))

# prefixes
for o, s in ((0x26, 0), (0x2E, 1), (0x36, 2), (0x3E, 3), (0x64, 4), (0x65, 5)):
    op(o, 'ovr=%d; pfx=1; ' % s)
op(0x66, 'osz=dsz^1; pfx=1; ')
op(0x67, 'asz=dsz^1; pfx=1; ')
op(0xF0, 'lck=1; pfx=1; ')
op(0xF2, 'rep=0xF2; pfx=1; ')
op(0xF3, 'rep=0xF3; pfx=1; ')
# the prefixes make an instruction too long: #GP
for o in (0x26, 0x2E, 0x36, 0x3E, 0x64, 0x65, 0x66, 0x67, 0xF0, 0xF2, 0xF3):
    for z in (0, 1):
        CASES[(o, z)] += 'if(ULT(14,ip-cpuIP)){ faultN=13; faultE=0; pfx=0; } '

for o in (0x27, 0x2F, 0x37, 0x3F):
    op(o, 'Bcd(%d,0); cT+=4; ' % o)

for r in range(8):
    opw(0x40 + r, lambda W, r=r: 'v=IncDec(%d,%s,1); %s cT+=2; ' % (W, REG(W, str(r)), SETREG(W, str(r), 'v')))
    opw(0x48 + r, lambda W, r=r: 'v=IncDec(%d,%s,-1); %s cT+=2; ' % (W, REG(W, str(r)), SETREG(W, str(r), 'v')))
    op(0x50 + r, 'PUSH16(rg[%d]) cT+=2; ' % r, 'PUSH32(rg[%d]) cT+=2; ' % r)
    op(0x58 + r, 'POP16(v) SET16(%d,v) cT+=4; ' % r, 'POP32(v) rg[%d]=v; cT+=4; ' % r)

op(0x60, 'Pusha(); ')
op(0x61, 'Popa(); ')
op(0x62, 'FB(m) Bound(m); ')
op(0x63, 'FB(m) Arpl(m); ')
op(0x68, 'FW(v) PUSH16(v) cT+=2; ', 'FD(v) PUSH32(v) cT+=2; ')
op(0x6A, 'FB(v) PUSH16(%s) cT+=2; ' % SX8('v'), 'FB(v) PUSH32(%s) cT+=2; ' % SX8('v'))
opw(0x69, lambda W: 'FB(m) r=(m>>3)&7; %s %s v=Imul2(%d,v,a); %s ' % (RM(W), IMM(W, 'a'), W, SETREG(W, 'r', 'v')))
opw(0x6B, lambda W: 'FB(m) r=(m>>3)&7; %s FB(a) v=Imul2(%d,v,%s&%s); %s ' % (RM(W), W, SX8('a'), MASK[W], SETREG(W, 'r', 'v')))
for o in (0x6C, 0x6D, 0x6E, 0x6F):
    op(o, 'StringIO(%d); ' % o)
for c in range(16):
    op(0x70 + c, 'FB(a) cT+=3; if(Cond(%d)!=0){ JUMP(ip+%s) cT+=4; } ' % (c, SX8('a')))

# group 1
def grp1(W, o):
    imm = IMM(W, 'a') if o != 0x83 else 'FB(a) a=%s&%s; ' % (SX8('a'), MASK[W])
    return ('FB(m) k=(m>>3)&7; if(m>=192){ %s v=Alu(k,%d,%s,a); if(k!=7){ %s } cT+=2; } else { DecodeEA(m) %s v=%s; CHKB v=Alu(k,%d,v,a); if(k!=7){ %s } cT+=7; } '
            % (imm, W, REG(W, 'm&7'), SETREG(W, 'm&7', 'v'), imm, RDM(W), W, WRM(W, 'v')))
op(0x80, grp1(8, 0x80))
op(0x82, grp1(8, 0x80))
opw(0x81, lambda W: grp1(W, 0x81))
opw(0x83, lambda W: grp1(W, 0x83))

op(0x84, 'FB(m) %s Alu(4,8,v,%s); cT+=2; ' % (RM(8), REG(8, '(m>>3)&7')))
opw(0x85, lambda W: 'FB(m) %s Alu(4,%d,v,%s); cT+=2; ' % (RM(W), W, REG(W, '(m>>3)&7')))
opw(0x87, lambda W: 'FB(m) r=(m>>3)&7; if(m>=192){ v=%s; %s %s } else { DecodeEA(m) v=%s; CHKB %s CHKB %s } cT+=3; '
    % (REG(W, 'm&7'), SETREG(W, 'm&7', REG(W, 'r')), SETREG(W, 'r', 'v'), RDM(W), WRM(W, REG(W, 'r')), SETREG(W, 'r', 'v')))
op(0x86, 'FB(m) r=(m>>3)&7; if(m>=192){ v=%s; %s %s } else { DecodeEA(m) v=%s; CHKB %s CHKB %s } cT+=3; '
    % (REG(8, 'm&7'), SETREG(8, 'm&7', REG(8, 'r')), SETREG(8, 'r', 'v'), RDM(8), WRM(8, REG(8, 'r')), SETREG(8, 'r', 'v')))
op(0x88, 'FB(m) v=%s; if(m>=192){ %s } else { DecodeEA(m) %s } cT+=2; ' % (REG(8, '(m>>3)&7'), SETREG(8, 'm&7', 'v'), WRM(8, 'v')))
opw(0x89, lambda W: 'FB(m) v=%s; if(m>=192){ %s } else { DecodeEA(m) %s } cT+=2; ' % (REG(W, '(m>>3)&7'), SETREG(W, 'm&7', 'v'), WRM(W, 'v')))
op(0x8A, 'FB(m) %s %s cT+=2; ' % (RM(8), SETREG(8, '(m>>3)&7', 'v')))
opw(0x8B, lambda W: 'FB(m) %s %s cT+=2; ' % (RM(W), SETREG(W, '(m>>3)&7', 'v')))
# MOV r/m,Sreg: a register gets the selector (32 bit: zero extended), memory a word
op(0x8C, 'FB(m) k=(m>>3)&7; if(k>5){ faultN=6; break; } v=sr[k]; if(m>=192){ SET16(m&7,v) } else { DecodeEA(m) Wr16(eaSeg,eaOff,v); } cT+=2; ',
   'FB(m) k=(m>>3)&7; if(k>5){ faultN=6; break; } v=sr[k]; if(m>=192){ rg[m&7]=v; } else { DecodeEA(m) Wr16(eaSeg,eaOff,v); } cT+=2; ')
op(0x8D, 'FB(m) if(m>=192){ faultN=6; break; } DecodeEA(m) SET16((m>>3)&7,eaOff) cT+=2; ',
   'FB(m) if(m>=192){ faultN=6; break; } DecodeEA(m) rg[(m>>3)&7]=eaOff; cT+=2; ')
op(0x8E, 'FB(m) k=(m>>3)&7; if((k==1)|(k>5)){ faultN=6; break; } %s if(LoadSeg(k,v)!=0)break; if(k==2)inhibit=1; cT+=2; ' % RM(16))
# POP r/m: the address after ESP moved
op(0x8F, 'FB(m) if((m&0x38)!=0){ faultN=6; break; } POP16(v) if(m>=192){ SET16(m&7,v) } else { DecodeEA(m) Wr16(eaSeg,eaOff,v); } cT+=5; ',
   'FB(m) if((m&0x38)!=0){ faultN=6; break; } POP32(v) if(m>=192){ rg[m&7]=v; } else { DecodeEA(m) Wr32(eaSeg,eaOff,v); } cT+=5; ')
op(0x90, 'cT+=3; ')
for r in range(1, 8):
    opw(0x90 + r, lambda W, r=r: 'v=%s; %s %s cT+=3; ' % (REG(W, '0'), SETREG(W, '0', REG(W, str(r))), SETREG(W, str(r), 'v')))
op(0x98, 'SET16(0,%s) cT+=3; ' % SX8('(rg[0]&255)'), 'rg[0]=((rg[0]&65535)^32768)-32768; cT+=3; ')
op(0x99, 'SET16(2,(rg[0]<<16)>>31) cT+=2; ', 'rg[2]=rg[0]>>31; cT+=2; ')
op(0x9A, 'FW(a) FW(b) FarJump(b,a,1,ip); cT+=17; ', 'FD(a) FW(b) FarJump(b,a,1,ip); cT+=17; ')
op(0x9B, 'if((cr0&0xA)==0xA){ faultN=7; break; } cT+=3; ')
# PUSHF POPF: in virtual 8086 mode IOPL 3 only
op(0x9C, 'if((v86!=0)&(((fl>>12)&3)<3)){ faultN=13; faultE=0; break; } PUSH16(fl) cT+=4; ',
   'if((v86!=0)&(((fl>>12)&3)<3)){ faultN=13; faultE=0; break; } PUSH32(fl&0xFFFF) cT+=4; ')
op(0x9D, 'if((v86!=0)&(((fl>>12)&3)<3)){ faultN=13; faultE=0; break; } POP16(v) SetFlags(v|(fl&-65536),0); cT+=5; ',
   'if((v86!=0)&(((fl>>12)&3)<3)){ faultN=13; faultE=0; break; } POP32(v) SetFlags(v,1); cT+=5; ')
op(0x9E, 'fl=(fl&~0xD5)|((rg[0]>>8)&0xD5); cT+=3; ')
op(0x9F, 'SET8(4,(fl&0xD5)|2) cT+=2; ')

def moffs(W, wr):
    s = 'if(asz!=0){ FD(eaOff) } else { FW(eaOff) } eaSeg=3; if(ovr>=0)eaSeg=ovr; '
    if wr:
        return s + WRM(W, REG(W, '0')) + ' cT+=2; '
    return s + 'v=%s; CHKB %s cT+=4; ' % (RDM(W), SETREG(W, '0', 'v'))
op(0xA0, moffs(8, 0))
opw(0xA1, lambda W: moffs(W, 0))
op(0xA2, moffs(8, 1))
opw(0xA3, lambda W: moffs(W, 1))
for o in (0xA4, 0xA5, 0xA6, 0xA7, 0xAA, 0xAB, 0xAC, 0xAD, 0xAE, 0xAF):
    op(o, 'StringOp(%d); ' % o)
op(0xA8, 'FB(a) Alu(4,8,rg[0]&255,a); cT+=2; ')
opw(0xA9, lambda W: '%s Alu(4,%d,%s,a); cT+=2; ' % (IMM(W, 'a'), W, REG(W, '0')))
for r in range(8):
    op(0xB0 + r, 'FB(v) %s cT+=2; ' % SETREG(8, str(r), 'v'))
    opw(0xB8 + r, lambda W, r=r: '%s %s cT+=2; ' % (IMM(W, 'v'), SETREG(W, str(r), 'v')))

# shifts: C0 C1 (by an immediate), D0 D1 (by 1), D2 D3 (by CL)
def shift(W, cnt):
    if cnt == 'i':
        c = 'FB(n) n=n&31; '
    elif cnt == '1':
        c = 'n=1; '
    else:
        c = 'n=rg[1]&31; '
    return ('FB(m) k=(m>>3)&7; if(m>=192){ %s v=Shift(k,%d,%s,n); %s cT+=3; } else { DecodeEA(m) %s v=%s; CHKB v=Shift(k,%d,v,n); %s cT+=7; } '
            % (c, W, REG(W, 'm&7'), SETREG(W, 'm&7', 'v'), c, RDM(W), W, WRM(W, 'v')))
op(0xC0, shift(8, 'i'))
opw(0xC1, lambda W: shift(W, 'i'))
op(0xD0, shift(8, '1'))
opw(0xD1, lambda W: shift(W, '1'))
op(0xD2, shift(8, 'c'))
opw(0xD3, lambda W: shift(W, 'c'))

op(0xC2, 'FW(n) POP16(v) JUMP(v) rg[4]=(rg[4]&~smask)|((rg[4]+n)&smask); cT+=10; ',
   'FW(n) POP32(v) JUMP(v) rg[4]=(rg[4]&~smask)|((rg[4]+n)&smask); cT+=10; ')
op(0xC3, 'POP16(v) JUMP(v) cT+=10; ', 'POP32(v) JUMP(v) cT+=10; ')

def lxs(W, s):
    return ('FB(m) if(m>=192){ faultN=6; break; } DecodeEA(m) a=%s; b=Rd16(eaSeg,(eaOff+%d)&(asz*-65536|65535)); CHKB if(LoadSeg(%d,b)!=0)break; %s cT+=7; '
            % (RDM(W), W // 8, s, SETREG(W, '(m>>3)&7', 'a')))
opw(0xC4, lambda W: lxs(W, 0))
opw(0xC5, lambda W: lxs(W, 3))
op(0xC6, 'FB(m) if((m&0x38)!=0){ faultN=6; break; } if(m>=192){ FB(v) %s } else { DecodeEA(m) FB(v) %s } cT+=2; ' % (SETREG(8, 'm&7', 'v'), WRM(8, 'v')))
opw(0xC7, lambda W: 'FB(m) if((m&0x38)!=0){ faultN=6; break; } if(m>=192){ %s %s } else { DecodeEA(m) %s %s } cT+=2; ' % (IMM(W, 'v'), SETREG(W, 'm&7', 'v'), IMM(W, 'v'), WRM(W, 'v')))
op(0xC8, 'FW(a) FB(b) Enter(a,b); ')
op(0xC9, 'a=rg[5]&smask; v=%s; CHKB %s rg[4]=(rg[4]&~smask)|((a+%s)&smask); cT+=4; ' % ('Rd16(2,a)', 'SET16(5,v)', '2'),
   'a=rg[5]&smask; v=Rd32(2,a); CHKB rg[5]=v; rg[4]=(rg[4]&~smask)|((a+4)&smask); cT+=4; ')
op(0xCA, 'FW(n) FarRet(n); ')
op(0xCB, 'FarRet(0); ')
# INT3, INT n, INTO, INT1: the handler starts with TF clear and no single
# step trap is taken in it (the trap resumes with the IRET)
op(0xCC, 'SoftInt(3,ip); slow=0; cT+=33; ')
op(0xCD, 'FB(n) SoftInt(n,ip); slow=0; cT+=37; ')
op(0xCE, 'if((fl&OF)!=0){ Interrupt(4,-1,1,ip); slow=0; cT+=35; } cT+=3; ')
op(0xCF, 'Iret(); ')
op(0xD4, 'FB(a) if(Bcd(0xD4,a)!=0){ faultN=0; break; } ')
op(0xD5, 'FB(a) Bcd(0xD5,a); ')
op(0xD6, 'if((fl&CF)!=0)SET8(0,255) else SET8(0,0) cT+=2; ')
op(0xD7, 'a=3; if(ovr>=0)a=ovr; v=Rd8(a,(rg[3]+(rg[0]&255))&(asz*-65536|65535)); CHKB SET8(0,v) cT+=5; ')
# the coprocessor's: EM (or TS) set: #NM; without one they do nothing
for o in range(0xD8, 0xE0):
    op(o, 'FB(m) if((cr0&0xC)!=0){ faultN=7; break; } if(m<192){ DecodeEA(m) } FPUESC(%d,m) cT+=2; ' % o)
def loopc(cc):
    return ('FB(a) if(asz!=0){ rg[1]=rg[1]-1; t=rg[1]; } else { t=(rg[1]-1)&65535; SET16(1,t) } cT+=11; if((t!=0)%s){ JUMP(ip+%s) cT+=2; } '
            % (cc, SX8('a')))
op(0xE0, loopc('&((fl&ZF)==0)'))
op(0xE1, loopc('&((fl&ZF)!=0)'))
op(0xE2, loopc(''))
op(0xE3, 'FB(a) t=rg[1]; if(asz==0)t=t&65535; cT+=5; if(t==0){ JUMP(ip+%s) cT+=4; } ' % SX8('a'))
op(0xE4, 'FB(a) if(IoChk(a,1)!=0)break; SET8(0,CpuIn(a)) cT+=12; ')
op(0xE5, 'FB(a) if(IoChk(a,2)!=0)break; SET16(0,PortRd(a,2)) cT+=12; ', 'FB(a) if(IoChk(a,4)!=0)break; rg[0]=PortRd(a,4); cT+=12; ')
op(0xE6, 'FB(a) if(IoChk(a,1)!=0)break; CpuOut(a,rg[0]); cT+=10; ')
op(0xE7, 'FB(a) if(IoChk(a,2)!=0)break; PortWr(a,rg[0],2); cT+=10; ', 'FB(a) if(IoChk(a,4)!=0)break; PortWr(a,rg[0],4); cT+=10; ')
op(0xE8, 'FW(a) v=(ip+a)&65535; if(ULT(sl[1],v)){ faultN=13; faultE=0; break; } PUSH16(ip) ip=v; cT+=7; ',
   'FD(a) v=ip+a; if(ULT(sl[1],v)){ faultN=13; faultE=0; break; } PUSH32(ip) ip=v; cT+=7; ')
op(0xE9, 'FW(a) JUMP(ip+a) cT+=7; ', 'FD(a) JUMP(ip+a) cT+=7; ')
op(0xEA, 'FW(a) FW(b) FarJump(b,a,0,ip); ', 'FD(a) FW(b) FarJump(b,a,0,ip); ')
op(0xEB, 'FB(a) JUMP(ip+%s) cT+=7; ' % SX8('a'))
op(0xEC, 'a=rg[2]&65535; if(IoChk(a,1)!=0)break; SET8(0,CpuIn(a)) cT+=13; ')
op(0xED, 'a=rg[2]&65535; if(IoChk(a,2)!=0)break; SET16(0,PortRd(a,2)) cT+=13; ',
   'a=rg[2]&65535; if(IoChk(a,4)!=0)break; rg[0]=PortRd(a,4); cT+=13; ')
op(0xEE, 'a=rg[2]&65535; if(IoChk(a,1)!=0)break; CpuOut(a,rg[0]); cT+=11; ')
op(0xEF, 'a=rg[2]&65535; if(IoChk(a,2)!=0)break; PortWr(a,rg[0],2); cT+=11; ',
   'a=rg[2]&65535; if(IoChk(a,4)!=0)break; PortWr(a,rg[0],4); cT+=11; ')
op(0xF1, 'Interrupt(1,-1,0,ip); slow=0; cT+=33; ')
op(0xF4, 'if((pe!=0)&(cpl!=0)){ faultN=13; faultE=0; break; } halted=1; cT+=5; ')
op(0xF5, 'fl=fl^CF; cT+=2; ')

# group 3
def grp3(W):
    return ('FB(m) k=(m>>3)&7; %s if(k<2){ %s Alu(4,%d,v,a); cT+=2; } '
            'else if(k==2){ v=~v; if(m>=192){ %s } else { %s } cT+=2; } '
            'else if(k==3){ v=Alu(5,%d,0,v); if(m>=192){ %s } else { %s } cT+=2; } '
            'else if(MulDiv(k,%d,v)!=0){ faultN=0; break; } '
            % (RM(W), IMM(W, 'a'), W, SETREG(W, 'm&7', 'v'), WRM(W, 'v'), W, SETREG(W, 'm&7', 'v'), WRM(W, 'v'), W))
op(0xF6, grp3(8))
opw(0xF7, grp3)
op(0xF8, 'fl=fl&~CF; cT+=2; ')
op(0xF9, 'fl=fl|CF; cT+=2; ')
IOPLCHK = 'if(pe!=0){ if((v86!=0)|(cpl>((fl>>12)&3))){ if((v86==0)|(((fl>>12)&3)<3)){ faultN=13; faultE=0; break; } } } '
op(0xFA, IOPLCHK + 'fl=fl&~IFL; cT+=3; ')
op(0xFB, IOPLCHK + 'if((fl&IFL)==0)inhibit=1; fl=fl|IFL; cT+=3; ')
op(0xFC, 'fl=fl&~DF; cT+=2; ')
op(0xFD, 'fl=fl|DF; cT+=2; ')
op(0xFE, 'FB(m) k=(m>>3)&7; if(k>1){ faultN=6; break; } %s v=IncDec(8,v,1-2*k); if(m>=192){ %s } else { %s } cT+=2; '
   % (RM(8), SETREG(8, 'm&7', 'v'), WRM(8, 'v')))

def grp5(W):
    n = W // 8
    push = 'PUSH16' if W == 16 else 'PUSH32'
    return ('FB(m) k=(m>>3)&7; if(k==7){ faultN=6; break; } '
            'if((k==3)|(k==5)){ if(m>=192){ faultN=6; break; } DecodeEA(m) a=%s; b=Rd16(eaSeg,(eaOff+%d)&(asz*-65536|65535)); CHKB FarJump(b,a,k==3,ip); cT+=20; break; } '
            '%s '
            'if(k<2){ v=IncDec(%d,v,1-2*k); if(m>=192){ %s } else { %s } cT+=2; } '
            'else if(k==2){ %sif(ULT(sl[1],v)){ faultN=13; faultE=0; break; } %s(ip) ip=v; cT+=7; } '
            'else if(k==4){ JUMP(v) cT+=7; } '
            'else { %s(v) cT+=5; } '
            % (RDM(W), n, RM(W), W, SETREG(W, 'm&7', 'v'), WRM(W, 'v'),
               'v=v&65535; ' if W == 16 else '', push, push))
opw(0xFF, grp5)


# ---------------------------------------------------------------- 0F xx

T = CASES0F
op(0x00, 'FB(m) Op0F00(m); ', tab=T)
op(0x01, 'FB(m) Op0F01(m); ', tab=T)
op(0x02, 'FB(m) LarLsl(2,m); ', tab=T)
op(0x03, 'FB(m) LarLsl(3,m); ', tab=T)
op(0x06, 'if((pe!=0)&(cpl!=0)){ faultN=13; faultE=0; break; } cr0=cr0&~8; cT+=5; ', tab=T)
CPL0 = 'if((pe!=0)&((cpl!=0)|(v86!=0))){ faultN=13; faultE=0; break; } '
# MOV r32,CRn DRn TRn and back (the r/m is a register whatever the mod)
op(0x20, 'FB(m) ' + CPL0 + 'k=(m>>3)&7; if((k==1)|(k>3)){ faultN=6; break; } rg[m&7]=GetCr(k); cT+=6; ', tab=T)
op(0x21, 'FB(m) ' + CPL0 + 'rg[m&7]=dr[(m>>3)&7]; cT+=22; ', tab=T)
op(0x22, 'FB(m) ' + CPL0 + 'k=(m>>3)&7; if((k==1)|(k>3)){ faultN=6; break; } SetCr(k,rg[m&7]); cT+=10; ', tab=T)
op(0x23, 'FB(m) ' + CPL0 + 'dr[(m>>3)&7]=rg[m&7]; cT+=22; ', tab=T)
op(0x24, 'FB(m) ' + CPL0 + 'k=(m>>3)&7; if(k<6){ faultN=6; break; } if(k==6)rg[m&7]=tr6; else rg[m&7]=tr7; cT+=12; ', tab=T)
op(0x26, 'FB(m) ' + CPL0 + 'k=(m>>3)&7; if(k<6){ faultN=6; break; } if(k==6)tr6=rg[m&7]; else tr7=rg[m&7]; cT+=12; ', tab=T)
for c in range(16):
    op(0x80 + c, 'FW(a) cT+=3; if(Cond(%d)!=0){ JUMP(ip+((a^32768)-32768)) cT+=4; } ' % c,
       'FD(a) cT+=3; if(Cond(%d)!=0){ JUMP(ip+a) cT+=4; } ' % c, tab=T)
    op(0x90 + c, 'FB(m) v=Cond(%d); if(m>=192){ SET8(m&7,v) } else { DecodeEA(m) Wr8(eaSeg,eaOff,v); } cT+=4; ' % c, tab=T)
op(0xA0, 'PUSH16(sr[4]) cT+=2; ', 'PUSHS32(sr[4]) cT+=2; ', tab=T)
op(0xA1, 'POP16(v) if(LoadSeg(4,v)!=0)break; cT+=7; ', 'POPS32(v) if(LoadSeg(4,v)!=0)break; cT+=7; ', tab=T)
op(0xA8, 'PUSH16(sr[5]) cT+=2; ', 'PUSHS32(sr[5]) cT+=2; ', tab=T)
op(0xA9, 'POP16(v) if(LoadSeg(5,v)!=0)break; cT+=7; ', 'POPS32(v) if(LoadSeg(5,v)!=0)break; cT+=7; ', tab=T)


# BT BTS BTR BTC (k 0-3): a register's bit offset reaches past the operand
def bt(W, k, imm):
    sh = 4 if W == 16 else 5
    if imm:
        idx = 'FB(n) n=n&%d; ' % (W - 1)
        addr = ''
    else:
        idx = 'n=%s; ' % REG(W, '(m>>3)&7')
        sx = '((n^32768)-32768)' if W == 16 else 'n'
        addr = 'eaOff=(eaOff+((%s>>%d)*%d))&(asz*-65536|65535); n=n&%d; ' % (sx, sh, W // 8, W - 1)
    if k == 0:
        new = ''
    elif k == 1:
        new = 'v=v|(1<<n); '
    elif k == 2:
        new = 'v=v&~(1<<n); '
    else:
        new = 'v=v^(1<<n); '
    wr = ''
    if k != 0:
        wr = 'if(m>=192){ %s } else { %s } ' % (SETREG(W, 'm&7', 'v'), WRM(W, 'v'))
    return ('if(m>=192){ %s n=n&%d; v=%s; } else { DecodeEA(m) %s %s v=%s; CHKB } fl=(fl&~CF)|((v>>n)&1); %s%s cT+=6; '
            % (idx, W - 1, REG(W, 'm&7'), idx, addr, RDM(W), new, wr))


for k, o in ((0, 0xA3), (1, 0xAB), (2, 0xB3), (3, 0xBB)):
    opw(o, lambda W, k=k: 'FB(m) ' + bt(W, k, 0), tab=T)
op(0xBA, 'FB(m) k=(m>>3)&7; if(k<4){ faultN=6; break; } ' + ' '.join(
    'if(k==%d){ %s } ' % (k + 4, bt(16, k, 1)) for k in range(4)),
   'FB(m) k=(m>>3)&7; if(k<4){ faultN=6; break; } ' + ' '.join(
    'if(k==%d){ %s } ' % (k + 4, bt(32, k, 1)) for k in range(4)), tab=T)


def shxd(W, k, cl):
    c = 'n=rg[1]&31; ' if cl else 'FB(n) n=n&31; '
    return ('FB(m) r=(m>>3)&7; if(m>=192){ %s v=Shxd(%d,%d,%s,%s,n); %s } else { DecodeEA(m) %s v=%s; CHKB v=Shxd(%d,%d,v,%s,n); %s } '
            % (c, k, W, REG(W, 'm&7'), REG(W, 'r'), SETREG(W, 'm&7', 'v'), c, RDM(W), k, W, REG(W, 'r'), WRM(W, 'v')))


opw(0xA4, lambda W: shxd(W, 0, 0), tab=T)
opw(0xA5, lambda W: shxd(W, 0, 1), tab=T)
opw(0xAC, lambda W: shxd(W, 1, 0), tab=T)
opw(0xAD, lambda W: shxd(W, 1, 1), tab=T)
opw(0xAF, lambda W: 'FB(m) r=(m>>3)&7; %s v=Imul2(%d,%s,v); %s ' % (RM(W), W, REG(W, 'r'), SETREG(W, 'r', 'v')), tab=T)
opw(0xB2, lambda W: lxs(W, 2) + 'inhibit=1; ', tab=T)
opw(0xB4, lambda W: lxs(W, 4), tab=T)
opw(0xB5, lambda W: lxs(W, 5), tab=T)
opw(0xB6, lambda W: 'FB(m) %s %s cT+=3; ' % (RM(8), SETREG(W, '(m>>3)&7', 'v')), tab=T)
opw(0xB7, lambda W: 'FB(m) %s %s cT+=3; ' % (RM(16), SETREG(W, '(m>>3)&7', 'v')), tab=T)
opw(0xBE, lambda W: 'FB(m) %s v=%s; %s cT+=3; ' % (RM(8), SX8('v'), SETREG(W, '(m>>3)&7', 'v')), tab=T)
opw(0xBF, lambda W: 'FB(m) %s v=(v^32768)-32768; %s cT+=3; ' % (RM(16), SETREG(W, '(m>>3)&7', 'v')), tab=T)
# BSF BSR: the destination stays when the source is 0
opw(0xBC, lambda W: 'FB(m) %s v=Bsx(0,v); if(v>=0){ %s } ' % (RM(W), SETREG(W, '(m>>3)&7', 'v')), tab=T)
opw(0xBD, lambda W: 'FB(m) %s v=Bsx(1,v); if(v>=0){ %s } ' % (RM(W), SETREG(W, '(m>>3)&7', 'v')), tab=T)


def emit_switch(tab, indent):
    out = []
    ops = sorted(set(o for o, z in tab))
    for o in ops:
        c16 = tab[(o, 0)]
        c32 = tab[(o, 1)]
        if c16 == c32:
            out.append('%scase 0x%02X: case 0x1%02X: %sbreak;\n' % (indent, o, o, c16))
        else:
            out.append('%scase 0x%02X: %sbreak;\n' % (indent, o, c16))
            out.append('%scase 0x1%02X: %sbreak;\n' % (indent, o, c32))
    return ''.join(out)


op(0x0F, 'FB(op) switch(op|(osz<<8)){\n' + emit_switch(CASES0F, '            ')
   + '            default: faultN=6; break; } ')

w(r"""
#ifdef FPU
#define FPUESC(o,m) FpuEsc(o,m);
#else
#define FPUESC(o,m)
#endif
""")
w(LOOPHEAD)
w(emit_switch(CASES, '            '))
w('            default: faultN=6; break;\n')
w(LOOPTAIL)

missing = [hex(i) for i in range(256) if (i, 0) not in CASES]
sys.stderr.write('one byte opcodes left #UD: %s\n' % ' '.join(missing))

print('// cpu386.h - the 80386 CPU core of the AT emulator pcat386.cpp.')
print('// GENERATED by gen_386.py - edit the generator, not this file.')
print(''.join(OUT))
