// pcxt.cpp - an IBM PC/XT (5160) emulator: 8088 at 4.77 MHz (or an 80286),
// 640K, VGA or CGA, two floppy drives, the PC speaker, a serial mouse on
// COM1 (pcserial.h) and a Sound Blaster (pcsb.h, pcopl.h). It boots GLaBIOS
// (roms/) and the FreeDOS floppy (disks/freedos.img). See README.md.
//
//   Scinc pcxt.cpp [-a disk] [-b disk] [-s scale] [-286 [MHz]] [-cga] [-sb none|pro] [-f] [-q]
//
// A disk is a floppy image (.img .ima ...: 160K to 1.44M), a .zip with one,
// or a URL of either; any other file dropped on the window is copied into
// the root folder of the disk in drive B (pcfat.h). F12 opens the
// emulator's menu (disks, new empty ones, reset, speed, sound, window); F11
// switches turbo. Every other key goes to the PC. A click on the picture
// captures the mouse for the PC (F12 lets it go).
// Needs the helper libraries ../drop and ../net (pcxt-nodrop.cpp doesn't).
#include <stdio.h>
#define G_SCREEN_WIDTH 640
#define G_SCREEN_HEIGHT 200
#define G_SCREEN_SCALE 1
#define G_SCREEN_MODE 1
#define NO_GREEDY_EVENT
#include "sound.h"
#include "graphics.h"
#include "../../ws.h"
Graph g;

typedef char* pchar;

#include "pcfont.h"
#include "pcmachine.h"
#include "pcfdc.h"
#include "pcvideo.h"
#include "pcvga.h"
#include "pcvgabios.h"
#include "pcsound.h"
#include "pcserial.h"
// the CPU's fetch macros are done with: FB and FW are the file buffer's
// readers from here on (as zxzip.h wants them)
#undef FB
#undef FW

#ifndef PC_NODROP
#define PC_DROP
#define DROP_DL "../drop/drop_dl"
#include "../drop/drop.h"
#define HTTP_DL "../net/http_dl"
#include "../net/http.h"
#endif

int frameNo=0;
int turbo=0;
int quit=0;
int winScale=2;
float remadeAt=-10;

// ---------------------------------------------------------------- messages

char osdMsg[128];
int osdFrames=0;

void Osd(char* s)
{
    int i=0;
    while(s[i]!=0&&i<127)
    {
        osdMsg[i]=s[i];
        i++;
    }
    osdMsg[i]=0;
    osdFrames=240;
    printf("%s\n",osdMsg);
}

// ---------------------------------------------------------------- files
// A file (read, downloaded or dropped) is held in fbuf/fbLen first.

char* fbuf;
int fbLen=0;

int ReadWholeFile(char* name)
{
    FILE* f=fopen(name,"rb");
    if(f==0)return 0;
    fseek(f,0,SEEK_END);
    int size=ftell(f);
    fseek(f,0,SEEK_SET);
    if(fbLen>0)free((void*)fbuf);
    fbuf=(char*)malloc(size+16);
    fbLen=fread((void*)fbuf,1,size,f);
    fclose(f);
    return 1;
}

int FB(int i)
{
    if(i>=fbLen)return 0;
    int v=fbuf[i];
    return v&255;
}

int FW(int i)
{
    return FB(i)|(FB(i+1)<<8);
}

#ifdef PCAT
#include "fpu287.h"
#include "pcat.h"
#include "pchd.h"
#endif
#include "pcopl.h"
#include "pcsb.h"

int EndsWith(char* s, char* e)
{
    int n=0;
    while(s[n]!=0)n++;
    int m=0;
    while(e[m]!=0)m++;
    if(m>n)return 0;
    for(int i=0;i<m;i++)
    {
        int a=s[n-m+i];
        if(a>='A'&&a<='Z')a=a+32;
        if(a!=e[i])return 0;
    }
    return 1;
}

// the names of disk images in a zip
int KnownName(char* s)
{
    if(EndsWith(s,".img")!=0)return 1;
    if(EndsWith(s,".ima")!=0)return 1;
    if(EndsWith(s,".dsk")!=0)return 1;
    if(EndsWith(s,".vfd")!=0)return 1;
    if(EndsWith(s,".flp")!=0)return 1;
    if(EndsWith(s,".360")!=0)return 1;
    if(EndsWith(s,".720")!=0)return 1;
    return 0;
}

#include "../zxspectrum/zxzip.h"

// the part of a path after the last / (or \)
void BaseName(char* path, char* out)
{
    int s=0;
    int i=0;
    while(path[i]!=0)
    {
        if(path[i]=='/'||path[i]==92)s=i+1;
        i++;
    }
    int n=0;
    while(path[s+n]!=0&&n<200)
    {
        out[n]=path[s+n];
        n++;
    }
    out[n]=0;
}

#include "pcfat.h"

// Puts the image in fbuf into drive d. name: the file it came from (it is
// saved back there); a downloaded or dropped one is saved in disks/.
int InsertBuffer(int d, char* name, int fromFile)
{
    char m[128];
    char base[256];
    BaseName(name,base);
    if(IsZip()!=0)
    {
        if(UnzipBest()==0)
        {
            Osd("no disk image in the zip");
            return 0;
        }
        BaseName(zipName,base);
        fromFile=0;
    }
    if(fbLen>DISK_MAX||DiskGeometry(d,fbLen)==0)
    {
        snprintf(m,128,"%s is not a floppy image (%d bytes)",base,fbLen);
        Osd(m);
        return 0;
    }
    for(int i=0;i<fbLen;i++)dsk[d*DISK_MAX+i]=FB(i);
    dskDirty[d]=0;
    // where it is saved
    char path[256];
    if(fromFile!=0)snprintf(path,256,"%s",name);
    else snprintf(path,256,"disks/%s",base);
    int k=0;
    while(path[k]!=0&&k<255)
    {
        dskName[d*256+k]=path[k];
        k++;
    }
    dskName[d*256+k]=0;
    snprintf(m,128,"%c: %s (%dK)",'A'+d,base,fbLen/1024);
    Osd(m);
    return 1;
}

void SetDiskName(int d, char* path)
{
    int k=0;
    while(path[k]!=0&&k<255)
    {
        dskName[d*256+k]=path[k];
        k++;
    }
    dskName[d*256+k]=0;
}

// writes drive d's disk to its file (in a page: the page's storage) and
// lists it for the menu's O; 1 done
int SaveDisk(int d)
{
    char path[256];
    char m[300];
    snprintf(path,256,"%s",&dskName[d*256]);
    FILE* f=fopen(path,"wb");
    if(f==0)
    {
        snprintf(m,300,"cannot write %s",path);
        Osd(m);
        return 0;
    }
    char* b=(char*)malloc(dskSize[d]);
    for(int i=0;i<dskSize[d];i++)b[i]=dsk[d*DISK_MAX+i];
    fwrite((void*)b,1,dskSize[d],f);
    fclose(f);
    free((void*)b);
    dskDirty[d]=0;
    ListAdd(path);
    return 1;
}

// N: an empty formatted disk of format k in drive d, saved at once as
// disks/newN.img (the first N free)
void NewDisk(int d, int k)
{
    char path[256];
    int n=1;
    while(n<1000)
    {
        snprintf(path,256,"disks/new%d.img",n);
        FILE* f=fopen(path,"rb");
        if(f==0)break;
        fclose(f);
        n++;
    }
    FatFormat(d,k);
    SetDiskName(d,path);
    SaveDisk(d);
    newKind=k;
    char m[300];
    snprintf(m,300,"%c: a new empty %dK disk, saved as %s",'A'+d,fmtSize[k]/1024,path);
    Osd(m);
}

// a file for drive d (dropped, picked, typed or downloaded; in fbuf): a
// disk image goes into the drive, any other file is copied to the root
// folder of the disk in it (a new empty one if the drive is empty), and
// that disk is saved
#ifdef PCAT
int HdInsert(char* name, int fromFile);
#endif

int TakeFile(int d, char* name, int fromFile)
{
#ifdef PCAT
    // d 2: the hard disk (the menu's H); an image bigger than a floppy with
    // a partition table (dropped, say) goes there too
    if(d==2)return HdInsert(name,fromFile);
    if((fbLen>DISK_MAX)&(FB(510)==0x55)&(FB(511)==0xAA))return HdInsert(name,fromFile);
#endif
    if(IsZip()!=0)
    {
        if(UnzipBest()!=0)return InsertBuffer(d,zipName,0);
    }
    else
    {
        int image=KnownName(name);
        if(fbLen<=DISK_MAX)
        {
            // a floppy's size and a boot sector: an image whatever its name
            int sz=0;
            for(int k=0;k<4;k++)
            {
                if(fbLen==fmtSize[k])sz=1;
            }
            if((fbLen==163840)|(fbLen==184320)|(fbLen==327680))sz=1;
            if(sz!=0)
            {
                if((FB(510)==0x55)&(FB(511)==0xAA))image=1;
                if((FB(0)==0xEB)|(FB(0)==0xE9))image=1;
            }
        }
        if(image!=0)
        {
            if(InsertBuffer(d,name,fromFile)==0)return 0;
#ifdef __JS__
            // a page keeps it in its storage (O opens it again)
            if(listing!=0)SaveDisk(d);
#else
            if(fromFile!=0)ListAdd(name);
#endif
            return 1;
        }
    }
    if(fbLen>DISK_MAX)
    {
        Osd("the file is bigger than a floppy");
        return 0;
    }
    if(dskSize[d]==0)NewDisk(d,newKind);
    if(FatAddFile(d,name)==0)return 0;
    SaveDisk(d);
    return 1;
}

int InsertFile(int d, char* path)
{
    if(ReadWholeFile(path)==0)
    {
        char m[128];
        snprintf(m,128,"cannot open %s",path);
        Osd(m);
        return 0;
    }
    return TakeFile(d,path,1);
}

void Eject(int d)
{
    DiskEject(d);
    dskName[d*256]=0;
    if(d==0)Osd("A: empty");
    else Osd("B: empty");
}

// writes the changed disks back to their files
void SaveDisks()
{
    int n=0;
    for(int d=0;d<2;d++)
    {
        if(dskSize[d]>0&&dskDirty[d]!=0)
        {
            if(SaveDisk(d)==0)return;
            char m[300];
            snprintf(m,300,"saved %s",&dskName[d*256]);
            Osd(m);
            n++;
        }
    }
#ifdef PCAT
    if(HdSave()!=0)
    {
        char hm[300];
        snprintf(hm,300,"saved %s",hdName);
        Osd(hm);
        n++;
    }
#endif
    if(n==0)Osd("no disk has changed");
}

// ---------------------------------------------------------------- reset

int LoadRom(char* path)
{
    FILE* f=fopen(path,"rb");
    if(f==0)return 0;
    int n=0;
    int c=fgetc(f);
    while(c>=0&&n<8192)
    {
        mem[0xFE000+n]=c;
        n++;
        c=fgetc(f);
    }
    fclose(f);
    return n;
}

void MachineReset()
{
    CpuReset();
    PitReset();
    DmaReset();
    FdcReset();
    PicReset();
    ComReset();
    SbReset();
    irqLine=0;
    kbdHead=0;
    kbdTail=0;
    kbdFull=0;
    kbdAt=NEVER;
    ppiB=0;
    fdcDor=0;
    cgaMode=0x29;
    cgaFull=1;
    if(vgaOn!=0)VgaReset();
    SoundInit();
#ifdef PCAT
    AtReset();
    HdReset();
    FpuReset();
#endif
#ifdef CPU386
    PostSpeed();
#endif
}

void PowerOn()
{
    for(int i=0;i<0xA0000;i++)mem[i]=0;
    for(int i=0xA0000;i<0xFE000;i++)mem[i]=255;
    for(int i=0xB8000;i<0xC0000;i++)mem[i]=0;
#ifdef PCAT
    for(int i=0x100000;i<EXT_TOP;i++)mem[i]=0;
    AtRomMake();
    CmosSetup();
#endif
    if(vgaOn!=0)
    {
        VgaRomMake();
        ppiSwHigh=0x04;
    }
    else ppiSwHigh=0x06;
    MachineReset();
}

#ifdef PCAT
// the image in fbuf (picked, typed, dropped by H or downloaded) becomes drive
// C; drive A is emptied and the PC reset, so that it boots from C. W writes
// it to its file (a downloaded or picked one: disks/ natively, the page's
// storage in a page, where only a small one fits)
int HdInsert(char* name, int fromFile)
{
    char base[256];
    char path[256];
    char m[300];
    BaseName(name,base);
    if(fbLen<64*1024)
    {
        snprintf(m,300,"%s is not a hard disk image (%d bytes)",base,fbLen);
        Osd(m);
        return 0;
    }
    if(fromFile!=0)snprintf(path,256,"%s",name);
#ifdef __JS__
    else snprintf(path,256,"%s",base);
#else
    else snprintf(path,256,"disks/%s",base);
#endif
    char* old=hdBuf;
    int had=hdCount;
    HdTake(path);
    if(had!=0)free((void*)old);
    DiskEject(0);
    dskName[0]=0;
    PowerOn();
    snprintf(m,300,"C: %s (%dK); A: emptied, reset: it boots from C",base,hdSize/1024);
    Osd(m);
    return 1;
}
#endif

// ---------------------------------------------------------------- the CPU

// 0: the 8088 at 4.77 MHz; or a 286 (real mode, on the XT's bus) at this
// many MHz. A 286 needs about a third of the 8088's cycles for the same
// instructions (the core counts the 8088's), at its own clock. Up to 10:
// faster, GLaBIOS's POST ends before DMA channel 0 (the refresh) reaches its
// terminal count, and it stops with "POST Error 0400 DMA".
int cpuMHz=0;

#ifdef CPU386
// the 386 at 16, 20, 25 or 33 MHz (the core counts the 386's clocks)
void SetCpu(int mhz)
{
    if(mhz<16)mhz=16;
    cpuMHz=mhz;
    cpuMul=(256*477)/(100*mhz);
    fpuMul=2;
    cpuMulRun=0;
}
#else
void SetCpu(int mhz)
{
#ifdef PCAT
    if(mhz==0)mhz=6;
#endif
    cpuMHz=mhz;
    if(mhz==0)
    {
        cpu286=0;
        cpuMul=256;
        return;
    }
    cpu286=1;
    cpuMul=(256*477)/(300*mhz);
}
#endif

// ---------------------------------------------------------------- a frame

// the picture of the card, into disp
void VideoFrame()
{
    if(vgaOn!=0)VgaFrame(); else CgaFrame();
}

void RunFrame(int render, int audio)
{
    while(cT<FRAME_T)
    {
        int t=FRAME_T;
        if(pitIrqAt<t)t=pitIrqAt;
        if(kbdAt<t)t=kbdAt;
        if(fdcAt<t)t=fdcAt;
        if(comAt<t)t=comAt;
        if(sbAt<t)t=sbAt;
#ifdef PCAT
        if(hdAt<t)t=hdAt;
#endif
        if(t>cT)CpuRun(t);
        if(cT>=pitIrqAt)
        {
            PicIrq(0);
            PitSchedule();
        }
        if(cT>=kbdAt)KbdEvent();
        if(cT>=fdcAt)FdcEvent();
        if(cT>=comAt)ComEvent();
        if(cT>=sbAt)SbEvent();
#ifdef PCAT
        if(cT>=hdAt)HdEvent();
#endif
    }
    SoundFrame(audio);
#ifdef PCAT
    AtFrame();
#endif
    if(render!=0)VideoFrame();
    if(vgaOn!=0)VgaNextFrame();
    DmaRefresh();
    // move every time stamp back by a frame
    cT=cT-FRAME_T;
    dmaRefT=dmaRefT-FRAME_T;
    for(int c=0;c<3;c++)pitT[c]=pitT[c]-FRAME_T;
    if(pitIrqAt!=NEVER)pitIrqAt=pitIrqAt-FRAME_T;
    if(kbdAt!=NEVER)kbdAt=kbdAt-FRAME_T;
    if(fdcAt!=NEVER)fdcAt=fdcAt-FRAME_T;
    if(comAt!=NEVER)comAt=comAt-FRAME_T;
    SbFrameEnd();
#ifdef PCAT
    if(hdAt!=NEVER)hdAt=hdAt-FRAME_T;
#endif
    PitRebase();
    frameNo++;
}

// ---------------------------------------------------------------- keys
// host key code -> XT scan code (set 1); 0 = none

int letterScan[26]={0x1E,0x30,0x2E,0x20,0x12,0x21,0x22,0x23,0x17,0x24,0x25,0x26,0x32,
                    0x31,0x18,0x19,0x10,0x13,0x1F,0x14,0x16,0x2F,0x11,0x2D,0x15,0x2C};

int ScanCode(int k)
{
    if(k>='a'&&k<='z')
    {
        return letterScan[k-'a'];
    }
    if(k>='1'&&k<='9')return k-'1'+2;
    switch(k)
    {
        case '0': return 0x0B;
        case '-': return 0x0C;
        case '=': return 0x0D;
        case '[': return 0x1A;
        case ']': return 0x1B;
        case ';': return 0x27;
        case 39: return 0x28;
        case '`': return 0x29;
        case 92: return 0x2B;
        case ',': return 0x33;
        case '.': return 0x34;
        case '/': return 0x35;
        case ' ': return 0x39;
        case 1000: return 0x01;
        case 4008: return 0x0E;
        case 4010: return 0x0F;
        case 4013: return 0x1C;
        case 5013: return 0x1C;
        case 3000: return 0x1D;
        case 3001: return 0x1D;
        case 3004: return 0x2A;
        case 3005: return 0x36;
        case 3002: return 0x38;
        case 3003: return 0x38;
        case 3010: return 0x3A;
        case 5099: return 0x45;
        case 2021: return 0x46;
        case 2020: return 0x37;
        case 5101: return 0x37;
        case 4006: return 0x47;
        case 4000: return 0x48;
        case 4004: return 0x49;
        case 5102: return 0x4A;
        case 4002: return 0x4B;
        case 4003: return 0x4D;
        case 5103: return 0x4E;
        case 4007: return 0x4F;
        case 4001: return 0x50;
        case 4005: return 0x51;
        case 4012: return 0x52;
        case 4011: return 0x53;
        case 5007: return 0x47;
        case 5008: return 0x48;
        case 5009: return 0x49;
        case 5004: return 0x4B;
        case 5005: return 0x4C;
        case 5006: return 0x4D;
        case 5001: return 0x4F;
        case 5002: return 0x50;
        case 5003: return 0x51;
        case 5000: return 0x52;
        case 5010: return 0x53;
        case 5100: return 0x35;
    }
    if(k>=2001&&k<=2010)return 0x3B+k-2001;
    return 0;
}

// a key the host has no code for comes with the character it types: that
// character's scan code then, with Shift around it if it needs it (US
// layout)
char* shiftedChars="!@#$%^&*()_+{}:\"~|<>?";
char* plainChars="1234567890-=[];'`\\,./";
int charNeeded=0;           // a key went down without a code: use its CHAR
int shiftHeld=0;
int keyDown[128];           // the PC's keys held, by scan code
int keyE0[128];             // held as a grey key (the AT's E0h before it)
int charScan=0;             // the scan code a CHAR pressed (its key is held)

// the AT's 101 key keyboard sends its grey keys (the arrows, Insert to Page
// Down, the right Ctrl and Alt, the keypad's Enter and /) with E0h before
// their codes: programs that read the keyboard themselves tell them apart
// from the keypad's by it (the XT's 83 keys have none)
int GreyKey(int k)
{
#ifdef PCAT
    if(k>=4000&&k<=4007)return 1;
    if(k==4011||k==4012||k==3001||k==3003||k==5013||k==5100)return 1;
#endif
    return 0;
}

// a key goes down or up on the PC's keyboard (a break only for a key down)
void KeyMakeE(int sc, int grey)
{
    keyDown[sc]=1;
    keyE0[sc]=grey;
    if(grey!=0)KbdPush(0xE0);
    KbdPush(sc);
}

void KeyMake(int sc)
{
    KeyMakeE(sc,0);
}

void KeyBreak(int sc)
{
    if(keyDown[sc]==0)return;
    keyDown[sc]=0;
    if(keyE0[sc]!=0)KbdPush(0xE0);
    keyE0[sc]=0;
    KbdPush(sc|128);
}

// all keys up (the menu opens, the window loses the keyboard)
void KeysUp()
{
    for(int i=0;i<128;i++)KeyBreak(i);
    shiftHeld=0;
}

// the scan code of a character, or 0; *shift: 1 if it needs Shift
int CharScan(int c, int* shift)
{
    int sc=0;
    shift[0]=0;
    if(c==10)sc=0x1C;
    else if(c==9)sc=0x0F;
    else if(c>='A'&&c<='Z')
    {
        sc=letterScan[c-'A'];
        shift[0]=1;
    }
    else if(c>='a'&&c<='z')sc=letterScan[c-'a'];
    else
    {
        for(int i=0;shiftedChars[i]!=0;i++)
        {
            if(shiftedChars[i]==c)
            {
                sc=ScanCode(plainChars[i]);
                shift[0]=1;
            }
        }
        if(sc==0)sc=ScanCode(c);
    }
    return sc;
}

void TypeChar(int c);

// a key the host gave only as a character: down now, up with the host's
// key up (as Alt+F comes: Alt held, then the F key that types 'f'); one
// that needs Shift is typed at once, Shift around it
void CharKeyDown(int c)
{
    int sh=0;
    int sc=CharScan(c,&sh);
    if(sc==0)return;
    if(sh!=0&&shiftHeld==0)
    {
        TypeChar(c);
        return;
    }
    KeyMake(sc);
    charScan=sc;
}

void TypeChar(int c)
{
    int sh=0;
    int sc=CharScan(c,&sh);
    if(sc==0)return;
    if(sh!=0)
    {
        if(shiftHeld==0)KbdPush(0x2A);
    }
    KbdPush(sc);
    KbdPush(sc|128);
    if(sh!=0)
    {
        if(shiftHeld==0)KbdPush(0xAA);
    }
}

// text to type (pasted, or -k): a character every other frame, so the
// BIOS's 16 key buffer keeps up. With typeRaw (-k) {hh} sends scan code
// hh itself, e.g. {38}{21}{a1}{b8} for Alt+F, and {--} waits a second.
char typeBuf[8192];
int typeLen=0;
int typePos=0;
int typeRaw=0;
int typeWait=0;

int HexDigit(int c)
{
    if(c>='0'&&c<='9')return c-'0';
    if(c>='a'&&c<='f')return c-'a'+10;
    if(c>='A'&&c<='F')return c-'A'+10;
    return -1;
}

void TypeText(char* s)
{
    typeLen=0;
    typePos=0;
    int i=0;
    while(s[i]!=0&&typeLen<8190)
    {
        int c=s[i];
        if(c!=13)
        {
            typeBuf[typeLen]=c;
            typeLen++;
        }
        i++;
    }
}

void TypeMore()
{
    if(typePos>=typeLen)return;
    if(typeWait>0)
    {
        typeWait--;
        return;
    }
    if((frameNo&1)!=0)return;
    if(((kbdTail-kbdHead)&63)>8)return;
    int c=typeBuf[typePos];
    if(typeRaw!=0&&c=='{'&&typePos+1<typeLen&&typeBuf[typePos+1]=='M')
    {
        // {Mdx,dy,b}: the mouse moved by dx, dy with buttons b (tests)
        int mv[3];
        mv[0]=0;
        mv[1]=0;
        mv[2]=0;
        int k=0;
        int sg=1;
        int num=0;
        int p=typePos+2;
        while(p<=typeLen)
        {
            int d=0;
            if(p<typeLen)d=typeBuf[p];
            if(d=='-')sg=-1;
            else if(d>='0'&&d<='9')num=num*10+d-'0';
            else
            {
                if(k<3)mv[k]=sg*num;
                k++;
                num=0;
                sg=1;
                if(d=='}'||p>=typeLen)break;
            }
            p++;
        }
        MouseMotion(mv[0],mv[1],mv[2]);
        typePos=p+1;
        return;
    }
    if(typeRaw!=0&&c=='{'&&typePos+3<typeLen)
    {
        if(typeBuf[typePos+1]=='-'&&typeBuf[typePos+3]=='}')
        {
            typeWait=60;
            typePos+=4;
            return;
        }
        if(typeBuf[typePos+3]=='}')
        {
            KbdPush(HexDigit(typeBuf[typePos+1])*16+HexDigit(typeBuf[typePos+2]));
            typePos+=4;
            return;
        }
    }
    TypeChar(c);
    typePos++;
}

// ---------------------------------------------------------------- the menu
// F12: the emulator's menu over the screen. A and B ask for a file (or
// URL) for that drive in a line below; in a page they open the browser's
// file picker.

int menuOn=0;
int prompt=-1;              // the drive a file name is typed for, or -1
char promptBuf[256];
int promptLen=0;
int dropDrive=1;            // where dropped and pasted disks go
int pickDrive=-1;           // the drive the page's file picker fills

void SetScale(int s);

#ifdef PC_DROP
char dropWhat[2048];
int dlId=0;                 // the download running, 0 = none
int dlProxied=0;            // it already goes through the page's server
int dlDrive=1;
char dlUrl[2048];
char dlName[256];

int LooksLikeUrl(char* s)
{
    if(s[0]=='h'&&s[1]=='t'&&s[2]=='t'&&s[3]=='p')return 1;
    return 0;
}

void StartDownload(int d, char* url)
{
    if(dlId!=0)HttpFree(dlId);
    int n=0;
    while(url[n]!=0&&n<2040)
    {
        dlUrl[n]=url[n];
        n++;
    }
    dlUrl[n]=0;
    // the file name: the end of the path, without ?query
    int s=0;
    int e=0;
    while(dlUrl[e]!=0&&dlUrl[e]!='?'&&dlUrl[e]!='#')
    {
        if(dlUrl[e]=='/')s=e+1;
        e++;
    }
    int k=0;
    while(s+k<e&&k<200)
    {
        dlName[k]=dlUrl[s+k];
        k++;
    }
    dlName[k]=0;
    if(k==0)snprintf(dlName,256,"download.img");
    dlDrive=d;
    dlProxied=0;
    dlId=HttpGet(dlUrl);
    if(dlId==0)
    {
        Osd("cannot download (no HTTP library)");
        return;
    }
    char m[128];
    snprintf(m,128,"downloading %s",dlName);
    Osd(m);
}

void PollDownload()
{
    if(dlId==0)return;
    int st=HttpStatus(dlId);
    if(st==0)return;
    if(st==200)
    {
        int n=HttpBodySize(dlId);
        char* b=(char*)malloc(n+16);
        HttpRead(dlId,b,n+1);
        HttpFree(dlId);
        dlId=0;
        if(fbLen>0)free((void*)fbuf);
        fbuf=b;
        fbLen=n;
        TakeFile(dlDrive,dlName,0);
        return;
    }
    // a network error (in a page also: the site doesn't allow downloads
    // from other pages): once more through the page's own server
    if(st<0&&dlProxied==0)
    {
        char via[2300];
        if(DropProxyUrl(dlUrl,via,2300)>0)
        {
            HttpFree(dlId);
            dlId=HttpGet(via);
            dlProxied=1;
            return;
        }
    }
    HttpFree(dlId);
    dlId=0;
    char m[128];
    if(st<0)snprintf(m,128,"download failed: %s",dlName);
    else snprintf(m,128,"download failed: HTTP %d",st);
    Osd(m);
}

void PollDrops()
{
    PollDownload();
    int k=DropPoll(dropWhat,2048);
    while(k!=DROP_NONE)
    {
        int d=dropDrive;
        if(k==DROP_DATA)
        {
            // in a page the picker's file goes where it was asked for
            if(pickDrive>=0)d=pickDrive;
            // (a picker left open for C and a floppy dropped meanwhile)
            if((d==2)&&(DropDataSize()<=DISK_MAX))d=dropDrive;
            int n=DropDataSize();
            char* b=(char*)malloc(n+16);
            DropData(b,n+1);
            if(fbLen>0)free((void*)fbuf);
            fbuf=b;
            fbLen=n;
            TakeFile(d,dropWhat,0);
            pickDrive=-1;
        }
        if(k==DROP_FILE)InsertFile(d,dropWhat);
        if(k==DROP_URL)StartDownload(d,dropWhat);
        if(k==DROP_TEXT)
        {
            // other pasted text is typed in
            if(dropWhat[0]!=0)
            {
                TypeText(dropWhat);
                typeRaw=0;
                Osd("typing the pasted text");
            }
        }
        k=DropPoll(dropWhat,2048);
    }
}
#endif

void OpenPrompt(int d)
{
    menuOn=0;
#ifdef __JS__
    pickDrive=d;
    DropPick();
#else
    prompt=d;
    promptLen=0;
    promptBuf[0]=0;
#endif
}

void PromptKey(int c)
{
    if(c==1000)
    {
        prompt=-1;
        return;
    }
    if(c==4008)
    {
        if(promptLen>0)
        {
            promptLen--;
            promptBuf[promptLen]=0;
        }
        return;
    }
    if(c==4013||c==5013)
    {
        int d=prompt;
        prompt=-1;
        if(promptLen==0)return;
#ifdef PC_DROP
        if(LooksLikeUrl(promptBuf)!=0)
        {
            StartDownload(d,promptBuf);
            return;
        }
#endif
        InsertFile(d,promptBuf);
    }
}

void PromptChar(int c)
{
    if(c<32||c>126)return;
    if(promptLen<250)
    {
        promptBuf[promptLen]=c;
        promptLen++;
        promptBuf[promptLen]=0;
    }
}

void SwapDrives()
{
    for(int i=0;i<DISK_MAX;i++)
    {
        int t=dsk[i];
        dsk[i]=dsk[DISK_MAX+i];
        dsk[DISK_MAX+i]=t;
    }
    for(int i=0;i<256;i++)
    {
        int t=dskName[i];
        dskName[i]=dskName[256+i];
        dskName[256+i]=t;
    }
    int t=dskSize[0];
    dskSize[0]=dskSize[1];
    dskSize[1]=t;
    t=dskCyl[0];
    dskCyl[0]=dskCyl[1];
    dskCyl[1]=t;
    t=dskHeads[0];
    dskHeads[0]=dskHeads[1];
    dskHeads[1]=t;
    t=dskSpt[0];
    dskSpt[0]=dskSpt[1];
    dskSpt[1]=t;
    t=dskDirty[0];
    dskDirty[0]=dskDirty[1];
    dskDirty[1]=t;
    Osd("drives A and B swapped");
}

// N and O: 1 the new disk's size, 2 the saved disks
int subMenu=0;

void SubKey(int c)
{
    int k=c-'1';
    if(subMenu==1)
    {
        if((k>=0)&&(k<4))
        {
            subMenu=0;
            NewDisk(dropDrive,k);
        }
        return;
    }
    if((k>=0)&&(k<listN))
    {
        subMenu=0;
        char path[256];
        snprintf(path,256,"%s",&listPath[k*256]);
        InsertFile(dropDrive,path);
    }
}

void MenuKey(int c)
{
    if(c>='A'&&c<='Z')c=c+32;
    menuOn=0;
    if(c=='n')subMenu=1;
    else if(c=='o')
    {
        ListRead();
        ListCheck();
        subMenu=2;
    }
    else if(c=='a')OpenPrompt(0);
    else if(c=='b')OpenPrompt(1);
#ifdef PCAT
    else if(c=='h')OpenPrompt(2);
#endif
    else if(c=='1')Eject(0);
    else if(c=='2')Eject(1);
    else if(c=='x')SwapDrives();
    else if(c=='d')
    {
        dropDrive=1-dropDrive;
        if(dropDrive==0)Osd("new, stored and dropped disks and files go to drive A");
        else Osd("new, stored and dropped disks and files go to drive B");
    }
    else if(c=='w')SaveDisks();
    else if(c=='r')
    {
        PowerOn();
        Osd("reset");
    }
    else if(c=='c')
    {
#ifdef CPU386
        // 386 at 16, 20, 25, 33 MHz
        if(cpuMHz<20)SetCpu(20);
        else if(cpuMHz<25)SetCpu(25);
        else if(cpuMHz<33)SetCpu(33);
        else SetCpu(16);
        char m[64];
        snprintf(m,64,"80386, %d MHz",cpuMHz);
        Osd(m);
#else
        // 8088, 286 at 6, 8, 10 MHz; a reset when the CPU changes (the AT:
        // the 286's speeds)
        int was=cpu286;
#ifdef PCAT
        if(cpuMHz>=10)cpuMHz=0;
#endif
        if(cpuMHz==0)SetCpu(6);
        else if(cpuMHz<8)SetCpu(8);
        else if(cpuMHz<10)SetCpu(10);
        else SetCpu(0);
        if(cpu286!=was)PowerOn();
        char m[64];
        if(cpuMHz==0)snprintf(m,64,"8088, 4.77 MHz (reset)");
        else if(was==0)snprintf(m,64,"80286, %d MHz (reset)",cpuMHz);
        else snprintf(m,64,"80286, %d MHz",cpuMHz);
        Osd(m);
#endif
    }
    else if(c=='v')
    {
        vgaOn=1-vgaOn;
        PowerOn();
        if(vgaOn!=0)Osd("VGA (reset)"); else Osd("CGA (reset)");
    }
    else if(c=='t')
    {
        turbo=1-turbo;
        if(turbo!=0)Osd("turbo on"); else Osd("turbo off");
    }
    else if(c=='k')
    {
        // none, the Pro, the 16 (the AT's)
        sbType++;
#ifdef PCAT
        if(sbType>2)sbType=0;
#else
        if(sbType>1)sbType=0;
#endif
        SbReset();
        if(sbType==0)Osd("no sound card");
        else if(sbType==1)Osd("Sound Blaster Pro: SET BLASTER=A220 I5 D1 T4");
        else Osd("Sound Blaster 16: SET BLASTER=A220 I5 D1 H5 T6");
    }
    else if(c=='s')
    {
        soundOn=1-soundOn;
        if(soundOn!=0)Osd("sound on"); else Osd("sound off");
    }
#ifdef PC_DROP
    else if(c=='p')DropPaste();
#endif
    else if(c==4004)SetScale(winScale+1);
    else if(c==4005)SetScale(winScale-1);
    else menuOn=1;
}

// The overlay is laid out for 640x200 and drawn in the window's pixels:
// y doubles in a window 400 or more high (the VGA's, or the CGA's in a
// page, see ShowScreen).
int winW=0;                 // the window's picture (0: no window yet)
int winH=0;
int winYs=1;                // shown winYs times as tall
int ovY=1;

void OT(char* t, int x, int y, int c)
{
    stext(t,x,y*ovY,c);
}

void ORect(int x, int y, int w, int h, int c)
{
    g.Rect(x,y*ovY,w,h*ovY,c);
}

void DriveLine(int d, int y)
{
    char m[128];
    char base[256];
    BaseName(&dskName[d*256],base);
    if(dskSize[d]==0)snprintf(m,128,"%c  drive %c: empty",'A'+d,'A'+d);
    else if(dskDirty[d]!=0)snprintf(m,128,"%c  drive %c: %s (%dK, changed)",'A'+d,'A'+d,base,dskSize[d]/1024);
    else snprintf(m,128,"%c  drive %c: %s (%dK)",'A'+d,'A'+d,base,dskSize[d]/1024);
    OT(m,40,y,0xffffffff);
}

void DrawMenu()
{
    int c=0xffc0c0c0;
    ORect(30,14,580,182,0xf0102040);
#ifdef PCAT
    OT("IBM PC/AT IN SCINC          F12 or Esc: back to the PC",40,20,0xffffff60);
#else
    OT("IBM PC/XT IN SCINC          F12 or Esc: back to the PC",40,20,0xffffff60);
#endif
    DriveLine(0,38);
    DriveLine(1,50);
#ifdef __JS__
    OT("   (A, B: pick a file. Drop on the page: a disk image, or any",40,62,c);
#else
    OT("   (A, B: type a file name or URL. Drop on the window: a disk image, or any",40,62,c);
#endif
    OT("   other file: it is copied to the root folder of the disk in the drive)",40,72,c);
    OT("1  eject A        2  eject B        X  swap A and B",40,86,c);
    OT("N  new empty disk     O  open a saved disk",40,98,c);
#ifdef PCAT
    char hm[80];
    char hb[256];
    if(hdCount==0)snprintf(hm,80,"H  hard disk C: none");
    else
    {
        BaseName(hdName,hb);
        hb[24]=0;
        snprintf(hm,80,"H  hard disk C: %s",hb);
    }
    OT(hm,350,98,c);
#endif
    if(dropDrive==0)OT("D  new, saved, dropped, pasted disks and files go to: A",40,110,c);
    else OT("D  new, saved, dropped, pasted disks and files go to: B",40,110,c);
    OT("W  write the changed disks back to their files",40,122,c);
    OT("R  reset (cold boot)   Ctrl+Alt+Del in the PC: warm",40,134,c);
    if(vgaOn!=0)OT("V  video: VGA (CGA: resets)",350,146,c);
    else OT("V  video: CGA (VGA: resets)",350,146,c);
    if(turbo!=0)OT("T  turbo: on (F11)",40,146,c); else OT("T  turbo: off (F11)",40,146,c);
    if(soundOn!=0)OT("S  sound: on",40,158,c); else OT("S  sound: off",40,158,c);
    char cm[64];
#ifdef CPU386
    snprintf(cm,64,"C  CPU: 80386, %d MHz",cpuMHz);
#else
    if(cpuMHz==0)snprintf(cm,64,"C  CPU: 8088, 4.77 MHz");
    else snprintf(cm,64,"C  CPU: 80286, %d MHz",cpuMHz);
#endif
    OT(cm,350,158,c);
#ifdef PC_DROP
    OT("P  paste: a link to a disk, or text to type",40,170,c);
#endif
#ifndef __JS__
    char m[64];
    snprintf(m,64,"PgUp/PgDn  window scale: %d",winScale);
    OT(m,350,170,c);
#endif
    if(sbType==0)OT("K  sound card: none",40,182,c);
    else if(sbType==1)OT("K  sound card: Sound Blaster Pro",40,182,c);
    else OT("K  sound card: Sound Blaster 16",40,182,c);
    OT("click the PC: the mouse",350,182,c);
}

void DrawSub()
{
    int c=0xffc0c0c0;
    char m[300];
    char base[256];
    ORect(30,14,580,174,0xf0102040);
    if(subMenu==1)
    {
        snprintf(m,300,"A NEW EMPTY DISK FOR DRIVE %c:            Esc: back",'A'+dropDrive);
        OT(m,40,20,0xffffff60);
        OT("1  360K (5.25 inch, double density)",40,40,c);
        OT("2  720K (3.5 inch, double density)",40,52,c);
        OT("3  1.2M (5.25 inch, high density)",40,64,c);
        OT("4  1.44M (3.5 inch, high density)",40,76,c);
        OT("It is formatted for DOS, and saved as disks/newN.img at once",40,100,c);
#ifdef __JS__
        OT("(in the page's storage: the Files button). Drop files on the page",40,112,c);
        OT("to copy them onto it.",40,124,c);
#else
        OT("Drop files on the window to copy them onto it.",40,112,c);
#endif
        return;
    }
    snprintf(m,300,"SAVED DISKS, INTO DRIVE %c:               Esc: back",'A'+dropDrive);
    OT(m,40,20,0xffffff60);
    if(listN==0)OT("none yet: N makes one; W saves the changed ones",40,40,c);
    for(int i=0;i<listN;i++)
    {
        BaseName(&listPath[i*256],base);
        snprintf(m,300,"%d  %s (%dK)",i+1,base,listSize[i]/1024);
        OT(m,40,40+i*12,c);
    }
#ifdef __JS__
    OT("(kept in the page's storage: the Files button above lists them)",40,160,c);
#endif
}

void DrawPrompt()
{
    ORect(0,150,winW,40,0xf0102040);
#ifdef PC_DROP
    if(prompt==0)OT("disk for drive A: a file name or URL, Enter (Esc: cancel)",6,154,0xffffff60);
    else if(prompt==1)OT("disk for drive B: a file name or URL, Enter (Esc: cancel)",6,154,0xffffff60);
    else OT("hard disk image for drive C: a file name or URL, Enter (Esc: cancel)",6,154,0xffffff60);
#else
    if(prompt==0)OT("disk for drive A: a file name, Enter (Esc: cancel)",6,154,0xffffff60);
    else if(prompt==1)OT("disk for drive B: a file name, Enter (Esc: cancel)",6,154,0xffffff60);
    else OT("hard disk image for drive C: a file name, Enter (Esc: cancel)",6,154,0xffffff60);
#endif
    int from=promptLen-100;
    if(from<0)from=0;
    char disp[128];
    int n=0;
    for(int i=from;i<promptLen;i++)
    {
        disp[n]=promptBuf[i];
        n++;
    }
    disp[n]=0;
    OT(disp,6,168,0xffffffff);
    if((frameNo&16)!=0)ORect(6+n*6,177,6,2,0xffffffff);
}

void DrawOverlay()
{
    if(menuOn!=0)DrawMenu();
    if(subMenu!=0)DrawSub();
    if(prompt>=0)DrawPrompt();
    if(osdFrames>0)
    {
        osdFrames--;
        int n=0;
        while(osdMsg[n]!=0)n++;
        int h=winH/ovY;
        ORect(0,h-12,n*6+8,12,0xc0000000);
        OT(osdMsg,4,h-11,0xffffffff);
    }
}

// ---------------------------------------------------------------- window
// The window is the size of the picture: the VGA's (720x400 text,
// 640x480, 640x400 for the 200 line modes, ...) at scale s, or the CGA's
// 640x200 at scale s across, 2s down. A page scales a window by one
// factor when it fits it to the page, zooms or goes full screen, so there
// the CGA draws 640x400 (each line twice, cgaYs) and the scale is 1.

int pendW=0;                // a new picture size, and for how many frames
int pendH=0;
int pendN=0;

void MakeWindow(int w, int h, int ys)
{
    remadeAt=Time();
    if(winW!=0)wsys.DeleteWindow(mainWin);
    mainWin=wsys.CreateWindow(w,h,winScale,winScale*ys,1);
    g.SetActiveRT(wsys.GetWindowRT(mainWin));
    winW=w;
    winH=h;
    winYs=ys;
    ovY=h/200;
    if(ovY<1)ovY=1;
    if(ovY>2)ovY=2;
    dispChanged=1;
}

// the window follows the picture's size once it has kept it 3 frames
// (a program setting the registers one by one goes through others)
int FitWindow()
{
    int w=dispW;
    int h=dispH;
    if(winW==w&&winH==h)
    {
        pendN=0;
        return 1;
    }
    if(w!=pendW||h!=pendH)
    {
        pendW=w;
        pendH=h;
        pendN=0;
    }
    pendN++;
    if(pendN<3&&winW!=0)return 0;
    pendN=0;
    // the CGA's 200 lines natively shown twice as tall
    if(h==SCR_H)MakeWindow(w,h,2); else MakeWindow(w,h,1);
    return 1;
}

int ovLast=0;               // the overlay was drawn over the last picture

// the picture to the window, when it or the overlay changed (copying it
// costs as much as drawing it)
void ShowScreen()
{
    if(FitWindow()==0)return;
    int ov=0;
    if(menuOn!=0||subMenu!=0||prompt>=0||osdFrames>0)ov=1;
    if(dispChanged==0&&ov==0&&ovLast==0)return;
    ovLast=ov;
    dispChanged=0;
    g.BitBlt(disp,dispW,dispH,0,0);
}

void SetScale(int s)
{
#ifdef __JS__
    Osd("use the zoom buttons above the screen");
#else
    if(s<1)s=1;
    if(s>4)s=4;
    winScale=s;
    MakeWindow(winW,winH,winYs);
#endif
}

// The mouse: a click on the window captures the host's pointer (hidden,
// kept in the window); its movement and buttons go to the serial mouse.
// F12 (or the window losing the focus, or Esc in a page) lets it go.
int mouseCap=0;
int mouseB=0;

void MouseRelease()
{
    if(mouseCap!=0)SetMouseCapture(0);
    mouseCap=0;
    mouseB=0;
    MouseMotion(0,0,0);
}

void MouseButton(int bit, int down)
{
    if(down!=0)mouseB=mouseB|bit; else mouseB=mouseB&~bit;
    MouseMotion(0,0,mouseB);
}

// once a frame: the movement since the last
void MouseFrame()
{
    if(mouseCap==0)return;
    int dx=0;
    int dy=0;
    if(GetMouseMotion(dx,dy)!=1)
    {
        MouseRelease();
        Osd("mouse let go");
        return;
    }
    if(dx!=0||dy!=0)MouseMotion(dx,dy,mouseB);
}

void HandleEvents()
{
    SScincEvent ev;
    while(GetScincEvent(ev))
    {
        int busy=0;
        if(menuOn!=0||subMenu!=0||prompt>=0)busy=1;
        if(ev.type=='MLDN'||ev.type=='MRDN')
        {
            if(mouseCap!=0)
            {
                if(ev.type=='MLDN')MouseButton(1,1); else MouseButton(2,1);
            }
            else if(busy==0&&ev.type=='MLDN')
            {
                if(SetMouseCapture(1)==1)
                {
                    mouseCap=1;
                    Osd("mouse captured: F12 lets it go");
                }
            }
            continue;
        }
        if(ev.type=='MLUP'||ev.type=='MRUP')
        {
            if(mouseCap!=0)
            {
                if(ev.type=='MLUP')MouseButton(1,0); else MouseButton(2,0);
            }
            continue;
        }
        if(ev.type=='KBDN')
        {
            int k=ev.x;
            if(k==2012)
            {
                // F12: the menu (a Shift held for the PC is let go); the
                // mouse let go
                MouseRelease();
                menuOn=1-menuOn;
                if(subMenu!=0)menuOn=0;
                subMenu=0;
                prompt=-1;
                KeysUp();
                continue;
            }
            if(prompt>=0)
            {
                PromptKey(k);
                continue;
            }
            if(subMenu!=0)
            {
                if(k==1000)
                {
                    subMenu=0;
                    menuOn=1;
                }
                else charNeeded=1;
                continue;
            }
            if(menuOn!=0)
            {
                if(k==1000)menuOn=0;
                else if(k==4004||k==4005)MenuKey(k);
                else charNeeded=1;
                continue;
            }
            if(k==2011)
            {
                turbo=1-turbo;
                if(turbo!=0)Osd("turbo on"); else Osd("turbo off");
                continue;
            }
            if(k==3004||k==3005)shiftHeld=1;
            int s=ScanCode(k);
            if(s!=0)
            {
                // held down: the host repeats the key (typematic)
                KeyMakeE(s,GreyKey(k));
            }
            else charNeeded=1;
        }
        else if(ev.type=='CHAR')
        {
            if(prompt>=0)PromptChar(ev.x);
            else if(subMenu!=0)
            {
                if(charNeeded!=0)SubKey(ev.x);
            }
            else if(menuOn!=0)
            {
                if(charNeeded!=0)MenuKey(ev.x);
            }
            else if(charNeeded!=0)CharKeyDown(ev.x);
            charNeeded=0;
        }
        else if(ev.type=='KBUP')
        {
            if(menuOn!=0||subMenu!=0||prompt>=0)continue;
            if(ev.x==3004||ev.x==3005)shiftHeld=0;
            int s=ScanCode(ev.x);
            if(s==0||keyDown[s]==0)
            {
                // the up of a key that went down as a character
                s=charScan;
                charScan=0;
            }
            if(s!=0)KeyBreak(s);
        }
    }
}

// ---------------------------------------------------------------- debug

void DumpText()
{
    if(vgaOn!=0)
    {
        if((vAc[0x10]&1)!=0)
        {
            printf("(VGA graphics, %dx%d)\n",dispW,dispH);
            return;
        }
        int vcols=vCrtc[1]+1;
        int vrows=VgaVDisp()/((vCrtc[9]&31)+1);
        int vstart=(vCrtc[0x0C]<<8)|vCrtc[0x0D];
        for(int r=0;r<vrows;r++)
        {
            char vline[96];
            int vlast=-1;
            for(int c=0;c<vcols&&c<90;c++)
            {
                int ch=vplane[VgaAddr(vstart+r*vCrtc[0x13]*2+c,0)];
                if(ch<32||ch>126)ch=' ';
                if(ch!=' ')vlast=c;
                vline[c]=ch;
            }
            vline[vlast+1]=0;
            printf("|%s\n",vline);
        }
        return;
    }
    int start=((crtc[12]<<8)|crtc[13])*2;
    int cols=40;
    if((cgaMode&1)!=0)cols=80;
    for(int r=0;r<25;r++)
    {
        char line[96];
        int last=-1;
        for(int c=0;c<cols;c++)
        {
            int ch=mem[0xB8000+((start+(r*cols+c)*2)&0x3FFF)];
            if(ch<32||ch>126)ch=' ';
            if(ch!=' ')last=c;
            line[c]=ch;
        }
        line[last+1]=0;
        printf("|%s\n",line);
    }
}

void DumpCpu()
{
    printf("CS:IP %04x:%04x op %02x  AX %04x BX %04x CX %04x DX %04x SP %04x BP %04x SI %04x DI %04x\n",
        sr[1],cpuIP,mem[((sr[1]<<4)+cpuIP)&0xFFFFF],rg[0],rg[3],rg[1],rg[2],rg[4],rg[5],rg[6],rg[7]);
    printf("DS %04x ES %04x SS %04x fl %04x halted %d  PIC irr %02x isr %02x imr %02x  mode %02x\n",
        sr[3],sr[0],sr[2],fl,halted,picIrr[0],picIsr[0],picImr[0],cgaMode);
#ifdef PCAT
#ifdef CPU386
    printf("CR0 %08x CR3 %08x CPL %d VM %d  A20 %d  PIC2 irr %02x isr %02x imr %02x  TR %04x LDTR %04x\n",
        cr0,cr3,cpl,v86,a20,picIrr[1],picIsr[1],picImr[1],trS,ldtS);
    printf("EAX %08x EBX %08x ECX %08x EDX %08x ESP %08x EBP %08x ESI %08x EDI %08x EIP %08x CS base %08x\n",
        rg[0],rg[3],rg[1],rg[2],rg[4],rg[5],rg[6],rg[7],ip,sb[1]);
#endif
#ifndef CPU386
    printf("MSW %04x CPL %d  A20 %d  PIC2 irr %02x isr %02x imr %02x  TR %04x LDTR %04x\n",
        msw,cpl,a20,picIrr[1],picIsr[1],picImr[1],trS,ldtS);
#endif
    printf("FPU cw %04x sw %04x tags %04x  st0 %g st1 %g\n",fcw,FpSw(),FpTag(),fr[ftop],fr[(ftop+1)&7]);
#endif
}

// ---------------------------------------------------------------- main

char keyText[8192];
char dropFiles[1024];       // -F: files dropped at frame -K (or -J's)
int dropFrame[4];

int NumArg(char* v)
{
    int k=0;
    int n=0;
    while(v[k]>='0'&&v[k]<='9')
    {
        n=n*10+v[k]-'0';
        k++;
    }
    return n;
}

int main(int argc, pchar* argv)
{
    char* diskA="disks/freedos.img";
    char* diskB="";
    int scale=2;
    int dumpAt=0;           // -d N: run N frames without a window, print the screen
    int shotAt=0;           // -S N: save a picture at frame N and quit
    char* keys="";          // -k text: typed after the boot ('|' is Enter)
#ifdef PCAT
    SetCpu(6);
    RtcFromHost();
#endif
    // the Sound Blaster: the Pro on the XT, the 16 on the AT
#ifdef PCAT
    sbType=2;
#else
    sbType=1;
#endif
    int keyFrom=1900;       // -K N: from frame N (the prompt is up)
    int aGiven=0;
    int nDrops=0;
    int dropAt=-1;          // -J N: the next -F files dropped at frame N (else -K's)
    char* hdPath="";
    int saveAtEnd=0;        // -W: with -d, write the changed disks at the end
    for(int i=1;i<argc;i++)
    {
        char* a=argv[i];
        if(a[0]=='-'&&i+1<argc)
        {
            int used=1;
            if(a[1]=='a')
            {
                diskA=argv[i+1];
                aGiven=1;
            }
            else if(a[1]=='b')diskB=argv[i+1];
            else if(a[1]=='w'&&a[2]=='a')
            {
                // -wav file: the sound as raw 16 bit stereo at 48 kHz
                wavF=fopen(argv[i+1],"wb");
            }
            else if(a[1]=='s'&&a[2]=='b')
            {
                // -sb none|pro|16
                char* t=argv[i+1];
                if(t[0]=='p')sbType=1;
                else if(t[0]=='1')sbType=2;
                else sbType=0;
#ifndef PCAT
                if(sbType>1)sbType=1;
#endif
            }
            else if(a[1]=='s')scale=NumArg(argv[i+1]);
            else if(a[1]=='d')dumpAt=NumArg(argv[i+1]);
            else if(a[1]=='S')shotAt=NumArg(argv[i+1]);
            else if(a[1]=='k')
            {
                // -k @file: the text from a file (Scinc keeps only about
                // 512 bytes of arguments in all)
                keys=argv[i+1];
                if(keys[0]=='@')
                {
                    keyText[0]=0;
                    if(ReadWholeFile(&keys[1])!=0)
                    {
                        int n=0;
                        while(n<fbLen&&n<8191)
                        {
                            int c=fbuf[n];
                            if(c==10)c='|';
                            keyText[n]=c;
                            n++;
                        }
                        keyText[n]=0;
                    }
                    keys=keyText;
                }
            }
            else if(a[1]=='K')keyFrom=NumArg(argv[i+1]);
            else if(a[1]=='J')dropAt=NumArg(argv[i+1]);
            else if(a[1]=='F')
            {
                // -F file: dropped at frame -K, or the -J before it (as on
                // the window; up to 4)
                if(nDrops<4)
                {
                    snprintf(&dropFiles[nDrops*256],256,"%s",argv[i+1]);
                    dropFrame[nDrops]=dropAt;
                    nDrops++;
                }
            }
#ifdef PCAT
            else if(a[1]=='h'&&a[2]=='d')
            {
                // -hd image: drive C (and A empty, unless -a says)
                hdPath=argv[i+1];
            }
#endif
            else used=0;
            if(used!=0)
            {
                i++;
                continue;
            }
        }
        if(a[0]=='-')
        {
            if(a[1]=='2')
            {
                // -286 [MHz] (6: the IBM XT 286's)
                int mhz=6;
                if(i+1<argc)
                {
                    if(argv[i+1][0]>='1'&&argv[i+1][0]<='9')
                    {
                        mhz=NumArg(argv[i+1]);
                        i++;
                    }
                }
                SetCpu(mhz);
            }
#ifdef CPU386
            if(a[1]=='3')
            {
                // -386 [MHz]
                int mhz3=16;
                if(i+1<argc)
                {
                    if(argv[i+1][0]>='1'&&argv[i+1][0]<='9')
                    {
                        mhz3=NumArg(argv[i+1]);
                        i++;
                    }
                }
                SetCpu(mhz3);
            }
#endif
            if(a[1]=='c')vgaOn=0;
            if(a[1]=='v')vgaOn=1;
            if(a[1]=='f')turbo=1;
            if(a[1]=='q')soundOn=0;
            if(a[1]=='W')saveAtEnd=1;
#ifdef PCAT
            if(a[1]=='n')fpuOn=0;
#endif
        }
    }
#ifdef PCAT
    if(hdPath[0]!=0)
    {
        if(HdLoad(hdPath)==0)
        {
            printf("cannot read %s\n",hdPath);
            return 1;
        }
        if(aGiven==0)diskA="";
    }
#endif
    for(int i=0;keys[i]!=0;i++)
    {
        if(keys[i]=='|')keys[i]=10;
    }
    CpuTables();
    OplTables();
#ifdef PCAT
    FpuInitTables();
    // GLaBIOS learns of the coprocessor from the XT's switch SW1-2
    if(fpuOn!=0)ppiSwLow=ppiSwLow|2;
#ifdef CPU386
    cpu387=fpuOn;
#endif
#endif
#ifdef __JS__
    cgaYs=2;
#endif
    CgaInit();
    PowerOn();
    if(LoadRom("roms/glabios.rom")!=8192)
    {
        printf("roms/glabios.rom is missing (run from the pcxt folder)\n");
        return 1;
    }
#ifdef PCAT
    // the model byte: an AT (FCh); the ROM's checksum (its last byte) kept
    mem[0xFFFFF]=(mem[0xFFFFF]+mem[0xFFFFE]-0xFC)&255;
    mem[0xFFFFE]=0xFC;
#endif
    dskSize[0]=0;
    dskSize[1]=0;
    dskName[0]=0;
    dskName[256]=0;
    dskDirty[0]=0;
    dskDirty[1]=0;
    dskChanged[0]=0;
    dskChanged[1]=0;
    for(int i=0;i<128;i++)
    {
        keyDown[i]=0;
        keyE0[i]=0;
    }
    if(dumpAt>0)
    {
        // test mode: no window; run, then print the screen and the CPU
        if(diskA[0]!=0)InsertFile(0,diskA);
        if(diskB[0]!=0)InsertFile(1,diskB);
        listing=1;
        float t0=Time();
        for(int f=0;f<dumpAt;f++)
        {
            for(int j=0;j<nDrops;j++)
            {
                int at=dropFrame[j];
                if(at<0)at=keyFrom;
                if(f==at)InsertFile(dropDrive,&dropFiles[j*256]);
            }
            if(f==keyFrom)
            {
                TypeText(keys);
                typeRaw=1;
            }
            TypeMore();
            RunFrame(0,0);
        }
        float dt=Time()-t0;
        printf("%d frames in %.2f s: %.2fx real time\n",dumpAt,dt,dumpAt/59.92/dt);
        DumpText();
        DumpCpu();
        if(saveAtEnd!=0)SaveDisks();
        return 0;
    }
    if(scale<1)scale=1;
    if(scale>4)scale=4;
    winScale=scale;
#ifdef __JS__
    winScale=1;
#endif
    wsys.DeleteWindow(mainWin);
    VideoFrame();
    FitWindow();
    // closing the window asks to quit (ws.h's question); the old window of
    // one made anew for another scale is not a request
    SetEventCallback([](SScincEvent e)->int{
        if(e.type=='MLDN')quitReq=0;
        else if(e.type=='WDEL'||e.type=='WDST')
        {
            if(e.w!=mainWin)return 0;
            if(e.type=='WDST')
            {
                if(Time()-remadeAt<1.0)return 0;
            }
            if(quitReq)exit(0);
            quitReq++;
        }
        return 0;
    });
#ifdef PC_DROP
    DropInit();
    if(diskA[0]!=0)
    {
        if(LooksLikeUrl(diskA)!=0)StartDownload(0,diskA); else InsertFile(0,diskA);
    }
    if(diskB[0]!=0)
    {
        if(LooksLikeUrl(diskB)!=0)StartDownload(1,diskB); else InsertFile(1,diskB);
    }
#else
    if(diskA[0]!=0)InsertFile(0,diskA);
    if(diskB[0]!=0)InsertFile(1,diskB);
#endif
    listing=1;
#ifdef __JS__
    Osd("F12: the menu (disks, reset, turbo); drop a disk image or files on the page");
#else
    Osd("F12: the menu (disks, reset, turbo, sound)");
#endif
    float frameS=(FRAME_T*1.0)/CPU_HZ;
    float next=Time();
    while(quit==0)
    {
        Poll();
        HandleEvents();
        MouseFrame();
#ifdef PC_DROP
        PollDrops();
#endif
        snd.Poll();
        if(keys[0]!=0&&frameNo>=keyFrom)
        {
            TypeText(keys);
            typeRaw=1;
            keys="";
        }
        if(turbo!=0)
        {
            // as many frames as fit in 15 ms, no sound; the last one drawn
            float t0=Time();
            int n=0;
            while(Time()-t0<0.015&&n<400)
            {
                TypeMore();
                RunFrame(0,0);
                n++;
            }
            TypeMore();
            RunFrame(1,0);
            next=Time();
        }
        else
        {
#ifdef __JS__
            // a page shows a picture at each screen refresh and wakes late:
            // each picture runs the frames that are due, up to 3, by the
            // sound queue (100 ms kept) or by the clock; the last is drawn
            int runs=0;
            while(runs<3)
            {
                if(soundOn!=0)
                {
                    if(snd.snd_bufhealth()>=4800)break;
                }
                else if(Time()<next)break;
                TypeMore();
                RunFrame(0,1);
                next=next+frameS;
                runs++;
            }
            if(runs>0)VideoFrame();
            if(Time()-next>0.1)next=Time();
#else
            TypeMore();
            RunFrame(1,1);
#endif
        }
        ShowScreen();
        DrawOverlay();
        if(shotAt>0&&frameNo>=shotAt)
        {
            g.WriteImage("pcxt_shot.png","png","");
            printf("frame %d: wrote pcxt_shot.png\n",frameNo);
            return 0;
        }
        Present();
#ifndef __JS__
        if(turbo==0)
        {
            if(soundOn!=0)
            {
                // the sound card sets the pace: about 50 ms queued
                int guard=0;
                while(snd.snd_bufhealth()>2400&&guard<100)
                {
                    guard++;
                    Wait(0.002);
                    snd.Poll();
                }
                next=Time();
            }
            else
            {
                next=next+frameS;
                float d=next-Time();
                if(d>0.0)Wait(d);
                else if(d<-0.1)next=Time();
            }
        }
#endif
    }
    return 0;
}
