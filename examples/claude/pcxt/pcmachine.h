// pcmachine.h - the IBM PC/XT motherboard: memory, the 8259 interrupt
// controller, the 8253 timer, the 8255 PPI (keyboard and switches), the
// 8237 DMA controller and the I/O port map. The CPU is cpu8088.h; the
// floppy controller pcfdc.h, the CGA pcvideo.h, the VGA pcvga.h and
// pcvgabios.h, the speaker pcsound.h.
//
// With PCAT defined, the AT's (pcat286.cpp): 24 address lines with the A20
// gate and 3M of extended memory, a second 8259 on IRQ 2, and the AT's
// keyboard path; its 8042, CMOS clock and BIOS extension are pcat.h.
//
// Time is the CPU's clock count cT within the current frame (one CGA frame,
// 262 lines of 304 cycles at 4.77 MHz); at the end of each frame every
// time stamp is moved back by a frame, so the numbers stay small.

#define CPU_HZ 4772727
#define LINE_T 304             // 912 dots of 14.318 MHz
#define FRAME_T 79648          // 262 lines: 59.92 frames a second
#define NEVER 1000000000
#define RAM_TOP 655360         // 640K

#ifdef CPU386
// 16M: 640K, the adapters' 384K, 15M of extended memory at 100000h; the
// 386's 32 address lines cut to the AT's 24, and A20 by its gate (amask)
#define PMODE
#define FPU
#define AMASK amask
#define EXT_TOP 0x1000000
#define MEMSIZE 0x1000000
#define RAMLO RAM_TOP
int mem[16777220];
int amask=0xFFFFFF;
#endif
// (no #else nested in a skipped #ifdef: Scinc's preprocessor would take it)
#ifndef CPU386
#ifdef PCAT
// 4M: 640K, the adapters' 384K, 3M of extended memory at 100000h. The
// 24 address lines are cut to 22 (the memory there is), and A20 by its
// gate (amask)
#define PMODE
#define FPU
#define AMASK amask
#define EXT_TOP 0x400000
int mem[4194304];
int amask=0x2FFFFF;
#endif
#ifndef PCAT
int mem[1048576];
#endif
#endif

int vgaOn=1;                // the video card: the VGA (1) or the CGA (0)
int cgaDirty[512];          // the CGA's memory written, in 32 byte blocks

void VgaWrite(int a, int v);
int VgaRead(int a);

// memory: RAM below 640K; the VGA's window at A0000-BFFFF (its planes, in
// pcvga.h) or the CGA's 16K at B8000 (seen twice, to BFFFF); the VGA's ROM
// at C0000, the BIOS ROM at FE000; everything else reads FF and ignores
// writes. The CPU reads data in A0000-BFFFF through BusRd.
#define RD(a) mem[a]
#ifdef PCAT
#define WR(a,v) { int wa_=(a); if(wa_<RAM_TOP) mem[wa_]=(v); else if(wa_<0xC0000) { if(vgaOn!=0) VgaWrite(wa_,v); else if(wa_>=0xB8000) { int wo_=wa_&0x3FFF; mem[0xB8000+wo_]=(v); mem[0xBC000+wo_]=(v); cgaDirty[wo_>>5]=1; } } else if(wa_>=0x100000) mem[wa_]=(v); }
// a word read fast: conventional or extended memory
#define RAMFAST(a) (((a)<0x9FFFF)|(((a)>=0x100000)&((a)<EXT_TOP-1)))
#else
#define WR(a,v) { int wa_=(a); if(wa_<RAM_TOP) mem[wa_]=(v); else if(wa_<0xC0000) { if(vgaOn!=0) VgaWrite(wa_,v); else if(wa_>=0xB8000) { int wo_=wa_&0x3FFF; mem[0xB8000+wo_]=(v); mem[0xBC000+wo_]=(v); cgaDirty[wo_>>5]=1; } } }
#endif

// a word, as two WR (one store each in RAM); WFAST: the word is in RAM,
// WRFAST16 stores it
#define WR16(a,v) { int w6_=(a); int w7_=(v); if(w6_<RAM_TOP-1){ mem[w6_]=w7_&255; mem[w6_+1]=w7_>>8; } else { WR(w6_,w7_&255) WR((w6_+1)&AMASK,w7_>>8) } }
#ifdef PCAT
#define WFAST(a) (((a)<RAM_TOP-1)|(((a)>=0x100000)&((a)<EXT_TOP-1)))
#else
#define WFAST(a) ((a)<RAM_TOP-1)
#endif
#define WRFAST16(a,v) { mem[a]=(v)&255; mem[(a)+1]=(v)>>8; }

int BusRd(int a)
{
    if(vgaOn!=0)return VgaRead(a);
    return mem[a];
}

int irqLine=0;              // the 8259 has a request for the CPU

int PortIn(int port);
void PortOut(int port, int v);
int PortInW(int port);
void PortOutW(int port, int v);
int IrqAck();

#ifdef CPU386
#include "cpu386.h"
// the guest's linear address la as a physical one, for the BIOS's own
// handlers (they run in real or virtual 8086 mode: the latter may page)
int LinPhys(int la, int wr)
{
    if(pg==0)return la&amask;
    int f=faultN;
    int e=faultE;
    int c2=cr2;
    int u=usr;
    usr=0;
    int a=Xlat(la,wr);
    usr=u;
    faultN=f;
    faultE=e;
    cr2=c2;
    if(a<0)return la&amask;
    return a;
}
#define LIN(a,w) LinPhys(a,w)
// the BIOS's handlers see and set 16 bit registers: the top halves are
// put aside meanwhile
int regHi[8];
void RegsHiSave()
{
    for(int i=0;i<8;i++)
    {
        regHi[i]=rg[i]&-65536;
        rg[i]=rg[i]&65535;
    }
}
void RegsHiMerge()
{
    for(int i=0;i<8;i++)rg[i]=regHi[i]|(rg[i]&65535);
}
#else
#include "cpu8088.h"
#define LIN(a,w) ((a)&AMASK)
void RegsHiSave()
{
}
void RegsHiMerge()
{
}
#endif

#ifndef PCAT
// a triple fault: the XT has no protected mode
void CpuShutdown()
{
    CpuReset();
}
#endif

// a device event at time t: the running time slice ends there
void Wake(int t)
{
    if(t<tSlice)tSlice=t;
}

// ---------------------------------------------------------------- 8259 PIC
// The XT has one (PIC 0, ports 20h-21h); the AT a second (PIC 1, A0h-A1h,
// IRQ 8-15) whose output is the first's IRQ 2.

int picIrr[2];
int picIsr[2];
int picImr[2];
int picBase[2];
int picIcw[2];              // the next ICW expected (0 none, 2, 3, 4)
int picIcw4[2];             // ICW1 said an ICW4 follows
int picSngl[2];             // ICW1 said single (no ICW3)
int picAeoi[2];
int picReadIsr[2];          // OCW3: the even port reads the ISR (else IRR)
int picCas=0;               // the second has a request for the first (AT)

void PicReset()
{
    for(int p=0;p<2;p++)
    {
        picIrr[p]=0;
        picIsr[p]=0;
        picImr[p]=255;
        picBase[p]=8+p*0x68;
        picIcw[p]=0;
        picIcw4[p]=0;
        picSngl[p]=1;
        picAeoi[p]=0;
        picReadIsr[p]=0;
    }
    picCas=0;
}

// PIC p's request to give: the highest priority (lowest number) one
// requested and unmasked, above every one in service; -1 none
int PicBest(int p)
{
    int req=picIrr[p];
    if(p==0)req=req|(picCas<<2);
    req=req&~picImr[p];
    for(int i=0;i<8;i++)
    {
        int b=1<<i;
        if((picIsr[p]&b)!=0)return -1;
        if((req&b)!=0)return i;
    }
    return -1;
}

void PicUpdate()
{
#ifdef PCAT
    picCas=0;
    if(PicBest(1)>=0)picCas=1;
#endif
    irqLine=0;
    if(PicBest(0)>=0)irqLine=1;
}

// an edge on IRQ line n (8-15: the AT's second PIC)
void PicIrq(int n)
{
    if(n>=8)picIrr[1]=picIrr[1]|(1<<(n-8));
    else picIrr[0]=picIrr[0]|(1<<n);
    PicUpdate();
}

int IrqAck()
{
    int n=PicBest(0);
    if(n<0)return picBase[0]+7;            // spurious
#ifdef PCAT
    if(n==2)
    {
        // the second PIC's: it gives the vector
        if(picAeoi[0]==0)picIsr[0]=picIsr[0]|4;
        int m=PicBest(1);
        if(m<0)
        {
            PicUpdate();
            return picBase[1]+7;
        }
        picIrr[1]=picIrr[1]&~(1<<m);
        if(picAeoi[1]==0)picIsr[1]=picIsr[1]|(1<<m);
        PicUpdate();
        return picBase[1]+m;
    }
#endif
    picIrr[0]=picIrr[0]&~(1<<n);
    if(picAeoi[0]==0)picIsr[0]=picIsr[0]|(1<<n);
    PicUpdate();
    return picBase[0]+n;
}

void PicWrite(int p, int port, int v)
{
    if((port&1)==0)
    {
        if((v&16)!=0)
        {
            // ICW1
            picIcw4[p]=v&1;
            picSngl[p]=(v>>1)&1;
            picIcw[p]=2;
            picImr[p]=0;
            picIsr[p]=0;
            picIrr[p]=0;
            picReadIsr[p]=0;
        }
        else if((v&24)==0)
        {
            // OCW2: end of interrupt
            int k=(v>>5)&7;
            if(k==1)
            {
                for(int i=0;i<8;i++)
                {
                    if((picIsr[p]&(1<<i))!=0)
                    {
                        picIsr[p]=picIsr[p]&~(1<<i);
                        break;
                    }
                }
            }
            else if(k==3)picIsr[p]=picIsr[p]&~(1<<(v&7));
        }
        else
        {
            // OCW3
            if((v&2)!=0)picReadIsr[p]=v&1;
        }
    }
    else
    {
        if(picIcw[p]==2)
        {
            picBase[p]=v&0xF8;
            picIcw[p]=4;
            if(picSngl[p]==0)picIcw[p]=3;
            else if(picIcw4[p]==0)picIcw[p]=0;
        }
        else if(picIcw[p]==3)
        {
            picIcw[p]=4;
            if(picIcw4[p]==0)picIcw[p]=0;
        }
        else if(picIcw[p]==4)
        {
            picAeoi[p]=(v>>1)&1;
            picIcw[p]=0;
        }
        else picImr[p]=v;
    }
    PicUpdate();
}

int PicRead(int p, int port)
{
    if((port&1)!=0)return picImr[p];
    if(picReadIsr[p]!=0)return picIsr[p];
    return picIrr[p];
}

// ---------------------------------------------------------------- 8253 PIT
// Each counter counts at CPU_HZ/4. A counter that runs keeps the time it
// was (re)loaded (pitT, in CPU cycles); its count and output are worked out
// from the time since. Counter 0 is the system timer (IRQ 0), 1 the DRAM
// refresh, 2 the speaker (gated by port 61h bit 0).

int pitMode[3];
int pitAcc[3];              // access: 1 LSB, 2 MSB, 3 LSB then MSB
int pitN[3];                // the reload value, 1..65536
int pitT[3];                // when counting started
int pitRun[3];              // 0 waiting for a count, 1 counting, 2 paused (gate)
int pitPaused[3];           // the elapsed ticks when paused
int pitGate[3];
int pitLatch[3];            // -1 none, else the latched count
int pitRdHi[3];             // the next read gives the high byte
int pitWrHi[3];             // the next write is the high byte
int pitLo[3];               // the low byte written so far
int pitIrqAt=NEVER;         // the next rising edge of counter 0

void PitReset()
{
    for(int c=0;c<3;c++)
    {
        pitMode[c]=0;
        pitAcc[c]=3;
        pitN[c]=65536;
        pitT[c]=0;
        pitRun[c]=0;
        pitPaused[c]=0;
        pitGate[c]=1;
        pitLatch[c]=-1;
        pitRdHi[c]=0;
        pitWrHi[c]=0;
        pitLo[c]=0;
    }
    pitGate[2]=0;
    pitIrqAt=NEVER;
}

// ticks counted by counter c at CPU time t
int PitElapsed(int c, int t)
{
    if(pitRun[c]==0)return 0;
    if(pitRun[c]==2)return pitPaused[c];
    int e=(t-pitT[c])>>2;
    if(e<0)e=0;
    return e;
}

int PitCount(int c, int t)
{
    if(pitRun[c]==0)return pitN[c]&65535;
    int e=PitElapsed(c,t);
    int n=pitN[c];
    int m=pitMode[c];
    if(m==2)return n-(e%n);
    if(m==3)
    {
        int h=n>>1;
        if(h==0)h=1;
        return (n-2*(e%h))&65535;
    }
    return (n-e)&65535;
}

int PitOut(int c, int t)
{
    int m=pitMode[c];
    if(pitRun[c]==0)
    {
        if(m==0)return 0;
        return 1;
    }
    if(pitRun[c]==2)
    {
        if(m==2||m==3)return 1;
    }
    int e=PitElapsed(c,t);
    int n=pitN[c];
    if(m==0||m==1)
    {
        if(e>=n)return 1;
        return 0;
    }
    if(m==2)
    {
        if((e%n)==n-1)return 0;
        return 1;
    }
    if(m==3)
    {
        if((e%n)<((n+1)>>1))return 1;
        return 0;
    }
    if(e==n)return 0;
    return 1;
}

// the next rising edge of counter 0's output after now (an IRQ 0)
void PitSchedule()
{
    pitIrqAt=NEVER;
    if(pitRun[0]!=1)return;
    int e=PitElapsed(0,cT);
    int n=pitN[0];
    int m=pitMode[0];
    int at=-1;
    if(m==2||m==3)at=(e/n+1)*n;
    else if(m==0||m==1||m==4||m==5)
    {
        if(e<n)at=n;
    }
    if(at<0)return;
    pitIrqAt=pitT[0]+at*4;
    Wake(pitIrqAt);
}

void SpeakerChange();

void PitLoad(int c, int n)
{
    if(n==0)n=65536;
    if(pitMode[c]==3&&n==1)n=2;
    pitN[c]=n;
    pitT[c]=cT+4;
    if(pitGate[c]!=0||pitMode[c]==0||pitMode[c]==4)pitRun[c]=1;
    else
    {
        pitRun[c]=2;
        pitPaused[c]=0;
    }
    if(c==0)PitSchedule();
    if(c==2)SpeakerChange();
}

void PitWrite(int port, int v)
{
    int c=port&3;
    if(c==3)
    {
        c=(v>>6)&3;
        if(c==3)return;
        int acc=(v>>4)&3;
        if(acc==0)
        {
            if(pitLatch[c]<0)pitLatch[c]=PitCount(c,cT);
            return;
        }
        pitAcc[c]=acc;
        pitMode[c]=(v>>1)&7;
        if(pitMode[c]>5)pitMode[c]=pitMode[c]-4;
        pitRun[c]=0;
        pitWrHi[c]=0;
        pitRdHi[c]=0;
        pitLatch[c]=-1;
        if(c==0)PitSchedule();
        if(c==2)SpeakerChange();
        return;
    }
    if(pitAcc[c]==1)PitLoad(c,v);
    else if(pitAcc[c]==2)PitLoad(c,v<<8);
    else
    {
        if(pitWrHi[c]==0)
        {
            pitLo[c]=v;
            pitWrHi[c]=1;
            if(pitMode[c]==0)pitRun[c]=0;
        }
        else
        {
            pitWrHi[c]=0;
            PitLoad(c,pitLo[c]|(v<<8));
        }
    }
}

int PitRead(int port)
{
    int c=port&3;
    if(c==3)return 255;
    int v=pitLatch[c];
    if(v<0)v=PitCount(c,cT);
    int r=0;
    if(pitAcc[c]==1)
    {
        r=v&255;
        pitLatch[c]=-1;
    }
    else if(pitAcc[c]==2)
    {
        r=(v>>8)&255;
        pitLatch[c]=-1;
    }
    else if(pitRdHi[c]==0)
    {
        r=v&255;
        pitRdHi[c]=1;
        if(pitLatch[c]>=0)pitLatch[c]=v;
    }
    else
    {
        r=(v>>8)&255;
        pitRdHi[c]=0;
        pitLatch[c]=-1;
    }
    return r;
}

// counter 2's gate (port 61h bit 0): a rising edge restarts modes 1, 2, 3, 5
void PitGate2(int gate)
{
    if(gate==pitGate[2])return;
    int m=pitMode[2];
    if(gate==0)
    {
        if(pitRun[2]==1)
        {
            pitPaused[2]=PitElapsed(2,cT);
            pitRun[2]=2;
        }
    }
    else
    {
        if(pitRun[2]==2)
        {
            if(m==0||m==4)pitT[2]=cT-pitPaused[2]*4;
            else pitT[2]=cT+4;
            pitRun[2]=1;
        }
    }
    pitGate[2]=gate;
    SpeakerChange();
}

// keeps the start times near the present (called at the end of a frame,
// after every time stamp was moved back by FRAME_T)
void PitRebase()
{
    for(int c=0;c<3;c++)
    {
        int n=pitN[c];
        int m=pitMode[c];
        if(pitRun[c]!=1)continue;
        if(m==2||m==3)
        {
            while(pitT[c]<-n*4)pitT[c]+=n*4;
        }
        else
        {
            // one-shot modes: once long past, the count just wraps
            while(pitT[c]<-(n+65536)*4)pitT[c]+=65536*4;
        }
    }
}

// ---------------------------------------------------------------- keyboard
// The XT keyboard sends one scan code at a time on port 60h with IRQ 1;
// the BIOS acknowledges by pulsing port 61h bit 7. Port 61h bit 6 low
// holds the keyboard clock: released after that, the keyboard resets and
// sends AA.

int kbdQ[64];
int kbdHead=0;
int kbdTail=0;
int kbdData=0;              // the byte on port 60h
int kbdFull=0;              // a byte waits for the BIOS
int kbdAt=NEVER;            // when the next byte arrives
int ppiB=0;                 // port 61h

void KbdSchedule(int dt)
{
    if(kbdAt!=NEVER)return;
    kbdAt=cT+dt;
    Wake(kbdAt);
}

void KbdPush(int code)
{
    int n=(kbdTail+1)&63;
    if(n==kbdHead)return;
    kbdQ[kbdTail]=code;
    kbdTail=n;
    if(kbdFull==0)KbdSchedule(1000);
}

// a byte arrives (the event): if the BIOS took the last one and the clock
// runs
#ifdef PCAT
int KbcEvent();
#endif

void KbdEvent()
{
    kbdAt=NEVER;
    if(kbdFull!=0)return;
#ifdef PCAT
    // the 8042: its replies first; keys unless the keyboard is disabled
    if(KbcEvent()!=0)return;
#else
    if((ppiB&0xC0)!=0x40)return;
#endif
    if(kbdHead==kbdTail)return;
    kbdData=kbdQ[kbdHead];
    kbdHead=(kbdHead+1)&63;
    kbdFull=1;
    PicIrq(1);
}

// ---------------------------------------------------------------- 8255 PPI

int ppiSwLow=0x0D;          // SW1-1..4: IPL drive, no FPU, 256K on the board
int ppiSwHigh=0x04;         // SW1-5..8: EGA/VGA (0x06: CGA 80x25), two floppy drives

void PpiWriteB(int v)
{
    int old=ppiB;
    ppiB=v;
    if((v&128)!=0)
    {
        kbdFull=0;
        kbdData=0;
    }
    // the clock released after being held low: the keyboard resets
    if((old&64)==0)
    {
        if((v&64)!=0)
        {
            kbdHead=0;
            kbdTail=0;
            KbdPush(0xAA);
        }
    }
    // acknowledged and running: the next byte can come
    if((v&0xC0)==0x40)
    {
        if(kbdHead!=kbdTail)KbdSchedule(1000);
    }
    PitGate2(v&1);
    if(((old^v)&2)!=0)SpeakerChange();
}

int PpiReadC()
{
    int v=ppiSwLow;
    if((ppiB&8)!=0)v=ppiSwHigh;
    if(PitOut(2,cT)!=0)v=v|0x20;
    return v;
}

// ---------------------------------------------------------------- 8237 DMA

int dmaAddr[8];             // current address and count (4-7: the AT's
int dmaCount[8];            // second controller, of words)
int dmaBaseA[8];            // base (reloaded on auto-init)
int dmaBaseC[8];
int dmaModeR[8];
int dmaPage[8];
int dmaMask=15;
int dmaFlip=0;
int dmaStatus=0;
int dmaCmd=0;
#ifdef PCAT
int dma2Mask=15;            // the second controller's mask (channels 4-7),
int dma2Flip=0;             // flip-flop and status
int dma2Status=0;
#endif

void DmaReset()
{
    for(int i=0;i<8;i++)
    {
        dmaAddr[i]=0;
        dmaCount[i]=0;
        dmaBaseA[i]=0;
        dmaBaseC[i]=0;
        dmaModeR[i]=0;
        dmaPage[i]=0;
    }
    dmaMask=15;
    dmaFlip=0;
    dmaStatus=0;
    dmaCmd=0;
#ifdef PCAT
    dma2Mask=15;
    dma2Flip=0;
    dma2Status=0;
#endif
}

void SbDmaRead();

void DmaWrite(int port, int v)
{
    if(port<8)
    {
        int c=port>>1;
        if((port&1)==0)
        {
            if(dmaFlip==0)dmaBaseA[c]=(dmaBaseA[c]&0xFF00)|v;
            else dmaBaseA[c]=(dmaBaseA[c]&0xFF)|(v<<8);
            dmaAddr[c]=dmaBaseA[c];
        }
        else
        {
            if(dmaFlip==0)dmaBaseC[c]=(dmaBaseC[c]&0xFF00)|v;
            else dmaBaseC[c]=(dmaBaseC[c]&0xFF)|(v<<8);
            dmaCount[c]=dmaBaseC[c];
        }
        dmaFlip=dmaFlip^1;
        return;
    }
    switch(port)
    {
        case 8: dmaCmd=v; break;
        case 10:
            if((v&4)!=0)dmaMask=dmaMask|(1<<(v&3));
            else dmaMask=dmaMask&~(1<<(v&3));
            break;
        case 11: dmaModeR[v&3]=v; break;
        case 12: dmaFlip=0; break;
        case 13:
            dmaMask=15;
            dmaFlip=0;
            dmaStatus=0;
            dmaCmd=0;
            break;
        case 14: dmaMask=0; break;
        case 15: dmaMask=v&15; break;
    }
}

// DRAM refresh: counter 1's output requests a DMA cycle on channel 0
// every pitN[1] ticks. Worked out when channel 0 or the status is read
// (and once a frame), not pulse by pulse.
int dmaRefT=0;              // the time up to which refresh is counted

void DmaRefresh()
{
    int per=pitN[1]*4;
    if(pitRun[1]!=1||pitMode[1]!=2)
    {
        dmaRefT=cT;
        return;
    }
    int k=(cT-dmaRefT)/per;
    if(k<=0)return;
    dmaRefT=dmaRefT+k*per;
    if((dmaMask&1)!=0)return;
    int c=dmaCount[0];
    if(k<=c)
    {
        dmaCount[0]=c-k;
        dmaAddr[0]=(dmaAddr[0]-k)&65535;
        return;
    }
    // past the terminal count (auto-init reloads)
    dmaStatus=dmaStatus|1;
    int len=dmaBaseC[0]+1;
    k=(k-c-1)%len;
    dmaCount[0]=dmaBaseC[0]-k;
    dmaAddr[0]=(dmaBaseA[0]-k)&65535;
}

int DmaRead(int port)
{
    if(port<2||port==8)DmaRefresh();
    SbDmaRead();
    if(port<8)
    {
        int c=port>>1;
        int v=dmaAddr[c];
        if((port&1)!=0)v=dmaCount[c];
        if(dmaFlip!=0)v=v>>8;
        dmaFlip=dmaFlip^1;
        return v&255;
    }
    if(port==8)
    {
        int s=dmaStatus;
        dmaStatus=dmaStatus&0xF0;
        return s;
    }
    if(port==13)return 0;
    return 255;
}

// moves one byte for channel c: to memory (dir 0, a device read: the DMA
// writes memory) or from memory (dir 1); returns the byte from memory, or
// -1 when the channel is masked. dmaTc is set after the last byte.
int dmaTc=0;

int DmaByte(int c, int v, int dir)
{
    if((dmaMask&(1<<c))!=0)return -1;
    int a=((dmaPage[c]<<16)|dmaAddr[c])&AMASK;
    int r=0;
    int kind=(dmaModeR[c]>>2)&3;      // 1 write memory, 2 read memory
    if(kind==1)
    {
        WR(a,v)
    }
    else if(kind==2)r=RD(a);
    if((dmaModeR[c]&32)!=0)dmaAddr[c]=(dmaAddr[c]-1)&65535;
    else dmaAddr[c]=(dmaAddr[c]+1)&65535;
    dmaCount[c]=(dmaCount[c]-1)&65535;
    dmaTc=0;
    if(dmaCount[c]==65535)
    {
        dmaTc=1;
        dmaStatus=dmaStatus|(1<<c);
        if((dmaModeR[c]&16)!=0)
        {
            dmaAddr[c]=dmaBaseA[c];
            dmaCount[c]=dmaBaseC[c];
        }
        else dmaMask=dmaMask|(1<<c);
    }
    return r;
}

#ifdef PCAT
// the AT's second controller (C0h-DFh): channels 4-7, a word a transfer;
// channel 4 cascades the first
void Dma2Write(int port, int v)
{
    int r=(port-0xC0)>>1;
    if(r<8)
    {
        int c=4+(r>>1);
        if((r&1)==0)
        {
            if(dma2Flip==0)dmaBaseA[c]=(dmaBaseA[c]&0xFF00)|v;
            else dmaBaseA[c]=(dmaBaseA[c]&0xFF)|(v<<8);
            dmaAddr[c]=dmaBaseA[c];
        }
        else
        {
            if(dma2Flip==0)dmaBaseC[c]=(dmaBaseC[c]&0xFF00)|v;
            else dmaBaseC[c]=(dmaBaseC[c]&0xFF)|(v<<8);
            dmaCount[c]=dmaBaseC[c];
        }
        dma2Flip=dma2Flip^1;
        return;
    }
    if(r==10)
    {
        if((v&4)!=0)dma2Mask=dma2Mask|(1<<(v&3));
        else dma2Mask=dma2Mask&~(1<<(v&3));
    }
    else if(r==11)dmaModeR[4+(v&3)]=v;
    else if(r==12)dma2Flip=0;
    else if(r==13)
    {
        dma2Mask=15;
        dma2Flip=0;
        dma2Status=0;
    }
    else if(r==14)dma2Mask=0;
    else if(r==15)dma2Mask=v&15;
}

int Dma2Read(int port)
{
    SbDmaRead();
    int r=(port-0xC0)>>1;
    if(r<8)
    {
        int c=4+(r>>1);
        int v=dmaAddr[c];
        if((r&1)!=0)v=dmaCount[c];
        if(dma2Flip!=0)v=v>>8;
        dma2Flip=dma2Flip^1;
        return v&255;
    }
    if(r==8)
    {
        int s=dma2Status;
        dma2Status=dma2Status&0xF0;
        return s;
    }
    return 255;
}

// a word for channel c (4-7), as DmaByte: the page's bit 0 is not used,
// the address counts words
int DmaWord(int c, int v, int dir)
{
    int k=c-4;
    if((dma2Mask&(1<<k))!=0)return -1;
    int a=(((dmaPage[c]&0xFE)<<16)|(dmaAddr[c]<<1))&AMASK;
    int r=0;
    int kind=(dmaModeR[c]>>2)&3;
    if(kind==1)
    {
        WR(a,v&255)
        WR((a+1)&AMASK,(v>>8)&255)
    }
    else if(kind==2)r=RD(a)|(RD((a+1)&AMASK)<<8);
    if((dmaModeR[c]&32)!=0)dmaAddr[c]=(dmaAddr[c]-1)&65535;
    else dmaAddr[c]=(dmaAddr[c]+1)&65535;
    dmaCount[c]=(dmaCount[c]-1)&65535;
    dmaTc=0;
    if(dmaCount[c]==65535)
    {
        dmaTc=1;
        dma2Status=dma2Status|(1<<k);
        if((dmaModeR[c]&16)!=0)
        {
            dmaAddr[c]=dmaBaseA[c];
            dmaCount[c]=dmaBaseC[c];
        }
        else dma2Mask=dma2Mask|(1<<k);
    }
    return r;
}
#endif

// ---------------------------------------------------------------- ports

int FdcRead(int port);
void FdcWrite(int port, int v);
int CgaRead(int port);
void CgaWrite(int port, int v);
int VgaIn(int port);
void VgaOut(int port, int v);
void VgaBiosCall();
void VgaBiosInit();

int ComIn(int port);
void ComOut(int port, int v);
int sbType=0;              // the Sound Blaster (pcsb.h): 0 none, 1 Pro, 2 16
int SbIn(int port);
void SbOut(int port, int v);

int nmiMask=0;
int postCode=0;             // the last POST code on port 80h... (the XT has none)

#ifdef PCAT
int AtIn(int port);
int AtOut(int port, int v);
int HdIn(int port);
void HdOut(int port, int v);
int HdDataIn();
void HdDataOut(int v);
#endif

int PortIn(int port)
{
    port=port&1023;
    if(port<16)return DmaRead(port);
    if(port>=0x20&&port<0x22)return PicRead(0,port);
    if(port>=0x40&&port<0x44)return PitRead(port);
#ifdef PCAT
    if(port>=0x60&&port<0xF0)return AtIn(port);
#endif
    if(port==0x60)return kbdData;
    if(port==0x61)return ppiB;
    if(port==0x62)return PpiReadC();
    if(sbType!=0)
    {
        if((port>=0x220&&port<0x230)||(port>=0x388&&port<0x38C))return SbIn(port);
    }
    if(vgaOn!=0)
    {
        if(port>=0x3B0&&port<0x3E0)return VgaIn(port);
    }
    else if(port>=0x3D0&&port<0x3E0)return CgaRead(port);
#ifdef PCAT
    // the hard disk (its alternate status at 3F6h); 3F7h: no disk change
    if((port>=0x1F0&&port<0x1F8)||port==0x3F6)return HdIn(port);
    if(port==0x3F7)return 0;
#endif
    if(port>=0x3F0&&port<0x3F8)return FdcRead(port);
    if(port>=0x3F8)return ComIn(port);
    return 255;
}

void PortOut(int port, int v)
{
    port=port&1023;
    if(port<16)
    {
        DmaWrite(port,v);
        return;
    }
    if(port>=0x20&&port<0x22)
    {
        PicWrite(0,port,v);
        return;
    }
#ifdef PCAT
    if(port>=0x60&&port<0xF2)
    {
        if(AtOut(port,v)!=0)return;
    }
#endif
    if(port>=0x40&&port<0x44)
    {
        PitWrite(port,v);
        return;
    }
    if(port==0x61)
    {
        PpiWriteB(v);
        return;
    }
    if(port==0x81)dmaPage[2]=v&15;
    else if(port==0x82)dmaPage[3]=v&15;
    else if(port==0x83)dmaPage[1]=v&15;
    else if(port==0x87)dmaPage[0]=v&15;
    else if(port==0xA0)nmiMask=v;
    else if(sbType!=0&&((port>=0x220&&port<0x230)||(port>=0x388&&port<0x38C)))SbOut(port,v);
    else if(vgaOn!=0&&port>=0x3B0&&port<0x3E0)VgaOut(port,v);
    else if(vgaOn!=0&&port==0xEE)
    {
        RegsHiSave();
        VgaBiosCall();
        RegsHiMerge();
    }
    else if(vgaOn!=0&&port==0xEF)
    {
        RegsHiSave();
        VgaBiosInit();
        RegsHiMerge();
    }
    else if(vgaOn==0&&port>=0x3D0&&port<0x3E0)CgaWrite(port,v);
#ifdef PCAT
    else if((port>=0x1F0&&port<0x1F8)||port==0x3F6)HdOut(port,v);
#endif
    else if(port>=0x3F0&&port<0x3F8)FdcWrite(port,v);
    else if(port>=0x3F8)ComOut(port,v);
}

// a word port: two bytes, but the AT's hard disk data port
int PortInW(int port)
{
#ifdef PCAT
    if((port&1023)==0x1F0)return HdDataIn();
#endif
    int v=PortIn(port)&255;
    return v|((PortIn((port+1)&65535)&255)<<8);
}

void PortOutW(int port, int v)
{
#ifdef PCAT
    if((port&1023)==0x1F0)
    {
        HdDataOut(v);
        return;
    }
#endif
    PortOut(port,v&255);
    PortOut((port+1)&65535,(v>>8)&255);
}
