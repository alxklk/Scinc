// c64mach.h - the C64 around the 6510 core: memory and its banking (the
// PLA, the 6510's port at 0/1, cartridges), the I/O area, the two 6526 CIAs
// (timers, time of day, keyboard, joysticks, interrupts) and the frame loop's
// timing. The VIC-II is in c64vic.h, the SID in c64sid.h.

// ---- timing: PAL ---------------------------------------------------------------
#define LINECY 63
#define LINES 312
#define FRAMECY 19656
float cpuHz=985248.0;

// ---- memory ------------------------------------------------------------------
// One int array: 64K RAM, then the BASIC, KERNAL and character ROMs, then
// cartridge banks of 8K. A read is mem[rmap[a>>12]+a] unless rio says the
// 4K page is I/O.
#define O_BASIC 65536
#define O_KERNAL 73728
#define O_CHAR 81920
#define O_CART 86016
#define CARTBANKS 64
int mem[610304];          // O_CART + 64 * 8K
int rmap[16];
int rio[16];              // 1: the page is the I/O area (reads go to IoRead)
int wio[16];              // 1: writes go to IoWrite
int colram[1024];

int portDir=0x2f;         // the 6510's I/O port: $00 direction, $01 data
int portData=0x37;
int portLast=0xff;        // what each pin last drove as an output

// cartridge
int cartOn=0;
int cartType=0;           // 0 normal, 5 Ocean, 15 C64GS/System 3, 19 Magic Desk
int cartExrom=1;          // the lines as the cartridge drives them (0 = active)
int cartGame=1;
int cartBank=0;
int cartBanks=0;
int cartLo[64];           // offset in mem of each bank's ROML (8K at $8000), -1 none
int cartHi[64];           // and ROMH ($A000 or $E000), -1 none

// ---- the VIC-II holding the CPU off the bus ---------------------------------------
// The intervals of the current line in which a read waits (bad lines,
// sprite DMA): stallFrom is the start of the next one.
int stA[16];
int stB[16];
int stN=0;
int stI=0;
int stallFrom=1000000;

void Stall();
int IoRead(int a);
void IoWrite(int a, int v);
void WrPort(int a, int v);
// ---- the CPU's bus ---------------------------------------------------------------
// (rmap is -1 for the I/O page; every other page's offset is 0 or more)
#define CPU_READ(v,a) { int ra_=(a); if(cy>=stallFrom) Stall(); int rm_=rmap[ra_>>12]; if(rm_<0) v=IoRead(ra_); else v=mem[rm_+ra_]; }
#define CPU_READV(v,a) { if(cy>=stallFrom) Stall(); int rm_=rmap[a>>12]; if(rm_<0) v=IoRead(a); else v=mem[rm_+a]; }
// reads at the PC: the offset of its 4K page is kept while the PC stays in
// it (fpPage -1: none; a page of I/O is never kept)
int fpPage=-1;
int fpBase=0;
#define CPU_FETCH(v) { if(cy>=stallFrom) Stall(); if((rPC>>12)==fpPage) v=mem[fpBase+rPC]; else { int rm_=rmap[rPC>>12]; if(rm_<0) v=IoRead(rPC); else { fpPage=rPC>>12; fpBase=rm_; v=mem[rm_+rPC]; } } }
#define CPU_READZ(v,a) { if(cy>=stallFrom) Stall(); v=mem[a]; }
#define CPU_WRITEZ(a,v) { int wa_=(a); int wv_=(v); if(wa_<2) WrPort(wa_,wv_); else mem[wa_]=wv_; }
#define CPU_WRITES(a,v) mem[a]=(v);
#define CPU_WRITEZV(a,v) { if(a<2) WrPort(a,v); else mem[a]=v; }
#define CPU_WRITEV(a,v) { if(a<2) WrPort(a,v); else if(wio[a>>12]!=0) IoWrite(a,v); else mem[a]=v; }
#define CPU_WRITE(a,v) { int wa_=(a); int wv_=(v); if(wa_<2) WrPort(wa_,wv_); else if(wio[wa_>>12]!=0) IoWrite(wa_,wv_); else mem[wa_]=wv_; }
int TrapLoad();
int TrapSave();
#define CPU_TRAP if(rPC>=0xffd5) if(rPC<=0xffd8) if(rmap[15]==O_KERNAL-0xe000){ if(rPC==0xffd5){ if(TrapLoad()!=0) continue; } if(rPC==0xffd8){ if(TrapSave()!=0) continue; } }


// brings the CIAs up to the current cycle (an NMI may take over a BRK)
void CiaRun(int c, int t);
#define CPU_SYNC { CiaRun(0,cy); CiaRun(1,cy); }
#include "cpu6502.h"
#include "c1541.h"

// The banking: from the port's lines LORAM, HIRAM, CHAREN and the
// cartridge's EXROM and GAME, as the PLA decodes them.
void MapMemory(){
    int lines=(portData|(~portDir))&7;
    int lo=lines&1;
    int hi=(lines>>1)&1;
    int ch=(lines>>2)&1;
    int exrom=1;
    int game=1;
    if(cartOn!=0){ exrom=cartExrom; game=cartGame; }
    for(int p=0;p<16;++p){ rmap[p]=0; rio[p]=0; wio[p]=0; }
    fpPage=-1;
    int ultimax=0;
    if(game==0) if(exrom==1) ultimax=1;
    if(ultimax!=0){
        // Ultimax: ROML at $8000, ROMH at $E000, I/O, and only 4K of RAM
        // (the rest reads as RAM here: nothing else is there to read)
        int b=cartBank;
        if(cartLo[b]>=0){ rmap[8]=cartLo[b]-0x8000; rmap[9]=cartLo[b]-0x8000; }
        if(cartHi[b]>=0){ rmap[14]=cartHi[b]-0xe000; rmap[15]=cartHi[b]-0xe000; }
        rio[13]=1; wio[13]=1; rmap[13]=-1;
        return;
    }
    // BASIC at $A000; with a 16K cartridge ROMH instead
    if(hi!=0){
        if(exrom==0 && game==0){
            if(cartHi[cartBank]>=0){ rmap[10]=cartHi[cartBank]-0xa000; rmap[11]=cartHi[cartBank]-0xa000; }
        } else if(lo!=0){
            rmap[10]=O_BASIC-0xa000; rmap[11]=O_BASIC-0xa000;
        }
    }
    // ROML at $8000 (8K and 16K cartridges)
    if(exrom==0) if(lo!=0) if(hi!=0) if(cartLo[cartBank]>=0){
        rmap[8]=cartLo[cartBank]-0x8000; rmap[9]=cartLo[cartBank]-0x8000;
    }
    // KERNAL
    if(hi!=0){ rmap[14]=O_KERNAL-0xe000; rmap[15]=O_KERNAL-0xe000; }
    // I/O or the character ROM at $D000
    int io=0;
    if(lo!=0 || hi!=0) io=1;
    if(exrom==0) if(game==0) if(hi==0) if(lo!=0) io=1;
    if(io!=0){
        if(ch!=0){ rio[13]=1; wio[13]=1; rmap[13]=-1; }
        else rmap[13]=O_CHAR-0xd000;
    }
}

// ---- the datasette (c64files.h plays a .tap) -------------------------------------
// The tape's signal goes to CIA 1's FLAG input: each pulse of a .tap ends
// with a falling edge there. PLAY counts as held while a tape is inserted
// (the port's sense line, bit 4, reads 0); the tape moves while the port's
// motor line (bit 5, an output) is low.
int tapIn=0;              // a tape is inserted
int tapMotor=0;           // the motor runs
int tapNext=0;            // the cycle of the next falling edge (while it runs)
int tapLeft=0;            // with the motor stopped: cycles to that edge
int tapPos=0;             // the next pulse's offset in the .tap
void TapeRun(int t);
void TapeRewind();
int TapeMotorLine(){
    if((portDir&0x20)==0) return 0;
    if((portData&0x20)!=0) return 0;
    return 1;
}
void TapeMotor(){
    int m=0;
    if(tapIn!=0) m=TapeMotorLine();
    if(m==tapMotor) return;
    if(m==0){ TapeRun(cy); tapLeft=tapNext-cy; if(tapLeft<0) tapLeft=0; }
    else tapNext=cy+tapLeft;
    tapMotor=m;
}

int PortRead(int a){
    if(a==0) return portDir;
    // pins set as inputs: bits 0-2 pulled up, bit 4 cassette sense (1 = no
    // key pressed), bit 5 pulled low; bits 3, 6 and 7 keep the level they
    // last drove as outputs (as the Lorenz CPUPORT test expects)
    int in=0x07|(portLast&0xc8);
    if(tapIn==0) in=in|0x10;
    return ((portData&portDir)|((~portDir)&in))&255;
}

// ---- the VIC-II's and SID's registers (c64vic.h, c64sid.h) -----------------------
int VicRead(int r);
void VicWrite(int r, int v);
int SidRead(int r);
void SidWrite(int r, int v);

// ---- interrupts ---------------------------------------------------------------
// irqLine bits: 1 VIC-II, 2 CIA 1
// t: the cycle the line went low (the CPU takes the interrupt when it was
// low for 2 cycles before an opcode fetch)
void SetIrqAt(int bit, int on, int t){
    int was=irqLine;
    if(on!=0) irqLine=irqLine|bit; else irqLine=irqLine&(~bit);
    pend=1;
    if(was==0) if(irqLine!=0) irqAt=t;
}

void SetIrq(int bit, int on){ SetIrqAt(bit,on,cy); }

int nmiLevel=0;           // bits: 1 CIA 2, 2 RESTORE
void SetNmiAt(int bit, int on, int t){
    int was=nmiLevel;
    if(on!=0) nmiLevel=nmiLevel|bit; else nmiLevel=nmiLevel&(~bit);
    if(was==0) if(nmiLevel!=0){ nmiPend=1; nmiAt=t; pend=1; }   // edge triggered
}

void SetNmi(int bit, int on){ SetNmiAt(bit,on,cy); }

// ---- CIA 6526 x 2 --------------------------------------------------------------
// Timers run lazily: CiaRun brings a chip up to a cycle, and CiaNext says
// when the next underflow is due, so the frame loop can stop the CPU there.
int cTA[2];               // counters
int cTB[2];
int cLA[2];               // latches
int cLB[2];
int cCRA[2];
int cCRB[2];
int cIcr[2];              // interrupt data (bits 0-4)
int cMask[2];
int cLast[2];             // the cycle the timers were brought up to
int cPra[2];
int cPrb[2];
int cDdra[2];
int cDdrb[2];
int cTod[8];              // TOD per chip: 10ths, s, m, h (BCD), latched copy follows
int todLatch[8];
int todLatched[2];
int todStopped[2];
int todAlarm[8];
int todFrame[2];
int cSdr[2];
int cHoldA[2];            // a timer started counts from this cycle on
int cHoldB[2];
int cIrqOn[2];            // the chip's interrupt output
int cIrqAt[2];            // the cycle it went active
int cTogA[2];             // the timers' outputs on PB6/PB7: toggle state,
int cTogB[2];
int cUA[2];               // and the cycle of the last underflow
int cUB[2];
#define PBPULSE 1

// keyboard: keyDown[col*8+row] for the 64 keys of the matrix
int keyDown[64];
int joy1=0;               // bits: 0 up, 1 down, 2 left, 3 right, 4 fire (1 = active)
int joy2=0;
int joy2low=0;            // joystick 2 pulls port A low: it also selects key columns

void CiaReset(){
    for(int c=0;c<2;++c){
        cTA[c]=0xffff; cTB[c]=0xffff; cLA[c]=0xffff; cLB[c]=0xffff;
        cCRA[c]=0; cCRB[c]=0; cIcr[c]=0; cMask[c]=0; cLast[c]=cy;
        cPra[c]=0xff; cPrb[c]=0xff; cDdra[c]=0; cDdrb[c]=0;
        todLatched[c]=0; todStopped[c]=0; todFrame[c]=0; cSdr[c]=0;
        cHoldA[c]=0; cHoldB[c]=0; cIrqOn[c]=0; cIrqAt[c]=0;
        cTogA[c]=1; cTogB[c]=1; cUA[c]=-100; cUB[c]=-100;
    }
    for(int i=0;i<8;++i){ cTod[i]=0; todLatch[i]=0; todAlarm[i]=0; }
    cTod[3]=1; cTod[7]=1;     // 1:00:00.0 AM after a reset
}

// The interrupt output follows a flag by one cycle (the old 6526): t is
// the cycle the flag was set.
void CiaIrqOutAt(int c, int t){
    int on=0;
    if((cIcr[c]&cMask[c]&31)!=0) on=1;
    if(on!=0) if(cIrqOn[c]==0) cIrqAt[c]=t+1;
    cIrqOn[c]=on;
    if(c==0) SetIrqAt(2,on,t+1); else SetNmiAt(1,on,t+1);
}

void CiaIrqOut(int c){ CiaIrqOutAt(c,cy-1); }

void CiaFlag(int c, int bit, int t){
    cIcr[c]=cIcr[c]|bit;
    CiaIrqOutAt(c,t);
}

// The timers. A timer started by a write to its control register counts
// from 2 cycles after the write (cHoldA/B); from a value v it underflows
// v+1 cycles later, reloads the latch, and flags the interrupt at that
// cycle. CiaRun brings a chip up to cycle t.

// timer B counts n underflows of timer A, the last at cycle t
void TimerBCount(int c, int n, int t){
    if((cCRB[c]&1)==0) return;
    if(n<=cTB[c]){ cTB[c]=cTB[c]-n; return; }
    n=n-cTB[c]-1;
    int per=cLB[c]+1;
    cTB[c]=cLB[c];
    CiaFlag(c,2,t);
    cUB[c]=t;
    cTogB[c]=1-cTogB[c];
    if((cCRB[c]&8)!=0){ cCRB[c]=cCRB[c]&0xfe; return; }   // one shot
    if(per>0){ cTogB[c]=cTogB[c]^((n/per)&1); n=n%per; }
    cTB[c]=cTB[c]-n;
}

void CiaRun(int c, int t){
    if(t<=cLast[c]) return;
    int bCountsA=0;
    if((cCRB[c]&0x61)==0x41) bCountsA=1;       // B counts A's underflows
    if((cCRA[c]&0x21)==1){
        int from=cLast[c];
        if(cHoldA[c]>from) from=cHoldA[c];
        int n=t-from;
        if(n>0){
            if(n<=cTA[c]) cTA[c]=cTA[c]-n;
            else {
                int u=from+cTA[c]+1;           // the first underflow
                int k=n-cTA[c]-1;
                int per=cLA[c]+1;
                int under=1;
                if((cCRA[c]&8)!=0){ cCRA[c]=cCRA[c]&0xfe; cTA[c]=cLA[c]; }
                else {
                    if(per>0){ under=under+k/per; k=k%per; }
                    cTA[c]=cLA[c]-k;
                }
                CiaFlag(c,1,u);
                cUA[c]=u+(under-1)*per;
                cTogA[c]=cTogA[c]^(under&1);
                if(bCountsA!=0) TimerBCount(c,under,u);
            }
        }
    }
    if((cCRB[c]&0x61)==0x01){
        int from=cLast[c];
        if(cHoldB[c]>from) from=cHoldB[c];
        int n=t-from;
        if(n>0){
            if(n<=cTB[c]) cTB[c]=cTB[c]-n;
            else {
                int u=from+cTB[c]+1;
                int k=n-cTB[c]-1;
                int per=cLB[c]+1;
                int under=1;
                if((cCRB[c]&8)!=0){ cCRB[c]=cCRB[c]&0xfe; cTB[c]=cLB[c]; }
                else {
                    if(per>0){ under=under+k/per; k=k%per; }
                    cTB[c]=cLB[c]-k;
                }
                CiaFlag(c,2,u);
                cUB[c]=u+(under-1)*per;
                cTogB[c]=cTogB[c]^(under&1);
            }
        }
    }
    cLast[c]=t;
}

// the next cycle at which a timer whose interrupt is enabled underflows
int CiaNext(){
    int best=cy+100000;
    for(int c=0;c<2;++c){
        if((cMask[c]&3)==0) continue;          // nobody listens
        int fa=cLast[c]; if(cHoldA[c]>fa) fa=cHoldA[c];
        int fb=cLast[c]; if(cHoldB[c]>fb) fb=cHoldB[c];
        if((cCRA[c]&0x21)==1) if((cMask[c]&1)!=0){ int u=fa+cTA[c]+1; if(u<best) best=u; }
        if((cCRB[c]&0x61)==1) if((cMask[c]&2)!=0){ int u=fb+cTB[c]+1; if(u<best) best=u; }
        if((cCRB[c]&0x61)==0x41) if((cMask[c]&2)!=0) if((cCRA[c]&0x21)==1){
            int u=fa+cTA[c]+1+cTB[c]*(cLA[c]+1); if(u<best) best=u;
        }
    }
    // the tape's next edge, when its interrupt is enabled (a program that
    // polls the flag reads it through CiaRead, which plays the tape first)
    if(tapMotor!=0) if((cMask[0]&16)!=0) if(tapNext<best) best=tapNext;
    return best;
}

// the next underflow of any running timer of a chip, listened to or not
int CiaUnder(int c){
    int best=cy+100000;
    int fa=cLast[c]; if(cHoldA[c]>fa) fa=cHoldA[c];
    int fb=cLast[c]; if(cHoldB[c]>fb) fb=cHoldB[c];
    if((cCRA[c]&0x21)==1){ int u=fa+cTA[c]+1; if(u<best) best=u; }
    if((cCRB[c]&0x61)==1){ int u=fb+cTB[c]+1; if(u<best) best=u; }
    return best;
}

// A program waiting for the tape in a loop that reads CIA 1's interrupt
// flags, BIT $DC0D / BEQ back or LDA $DC0D / AND #n / BEQ back, reads 0
// again and again until a flag comes. Called on such a read of 0 (at the
// read's cycle, the PC past its operand): when no flag, stall or interrupt
// can come for a while, the loop's turns up to then are skipped at once.
int CodeAt(int a){
    a=a&65535;
    int rm=rmap[a>>12];
    if(rm<0) return -1;
    return mem[rm+a];
}

int pollPc=-1;            // the loop PollSkip last recognised: the PC past
int pollOp=0;             // its read, its opcode and the cycles of a turn
int pollPer=0;

void PollSkip(){
    int pc=rPC;
    int per=0;
    int op=CodeAt(pc-3);
    if(pc==pollPc) if(op==pollOp) per=pollPer;
    if(per==0){
        if(CodeAt(pc-1)!=0xdc) return;
        if(CodeAt(pc-2)!=0x0d) return;
        int br=pc;
        if(op==0x2c){ per=7; br=pc; }                     // BIT $DC0D
        else if(op==0xad){                                // LDA $DC0D
            if(CodeAt(pc)!=0x29) return;                  // AND #n
            per=9; br=pc+2;
        } else return;
        if(CodeAt(br)!=0xf0) return;                      // BEQ to the read
        int off=CodeAt(br+1);
        if(off<128) return;
        int to=(br+2+off-256)&65535;
        if(to!=pc-3) return;
        if(((br+2)&0xff00)!=(to&0xff00)) return;          // the same page: 3 cycles
        pollPc=pc; pollOp=op; pollPer=per;
    }
    int lim=cpuEnd;
    if(stallFrom<lim) lim=stallFrom;
    if(tapNext<lim) lim=tapNext;
    if(lim-cy<3*per) return;
    int u=CiaUnder(0); if(u<lim) lim=u;
    u=CiaUnder(1); if(u<lim) lim=u;
    int k=(lim-cy-2*per)/per;
    if(k>0) cy=cy+k*per;
}

int Bcd(int v){ return ((v/10)<<4)|(v%10); }
int UnBcd(int v){ return (v>>4)*10+(v&15); }

// time of day: once a frame, 10ths counted from 50 Hz (5 frames = 0.1 s)
void TodFrame(){
    for(int c=0;c<2;++c){
        if(todStopped[c]!=0) continue;
        ++todFrame[c];
        if(todFrame[c]<5) continue;
        todFrame[c]=0;
        int b=c*4;
        int t=UnBcd(cTod[b])+1;
        if(t>=10){
            t=0;
            int s=UnBcd(cTod[b+1])+1;
            if(s>=60){
                s=0;
                int m=UnBcd(cTod[b+2])+1;
                if(m>=60){
                    m=0;
                    int h=cTod[b+3]&0x1f;
                    int pm=cTod[b+3]&0x80;
                    int hv=UnBcd(h);
                    ++hv;
                    if(hv==12) pm=pm^0x80;
                    if(hv==13) hv=1;
                    cTod[b+3]=Bcd(hv)|pm;
                }
                cTod[b+2]=Bcd(m);
            }
            cTod[b+1]=Bcd(s);
        }
        cTod[b]=Bcd(t);
        if(cTod[b]==todAlarm[b]) if(cTod[b+1]==todAlarm[b+1]) if(cTod[b+2]==todAlarm[b+2]) if(cTod[b+3]==todAlarm[b+3]) CiaFlag(c,4,cy);
    }
}

// the keyboard as CIA 1 sees it: rows (port B) from the columns driven low
// (port A), and the other way round
int KeyRows(int colsLow){
    int rows=0;
    for(int c=0;c<8;++c){
        if(((colsLow>>c)&1)==0) continue;
        for(int r=0;r<8;++r) if(keyDown[c*8+r]!=0) rows=rows|(1<<r);
    }
    return rows;
}

int KeyCols(int rowsLow){
    int cols=0;
    for(int c=0;c<8;++c)
        for(int r=0;r<8;++r)
            if(keyDown[c*8+r]!=0) if(((rowsLow>>r)&1)!=0) cols=cols|(1<<c);
    return cols;
}

int vicBank=0;            // CIA 2 port A bits 0-1, inverted: the VIC's 16K bank

int CiaRead(int c, int r){
    CiaRun(c,cy);
    if(c==0) if(tapMotor!=0) TapeRun(cy);
    if(r==0){
        int v=(cPra[c]|(~cDdra[c]))&255;
        if(c==0){
            // port B driven low by the program pulls columns down too
            int pbOut=(~(cPrb[c]|(~cDdrb[c])))&255;
            v=v&(~KeyCols(pbOut));
            v=v&(~joy2);
        } else {
            // the serial bus: CLK and DATA as the drive and the C64 pull them
            v=(v&0x3f)|(v&BusToC64());
        }
        return v&255;
    }
    if(r==1){
        int v=(cPrb[c]|(~cDdrb[c]))&255;
        if(c==0){
            int paOut=((~(cPra[c]|(~cDdra[c])))&255)|joy2low;
            v=v&(~KeyRows(paOut));
            v=v&(~joy1);
        }
        // the timers' outputs replace PB6 (A) and PB7 (B)
        if((cCRA[c]&2)!=0){
            int o=cTogA[c];
            if((cCRA[c]&4)==0){ o=0; if(cy-cUA[c]==PBPULSE) o=1; }
            v=(v&0xbf)|(o<<6);
        }
        if((cCRB[c]&2)!=0){
            int o=cTogB[c];
            if((cCRB[c]&4)==0){ o=0; if(cy-cUB[c]==PBPULSE) o=1; }
            v=(v&0x7f)|(o<<7);
        }
        return v&255;
    }
    if(r==2) return cDdra[c];
    if(r==3) return cDdrb[c];
    if(r==4) return cTA[c]&255;
    if(r==5) return cTA[c]>>8;
    if(r==6) return cTB[c]&255;
    if(r==7) return cTB[c]>>8;
    if(r>=8) if(r<=11){
        int b=c*4;
        int i=r-8;
        if(r==11){ for(int k=0;k<4;++k) todLatch[b+k]=cTod[b+k]; todLatched[c]=1; }
        int v=cTod[b+i];
        if(todLatched[c]!=0) v=todLatch[b+i];
        if(r==8) todLatched[c]=0;
        return v;
    }
    if(r==12) return cSdr[c];
    if(r==13){
        // bit 7 shows the interrupt output, a cycle after the flag
        int v=cIcr[c]&31;
        if(cIrqOn[c]!=0) if(cIrqAt[c]<=cy) v=v|0x80;
        cIcr[c]=0;
        CiaIrqOut(c);
        if(v==0) if(c==0) if(tapMotor!=0) if(irqLine==0) if(nmiPend==0) if(noPoll==0) if(iDelay==0) PollSkip();
        return v;
    }
    if(r==14) return cCRA[c]&0xef;
    return cCRB[c]&0xef;
}

void CiaWriteRegs(int c, int r, int v);

// a write can start a timer or enable its interrupt: the CPU then stops at
// its underflow, not at the end of the line
void CiaWrite(int c, int r, int v){
    CiaRun(c,cy);
    CiaWriteRegs(c,r,v);
    if(c==1) if(r==0 || r==2) BusFromC64(cPra[1],cDdra[1]);
    int t=CiaNext();
    if(t>cy) if(t<cpuEnd) cpuEnd=t;
}

void CiaWriteRegs(int c, int r, int v){
    if(r==0){ cPra[c]=v; if(c==1) vicBank=3-((v|(~cDdra[c]))&3); return; }
    if(r==1){ cPrb[c]=v; return; }
    if(r==2){ cDdra[c]=v; if(c==1) vicBank=3-((cPra[c]|(~v))&3); return; }
    if(r==3){ cDdrb[c]=v; return; }
    if(r==4){ cLA[c]=(cLA[c]&0xff00)|v; return; }
    if(r==5){
        cLA[c]=(cLA[c]&255)|(v<<8);
        if((cCRA[c]&1)==0) cTA[c]=cLA[c];      // stopped: the counter loads
        return;
    }
    if(r==6){ cLB[c]=(cLB[c]&0xff00)|v; return; }
    if(r==7){
        cLB[c]=(cLB[c]&255)|(v<<8);
        if((cCRB[c]&1)==0) cTB[c]=cLB[c];
        return;
    }
    if(r>=8) if(r<=11){
        int b=c*4;
        int i=r-8;
        if(r==11) v=v&0x9f;
        if(r!=8) if(r!=11) v=v&0x7f;
        if(r==8) v=v&15;
        if((cCRB[c]&0x80)!=0) todAlarm[b+i]=v;
        else {
            cTod[b+i]=v;
            if(r==11) todStopped[c]=1;
            if(r==8){ todStopped[c]=0; todFrame[c]=0; }
        }
        return;
    }
    if(r==12){ cSdr[c]=v; return; }
    if(r==13){
        if((v&0x80)!=0) cMask[c]=cMask[c]|(v&31); else cMask[c]=cMask[c]&(~v);
        CiaIrqOut(c);
        return;
    }
    if(r==14){
        if((v&0x10)!=0) cTA[c]=cLA[c];          // force load
        if((v&1)!=0) if((cCRA[c]&1)==0){ cHoldA[c]=cy+2; cTogA[c]=1; }
        cCRA[c]=v&0xef;
        return;
    }
    if((v&0x10)!=0) cTB[c]=cLB[c];
    if((v&1)!=0) if((cCRB[c]&1)==0){ cHoldB[c]=cy+2; cTogB[c]=1; }
    cCRB[c]=v&0xef;
}

// ---- the I/O area ----------------------------------------------------------------
void CartWrite(int a, int v);
int CartRead(int a);

int IoRead(int a){
    int r=a&0xfff;
    if(r<0x400) return VicRead(r&63);
    if(r<0x800) return SidRead(r&31);
    if(r<0xc00) return (colram[r&0x3ff]&15)|0xf0;
    if(r<0xd00) return CiaRead(0,r&15);
    if(r<0xe00) return CiaRead(1,r&15);
    return CartRead(a);
}

void IoWrite(int a, int v){
    int r=a&0xfff;
    if(r<0x400){ VicWrite(r&63,v); return; }
    if(r<0x800){ SidWrite(r&31,v); return; }
    if(r<0xc00){ colram[r&0x3ff]=v&15; return; }
    if(r<0xd00){ CiaWrite(0,r&15,v); return; }
    if(r<0xe00){ CiaWrite(1,r&15,v); return; }
    CartWrite(a,v);
}

// $00/$01: the 6510's port (mem[0] and mem[1] hold what the CPU reads)
void WrPort(int a, int v){
    if(a==0) portDir=v; else portData=v;
    portLast=(portLast&(~portDir))|(portData&portDir);
    TapeMotor();
    MapMemory();
    mem[0]=PortRead(0); mem[1]=PortRead(1);
}

// cartridges switch banks by writing to I/O 1 ($DE00-$DEFF)
void CartWrite(int a, int v){
    if(cartOn==0) return;
    if(a>=0xdf00) return;
    if(cartType==5){ cartBank=(v&63)%cartBanks; MapMemory(); return; }
    if(cartType==15){ cartBank=(a&63)%cartBanks; MapMemory(); return; }
    if(cartType==19){
        if((v&0x80)!=0){ cartExrom=1; cartGame=1; }
        else { cartExrom=0; cartGame=1; cartBank=(v&63)%cartBanks; }
        MapMemory();
    }
}

int CartRead(int a){
    if(cartOn!=0) if(cartType==15) if(a<0xdf00){ cartBank=0; MapMemory(); }
    return 0xff;
}

void Stall(){
    while(stI<stN){
        if(cy<stB[stI]) break;
        ++stI;
    }
    if(stI<stN) if(cy>=stA[stI]){ cy=stB[stI]; ++stI; }
    stallFrom=1000000;
    if(stI<stN) stallFrom=stA[stI];
}

// ---- ROMs ----------------------------------------------------------------------
char romBuf[8192];

// reads a ROM of n bytes into mem at o; 0 if it is not there
int LoadRom(char* name, int o, int n){
    FILE* f=fopen(name,"rb");
    if(f==0) return 0;
    int got=fread((void*)romBuf,1,n,f);
    fclose(f);
    if(got!=n) return 0;
    for(int i=0;i<n;++i){ int b=romBuf[i]; mem[o+i]=b&255; }
    return 1;
}

int openRoms=0;           // 1: the free Open ROMs, 0: the original ROMs from roms/

// The original Commodore ROMs if they are in roms/ (basic.rom, kernal.rom,
// chargen.rom), else the free MEGA65 Open ROMs, which are included.
int LoadRoms(){
    int ok=0;
    if(LoadRom("roms/basic.rom",O_BASIC,8192)!=0)
        if(LoadRom("roms/kernal.rom",O_KERNAL,8192)!=0)
            if(LoadRom("roms/chargen.rom",O_CHAR,4096)!=0) ok=1;
    if(ok!=0){ openRoms=0; return 1; }
    openRoms=1;
    if(LoadRom("roms/basic_generic.rom",O_BASIC,8192)==0) return 0;
    if(LoadRom("roms/kernal_generic.rom",O_KERNAL,8192)==0) return 0;
    if(LoadRom("roms/chargen_openroms.rom",O_CHAR,4096)==0) return 0;
    return 1;
}

// ---- power on / reset --------------------------------------------------------------
void VicReset();
void SidReset();

void ClearRam(){
    // the usual power-on pattern: 64 bytes of 0, 64 of FF, ...
    for(int i=0;i<65536;++i){ if((i&64)!=0) mem[i]=0xff; else mem[i]=0; }
    for(int i=0;i<1024;++i) colram[i]=(i*7)&15;
}

void ResetMachine(){
    portDir=0x2f; portData=0x37; portLast=0xff;
    cartBank=0;
    if(cartOn!=0) if(cartType==19){ cartExrom=0; cartGame=1; }
    MapMemory();
    mem[0]=PortRead(0); mem[1]=PortRead(1);
    CiaReset();
    BusFromC64(cPra[1],cDdra[1]);
    VicReset();
    SidReset();
    irqLine=0; nmiLevel=0; nmiPend=0;
    stN=0; stI=0; stallFrom=1000000;
    for(int i=0;i<64;++i) keyDown[i]=0;
    TapeRewind();
    CpuReset();
    DrvPower();
}

void InitMachine(){
    for(int p=0;p<16;++p){ rmap[p]=0; rio[p]=0; wio[p]=0; }
    fpPage=-1;
    for(int i=0;i<64;++i){ cartLo[i]=-1; cartHi[i]=-1; }
    for(int i=0;i<610304;++i) mem[i]=0;
    for(int i=0;i<8;++i){ stA[i]=0; stB[i]=0; }
    CpuClear();
    ClearRam();
}
