// pcat.h - the AT's own parts (pcat286.cpp): the 8042 keyboard controller
// (with the A20 gate and the CPU's reset), port 92h, the MC146818 CMOS
// clock, and a BIOS extension ROM that makes GLaBIOS (an XT BIOS) an AT's:
// INT 15h's extended memory and protected mode services, INT 1Ah's clock,
// INT 16h's functions for the AT's keyboard (05h, 10h-12h),
// the second PIC's interrupts, the resume after the CPU is reset (CMOS
// shutdown codes 5 and 0Ah), and the hard disk (pchd.h).
//
// The extension ROM's code only writes port ECh (its start) or EDh (its
// INT 13h, 15h, 16h, 19h and 1Ah) and returns; the emulator does the work then,
// as the VGA BIOS's (pcvgabios.h).

// ---------------------------------------------------------------- 8042

int kbcCmdB=0x45;           // the command byte: 0 IRQ 1, 2 system flag, 4 keyboard off
int kbcOut=0xDD;            // the output port: 0 CPU running, 1 A20
int kbcWant=0;              // the command whose data byte port 60h takes next (60h, D1h)
int kbcStat8=0;             // status bit 3: the last write was a command
int kbdWant=0;              // the keyboard's command whose parameter comes next (EDh, F3h)
int kbdOff=0;               // the keyboard disabled (F5h)
int kbrQ[8];                // the keyboard's replies, ahead of keys
int kbrN=0;
int a20=0;                  // the A20 gate
int p92=0;                  // port 92h

void AtResetCpu();

#ifdef CPU386
// GLaBIOS's POST times its DMA test (channel 0's terminal count) with a
// loop: faster than about 10 MHz it gives up. The POST runs at 8 MHz, the
// boot (INT 19h) brings the 386's speed back
int cpuMulRun=0;
void PostSpeed()
{
    if(cpuMulRun==0)cpuMulRun=cpuMul;
    cpuMul=(256*477)/(100*8);
}
void BootSpeed()
{
    if(cpuMulRun!=0)cpuMul=cpuMulRun;
    cpuMulRun=0;
}
#endif

void SetA20(int on)
{
    a20=on;
    if(on!=0)amask=EXT_TOP-1;
    else amask=(EXT_TOP-1)&~0x100000;
#ifdef CPU386
    fpLa=-1;
#endif
}

// a byte from the 8042 itself: straight into its output buffer (no IRQ)
void KbcReply(int v)
{
    kbdData=v;
    kbdFull=1;
}

// a reply of the keyboard: through the output buffer, as keys
void KbdReply(int v)
{
    if(kbrN<8)
    {
        kbrQ[kbrN]=v;
        kbrN++;
    }
    if(kbdFull==0)KbdSchedule(1000);
}

// KbdEvent's AT part: 1 when it gave a reply, or holds the keys
int KbcEvent()
{
    if(kbrN>0)
    {
        kbdData=kbrQ[0];
        for(int i=1;i<kbrN;i++)kbrQ[i-1]=kbrQ[i];
        kbrN--;
        kbdFull=1;
        if((kbcCmdB&1)!=0)PicIrq(1);
        return 1;
    }
    if(((kbcCmdB&16)!=0)||(kbdOff!=0))return 1;
    return 0;
}

void KbcSetOut(int v)
{
    kbcOut=v|1;
    SetA20((v>>1)&1);
    if((v&1)==0)AtResetCpu();
}

void KbcCommand(int c)
{
    kbcStat8=1;
    if(c==0x20)KbcReply(kbcCmdB);
    else if((c==0x60)||(c==0xD1))kbcWant=c;
    else if(c==0xAA)KbcReply(0x55);
    else if(c==0xAB)KbcReply(0x00);
    else if(c==0xAD)kbcCmdB=kbcCmdB|16;
    else if(c==0xAE)
    {
        kbcCmdB=kbcCmdB&~16;
        if(kbdFull==0)KbdSchedule(1000);
    }
    else if(c==0xC0)KbcReply(0xA0);
    else if(c==0xD0)KbcReply(kbcOut);
    else if(c==0xDD)SetA20(0);
    else if(c==0xDF)SetA20(1);
    else if(c==0xE0)KbcReply(0);
    else if(c>=0xF0)
    {
        // pulse the output port's low bits: bit 0 resets the CPU
        if((c&1)==0)AtResetCpu();
    }
}

// a byte written to port 60h: the data of a command, or to the keyboard
void KbcData(int v)
{
    kbcStat8=0;
    if(kbcWant==0x60)
    {
        kbcWant=0;
        kbcCmdB=v;
        if(kbdFull==0)KbdSchedule(1000);
        return;
    }
    if(kbcWant==0xD1)
    {
        kbcWant=0;
        KbcSetOut(v);
        return;
    }
    if(kbdWant!=0)
    {
        kbdWant=0;
        KbdReply(0xFA);
        return;
    }
    if((v==0xED)||(v==0xF3))
    {
        kbdWant=v;
        KbdReply(0xFA);
    }
    else if(v==0xEE)KbdReply(0xEE);
    else if(v==0xF2)
    {
        KbdReply(0xFA);
        KbdReply(0xAB);
        KbdReply(0x41);
    }
    else if(v==0xF4)
    {
        kbdOff=0;
        KbdReply(0xFA);
    }
    else if(v==0xF5)
    {
        kbdOff=1;
        KbdReply(0xFA);
    }
    else if(v==0xFF)
    {
        kbdOff=0;
        kbdHead=0;
        kbdTail=0;
        KbdReply(0xFA);
        KbdReply(0xAA);
    }
    else KbdReply(0xFA);
}

// ---------------------------------------------------------------- CMOS clock
// 64 bytes: the time and date (BCD, 24 hours), status A-D, the shutdown
// code (0Fh), the floppy drive types, the equipment, the memory sizes and
// their checksum. The clock counts the emulated seconds, from the host's
// clock (UTC) at power-on.

int cmos[128];
int cmosIdx=0;
int rtcSec=0;               // seconds into the day
int rtcDay=1;
int rtcMon=1;
int rtcYear=2026;
int rtcFrac=0;              // cycles toward the next second

int Bcd(int v)
{
    return ((v/10)<<4)|(v%10);
}

int UnBcd(int v)
{
    return (v>>4)*10+(v&15);
}

int MonthDays(int m, int y)
{
    if(m==2)
    {
        if(((y%4)==0)&&(((y%100)!=0)||((y%400)==0)))return 29;
        return 28;
    }
    if((m==4)||(m==6)||(m==9)||(m==11))return 30;
    return 31;
}

// 0 Sunday
int WeekDay()
{
    int y=rtcYear;
    int m=rtcMon;
    if(m<3)
    {
        m=m+12;
        y--;
    }
    int k=(rtcDay+(13*(m+1))/5+y+y/4-y/100+y/400)%7;
    return (k+6)%7;
}

void RtcTick()
{
    rtcSec++;
    if(rtcSec<86400)return;
    rtcSec=0;
    rtcDay++;
    if(rtcDay<=MonthDays(rtcMon,rtcYear))return;
    rtcDay=1;
    rtcMon++;
    if(rtcMon<=12)return;
    rtcMon=1;
    rtcYear++;
}

// the host's date and time (/proc/driver/rtc: "rtc_time : 12:38:31",
// "rtc_date : 2026-12-05"); a page keeps the defaults
int rtcNum[8];

void RtcFromHost()
{
    FILE* f=fopen("/proc/driver/rtc","rb");
    if(f==0)return;
    int n=0;
    int v=0;
    int digits=0;
    int c=fgetc(f);
    int line=0;
    while((c>=0)&&(line<2)&&(n<8))
    {
        if((c>='0')&&(c<='9'))
        {
            v=v*10+c-'0';
            digits=1;
        }
        else
        {
            if(digits!=0)
            {
                rtcNum[n]=v;
                n++;
            }
            v=0;
            digits=0;
            if(c==10)line++;
        }
        c=fgetc(f);
    }
    fclose(f);
    if(n>=6)
    {
        rtcSec=rtcNum[0]*3600+rtcNum[1]*60+rtcNum[2];
        rtcYear=rtcNum[3];
        rtcMon=rtcNum[4];
        rtcDay=rtcNum[5];
    }
}

int CmosRead(int i)
{
    if(i==0)return Bcd(rtcSec%60);
    if(i==2)return Bcd((rtcSec/60)%60);
    if(i==4)return Bcd(rtcSec/3600);
    if(i==6)return WeekDay()+1;
    if(i==7)return Bcd(rtcDay);
    if(i==8)return Bcd(rtcMon);
    if(i==9)return Bcd(rtcYear%100);
    if(i==0x32)return Bcd(rtcYear/100);
    if(i==0x0A)
    {
        // update in progress: the last 244 us of each second
        int r=0x26;
        if(rtcFrac+cT>CPU_HZ-1165)r=r|0x80;
        return r;
    }
    if(i==0x0C)return 0;
    if(i==0x0D)return 0x80;
    return cmos[i];
}

void CmosWrite(int i, int v)
{
    if(i==0)rtcSec=rtcSec-rtcSec%60+UnBcd(v);
    else if(i==2)rtcSec=rtcSec-((rtcSec/60)%60)*60+UnBcd(v)*60;
    else if(i==4)rtcSec=rtcSec%3600+UnBcd(v)*3600;
    else if(i==7)rtcDay=UnBcd(v);
    else if(i==8)rtcMon=UnBcd(v);
    else if(i==9)rtcYear=(rtcYear/100)*100+UnBcd(v);
    else if(i==0x32)rtcYear=UnBcd(v)*100+rtcYear%100;
    else if((i!=0x0C)&&(i!=0x0D))cmos[i]=v;
    if(rtcSec>=86400)rtcSec=0;
}

// the drive type of a floppy image (0 none, 1 360K, 2 1.2M, 3 720K, 4 1.44M)
int FloppyType(int size)
{
    if(size==0)return 4;
    if(size<=368640)return 1;
    if(size<=737280)return 3;
    if(size<=1228800)return 2;
    return 4;
}

int hdCount=0;              // hard disks (pchd.h)

// the configuration bytes and their checksum (10h-2Dh)
void CmosSetup()
{
    for(int i=0x0E;i<0x40;i++)cmos[i]=0;
    cmos[0x0A]=0x26;
    cmos[0x0B]=0x02;
    cmos[0x10]=(FloppyType(dskSize[0])<<4)|FloppyType(dskSize[1]);
    cmos[0x12]=0;
    if(hdCount>0)cmos[0x12]=0xF0;
    if(hdCount>1)cmos[0x12]=0xFF;
    cmos[0x19]=0;
    cmos[0x1A]=0;
    if(hdCount>0)cmos[0x19]=47;
    if(hdCount>1)cmos[0x1A]=47;
    // two floppy drives, a VGA (or a CGA: 80 columns)
    cmos[0x14]=0x41;
    if(vgaOn==0)cmos[0x14]=0x61;
    if(fpuOn!=0)cmos[0x14]=cmos[0x14]|2;
    cmos[0x15]=640&255;
    cmos[0x16]=640>>8;
    int ext=(EXT_TOP-0x100000)/1024;
    cmos[0x17]=ext&255;
    cmos[0x18]=ext>>8;
    cmos[0x30]=ext&255;
    cmos[0x31]=ext>>8;
    int s=0;
    for(int i=0x10;i<0x2E;i++)s=s+cmos[i];
    cmos[0x2E]=s>>8;
    cmos[0x2F]=s&255;
}

// once a frame: the clock
void AtFrame()
{
    rtcFrac=rtcFrac+FRAME_T;
    while(rtcFrac>=CPU_HZ)
    {
        rtcFrac=rtcFrac-CPU_HZ;
        RtcTick();
    }
}

// ---------------------------------------------------------------- the CPU's reset
// The 286 leaves protected mode only by a reset (the 8042's, port 92h's, or
// a triple fault). The BIOS then looks at CMOS byte 0Fh: 5 and 0Ah resume
// at the address in 40:67 (5 after an EOI and with the keyboard flushed);
// anything else is a reboot (a warm one if 40:72 says 1234h).

void AtResetCpu()
{
    int code=cmos[0x0F];
    CpuReset();
    if((code==5)||(code==0x0A))
    {
        cmos[0x0F]=0;
        if(code==5)
        {
            PicWrite(0,0x20,0x20);
            kbdFull=0;
        }
        ip=mem[0x467]|(mem[0x468]<<8);
        sr[1]=mem[0x469]|(mem[0x46A]<<8);
        sb[1]=sr[1]<<4;
        csb=sb[1];
    }
}

void CpuShutdown()
{
    AtResetCpu();
}

void AtReset()
{
    kbcCmdB=0x45;
    kbcOut=0xDD;
    kbcWant=0;
    kbcStat8=0;
    kbdWant=0;
    kbdOff=0;
    kbrN=0;
    p92=0;
    SetA20(0);
    cmosIdx=0;
}

// ---------------------------------------------------------------- ports

void AtRomInit();
void AtRomCall();

// 60h-EFh (PortIn's)
int AtIn(int port)
{
    if(port==0x60)
    {
        int v=kbdData;
        kbdFull=0;
        if((kbrN>0)||(kbdHead!=kbdTail))KbdSchedule(500);
        return v;
    }
    if(port==0x61)
    {
        // bit 4 toggles with each refresh (15 us), bit 5 is counter 2's output
        int v=ppiB&0xCF;
        if(((cT/72)&1)!=0)v=v|0x10;
        if(PitOut(2,cT)!=0)v=v|0x20;
        return v;
    }
    if(port==0x62)return PpiReadC();
    if(port==0x64)return (kbdFull&1)|(kbcCmdB&4)|0x10|(kbcStat8<<3);
    if(port==0x71)return CmosRead(cmosIdx);
    if(port==0x92)return (a20<<1)|(p92&1);
    if(port==0x89)return dmaPage[6];
    if(port==0x8A)return dmaPage[7];
    if(port==0x8B)return dmaPage[5];
    if(port==0x8F)return dmaPage[4];
    if((port>=0x80)&&(port<0x90))return 255;
    if((port>=0xC0)&&(port<0xE0))return Dma2Read(port);
    if((port>=0xA0)&&(port<0xA2))return PicRead(1,port);
    return 255;
}

// 60h-EFh (PortOut's): 1 when done here
// the coprocessor's error: IRQ 13
void FpuIrq()
{
    PicIrq(13);
}

int AtOut(int port, int v)
{
    // F0h: the coprocessor's busy latch cleared; F1h: it reset
    if(port==0xF0)return 1;
    if(port==0xF1)
    {
        FpuReset();
        return 1;
    }
    if(port==0x60)
    {
        KbcData(v);
        return 1;
    }
    if(port==0x64)
    {
        KbcCommand(v);
        return 1;
    }
    if(port==0x70)
    {
        cmosIdx=v&0x7F;
        nmiMask=v&0x80;
        return 1;
    }
    if(port==0x71)
    {
        CmosWrite(cmosIdx,v);
        return 1;
    }
    if(port==0x92)
    {
        SetA20((v>>1)&1);
        int up=(v&1)&~p92;
        p92=v&3;
        if(up!=0)AtResetCpu();
        return 1;
    }
    if((port>=0x80)&&(port<0x90))
    {
        // the DMA page registers, 8 bits
        if(port==0x81)dmaPage[2]=v;
        else if(port==0x82)dmaPage[3]=v;
        else if(port==0x83)dmaPage[1]=v;
        else if(port==0x87)dmaPage[0]=v;
        else if(port==0x89)dmaPage[6]=v;
        else if(port==0x8A)dmaPage[7]=v;
        else if(port==0x8B)dmaPage[5]=v;
        else if(port==0x8F)dmaPage[4]=v;
        return 1;
    }
    if((port>=0xA0)&&(port<0xA2))
    {
        PicWrite(1,port,v);
        return 1;
    }
    if((port>=0xC0)&&(port<0xE0))
    {
        Dma2Write(port,v);
        return 1;
    }
    if(port==0xEC)
    {
        RegsHiSave();
        AtRomInit();
        RegsHiMerge();
        return 1;
    }
    if(port==0xED)
    {
        RegsHiSave();
        AtRomCall();
        RegsHiMerge();
        return 1;
    }
    return 0;
}

// ---------------------------------------------------------------- the BIOS extension
// A 2K option ROM at E000:0 (GLaBIOS calls its start at boot, after its
// own POST). Each hooked interrupt's code: out 0EDh,al; jmp far [old
// vector]; iret. The emulator does the call on the OUT and goes on at the
// IRET, or lets it go on to the old vector (GLaBIOS's).

#define AR_SEG 0xE000
#define AR_SIZE 2048
#define AR_STUBS 0x10           // 8 bytes each: INT 13h 15h 19h 1Ah 16h
#define AR_IRQ 0x40             // the second PIC's interrupts
#define AR_IRQ9 0x50
#define AR_IRQ8 0x60
#define AR_IRQ13 0x70
#define AR_NINT 5               // the hooked interrupts
#define AR_CHAIN 0x80           // the old vectors, 4 bytes each
#define AR_CONF 0xA0            // INT 15h C0h's table
#define AR_HDP 0xC0             // the hard disks' parameter tables, 16 bytes each

int arInts[AR_NINT]={0x13,0x15,0x19,0x1A,0x16};

int ArHex(int c)
{
    if(c>='A')return c-'A'+10;
    return c-'0';
}

// bytes into the ROM at offset o, from pairs of hex digits
void ArBytes(int o, char* hex)
{
    int b=AR_SEG<<4;
    int i=0;
    while(hex[i]!=0)
    {
        int c=hex[i];
        if(c==' ')
        {
            i++;
            continue;
        }
        mem[b+o]=(ArHex(hex[i])<<4)|ArHex(hex[i+1]);
        o++;
        i=i+2;
    }
}

void AtRomMake()
{
    int b=AR_SEG<<4;
    for(int i=0;i<AR_SIZE;i++)mem[b+i]=0;
    mem[b]=0x55;
    mem[b+1]=0xAA;
    mem[b+2]=AR_SIZE/512;
    ArBytes(3,"E6EC CB");                              // out 0ECh,al; retf
    for(int k=0;k<AR_NINT;k++)
    {
        int o=AR_STUBS+k*8;
        int c=AR_CHAIN+k*4;
        ArBytes(o,"E6ED 2EFF2E");                      // out 0EDh,al; jmp far [cs:c]
        mem[b+o+5]=c&255;
        mem[b+o+6]=c>>8;
        mem[b+o+7]=0xCF;                               // iret
    }
    ArBytes(AR_IRQ,"50 B020 E6A0 E620 58 CF");         // EOI to both PICs
    ArBytes(AR_IRQ9,"50 B020 E6A0 58 CD0A CF");        // IRQ 9: INT 0Ah's
    ArBytes(AR_IRQ8,"50 B00C E670 E471 B020 E6A0 E620 58 CF");
    // IRQ 13, the coprocessor: its busy latch cleared (port F0h), EOI, and
    // INT 2 (where the PC's programs look for it, as on the XT's 8087)
    ArBytes(AR_IRQ13,"50 30C0 E6F0 B020 E6A0 E620 58 CD02 CF");
    // INT 15h C0h: 8 bytes, model FCh (an AT), submodel 1, two PICs, a CMOS clock
    ArBytes(AR_CONF,"0800 FC 01 00 60 00 00 00 00");
    int s=0;
    for(int i=0;i<AR_SIZE-1;i++)s=s+mem[b+i];
    mem[b+AR_SIZE-1]=(256-(s&255))&255;
}

void HdRomInit();

// the ROM's start (port ECh): the vectors, the second PIC, the clock
void AtRomInit()
{
    int b=AR_SEG<<4;
    for(int k=0;k<AR_NINT;k++)
    {
        int n=arInts[k];
        for(int j=0;j<4;j++)mem[b+AR_CHAIN+k*4+j]=mem[n*4+j];
        SetVector(n,AR_SEG,AR_STUBS+k*8);
    }
    for(int n=0x70;n<0x78;n++)SetVector(n,AR_SEG,AR_IRQ);
    SetVector(0x71,AR_SEG,AR_IRQ9);
    SetVector(0x70,AR_SEG,AR_IRQ8);
    SetVector(0x75,AR_SEG,AR_IRQ13);
    // the PICs cascaded, as an AT BIOS leaves them: 08h and 70h, IRQ 2 open
    int m0=picImr[0];
    PicWrite(0,0x20,0x11);
    PicWrite(0,0x21,0x08);
    PicWrite(0,0x21,0x04);
    PicWrite(0,0x21,0x01);
    PicWrite(0,0x21,m0&0xFB);
    PicWrite(1,0xA0,0x11);
    PicWrite(1,0xA1,0x70);
    PicWrite(1,0xA1,0x02);
    PicWrite(1,0xA1,0x01);
    // IRQ 13 open when there is a coprocessor
    if(fpuOn!=0)PicWrite(1,0xA1,0xDF); else PicWrite(1,0xA1,0xFF);
    // the time of day from the clock: 18.2065 ticks a second
    int t=rtcSec*18+(rtcSec*2065)/10000;
    for(int j=0;j<4;j++)mem[0x46C+j]=(t>>(j*8))&255;
    mem[0x470]=0;
    cmos[0x0F]=0;
    HdRomInit();
    cT+=2000;
}

// the flags the interrupt returns with (in its IRET frame): CF and ZF
void RetFlags(int cf, int zf)
{
    int a=LIN(sb[2]+((rg[4]+4)&65535),1);
    int f=mem[a]&~(CF|ZF);
    if(cf!=0)f=f|CF;
    if(zf!=0)f=f|ZF;
    mem[a]=f;
}

// INT 15h AH=87h: CX words from the source descriptor's base to the
// destination's (in the GDT at ES:SI), A20 on
void BlockMove()
{
    int g=LIN(sb[0]+(rg[6]&65535),0);
    int src=(mem[g+0x12]|(mem[g+0x13]<<8)|(mem[g+0x14]<<16))&(EXT_TOP-1);
    int dst=(mem[g+0x1A]|(mem[g+0x1B]<<8)|(mem[g+0x1C]<<16))&(EXT_TOP-1);
    int n=rg[1]*2;
    for(int i=0;i<n;i++)
    {
        int v=mem[(src+i)&(EXT_TOP-1)];
        WR((dst+i)&(EXT_TOP-1),v)
    }
    cT+=n;
    SetAH(0);
}

// INT 15h AH=89h: to protected mode with the GDT at ES:SI (its entries:
// the GDT, the IDT, DS ES SS CS), the PICs at BH and BL; returns to the
// caller with CS=30h
void ToProtected()
{
    int g=LIN(sb[0]+(rg[6]&65535),0);
#ifdef CPU386
    gdtL=mem[g+8]|(mem[g+9]<<8);
    gdtB=mem[g+10]|(mem[g+11]<<8)|(mem[g+12]<<16);
    idtL=mem[g+16]|(mem[g+17]<<8);
    idtB=mem[g+18]|(mem[g+19]<<8)|(mem[g+20]<<16);
#else
    dtr[0]=mem[g+8]|(mem[g+9]<<8);
    dtr[1]=mem[g+10]|(mem[g+11]<<8);
    dtr[2]=mem[g+12];
    dtr[3]=mem[g+16]|(mem[g+17]<<8);
    dtr[4]=mem[g+18]|(mem[g+19]<<8);
    dtr[5]=mem[g+20];
    idtBase=dtr[4]|(dtr[5]<<16);
#endif
    int m0=picImr[0];
    int m1=picImr[1];
    PicWrite(0,0x20,0x11);
    PicWrite(0,0x21,rg[3]>>8);
    PicWrite(0,0x21,0x04);
    PicWrite(0,0x21,0x01);
    PicWrite(0,0x21,m0);
    PicWrite(1,0xA0,0x11);
    PicWrite(1,0xA1,rg[3]&255);
    PicWrite(1,0xA1,0x02);
    PicWrite(1,0xA1,0x01);
    PicWrite(1,0xA1,m1);
    SetA20(1);
#ifdef CPU386
    int sa_=LIN(sb[2]+(rg[4]&65535),0);
    int nip=mem[sa_]|(mem[sa_+1]<<8);
    rg[4]=(rg[4]+6)&65535;
    SetCr(0,cr0|1);
    SetCpl(0);
    LoadSeg(3,0x18);
    LoadSeg(0,0x20);
    LoadSeg(2,0x28);
    if(ReadDesc(0x30)==0)SegLoadD(1,0x30);
    faultN=-1;
#else
    int nip=PW(sb[2]+rg[4]);
    rg[4]=(rg[4]+6)&65535;
    msw=msw|1;
    pe=1;
    cpl=0;
    SegLoad(3,0x18,DescAddr(0x18));
    SegLoad(0,0x20,DescAddr(0x20));
    SegLoad(2,0x28,DescAddr(0x28));
    SegLoad(1,0x30,DescAddr(0x30));
#endif
    ip=nip;
    fl=fl&~IFL;
    SetAH(0);
}

int Int15()
{
    int ah=rg[0]>>8;
    int al=rg[0]&255;
    if(ah==0x87)
    {
        BlockMove();
        RetFlags(0,1);
        return 1;
    }
    if(ah==0x88)
    {
        rg[0]=(EXT_TOP-0x100000)/1024;
        RetFlags(0,0);
        return 1;
    }
    if(ah==0x89)
    {
        ToProtected();
        return 2;
    }
    if(ah==0xC0)
    {
        sr[0]=AR_SEG;
        sb[0]=AR_SEG<<4;
        rg[3]=AR_CONF;
        SetAH(0);
        RetFlags(0,0);
        return 1;
    }
    if(ah==0x24)
    {
        // A20: 0 off, 1 on, 2 its state, 3 the ways (8042 and port 92h)
        if(al==0)SetA20(0);
        else if(al==1)SetA20(1);
        else if(al==2)SetAL(a20);
        else if(al==3)rg[3]=3;
        SetAH(0);
        RetFlags(0,0);
        return 1;
    }
    if((ah==0x90)||(ah==0x91)||(ah==0x86))
    {
        SetAH(0);
        RetFlags(0,0);
        return 1;
    }
    return 0;
}

int Int1A()
{
    int ah=rg[0]>>8;
    if(ah==2)
    {
        rg[1]=(CmosRead(4)<<8)|CmosRead(2);
        rg[2]=CmosRead(0)<<8;
    }
    else if(ah==3)
    {
        CmosWrite(4,rg[1]>>8);
        CmosWrite(2,rg[1]&255);
        CmosWrite(0,rg[2]>>8);
    }
    else if(ah==4)
    {
        rg[1]=(CmosRead(0x32)<<8)|CmosRead(9);
        rg[2]=(CmosRead(8)<<8)|CmosRead(7);
    }
    else if(ah==5)
    {
        CmosWrite(0x32,rg[1]>>8);
        CmosWrite(9,rg[1]&255);
        CmosWrite(8,rg[2]>>8);
        CmosWrite(7,rg[2]&255);
    }
    else if((ah==6)||(ah==7))
    {
        // no alarm
        RetFlags(1,0);
        return 1;
    }
    else return 0;
    RetFlags(0,0);
    return 1;
}

// INT 16h: what an AT's BIOS (from 1986, the enhanced keyboard's) has and
// GLaBIOS (an XT's: 00h-02h only) has not. 10h and 11h, its 00h and 01h
// for the enhanced keyboard, go on to GLaBIOS's as those; 12h gives the
// shift keys of 40:17, 40:18 and 40:96; 05h puts a key in the buffer;
// 03h, the typematic rate, is taken and ignored. Programs that ask for 11h
// see a key always waiting on an XT BIOS, which leaves the flags as they
// were: Open Cubic Player waits for it forever.
int Int16()
{
    int ah=(rg[0]>>8)&255;
    if((ah==0x10)||(ah==0x11))
    {
        SetAH(ah-0x10);
        return 0;
    }
    if(ah==0x12)
    {
        int m18=mem[0x418];
        int m96=mem[0x496];
        SetAL(mem[0x417]);
        SetAH((m18&0x73)|(m96&0x0C)|((m18&4)<<5));
        return 1;
    }
    if(ah==0x05)
    {
        int head=mem[0x41A]|(mem[0x41B]<<8);
        int tail=mem[0x41C]|(mem[0x41D]<<8);
        int start=mem[0x480]|(mem[0x481]<<8);
        int end=mem[0x482]|(mem[0x483]<<8);
        if(start==0)
        {
            start=0x1E;
            end=0x3E;
        }
        int nt=tail+2;
        if(nt>=end)nt=start;
        if(nt==head)
        {
            SetAL(1);
            return 1;
        }
        mem[0x400+tail]=rg[1]&255;
        mem[0x401+tail]=(rg[1]>>8)&255;
        mem[0x41C]=nt&255;
        mem[0x41D]=nt>>8;
        SetAL(0);
        return 1;
    }
    if(ah==0x03)return 1;
    return 0;
}

int Int13();
int Int19();

// port EDh: one of the hooked interrupts (which: the stub IP is in)
void AtRomCall()
{
    int k=(ip-2-AR_STUBS)>>3;
    int done=0;
    cT+=200;
    if(k==0)done=Int13();
    else if(k==1)done=Int15();
    else if(k==2)
    {
        // the boot: GLaBIOS's POST masked IRQ 2 (the second PIC) again
        PicWrite(0,0x21,picImr[0]&0xFB);
#ifdef CPU386
        BootSpeed();
#endif
        done=Int19();
    }
    else if(k==3)done=Int1A();
    else if(k==4)done=Int16();
    // done: to the stub's IRET; 2: it went elsewhere
    if(done==1)ip=AR_STUBS+k*8+7;
}
