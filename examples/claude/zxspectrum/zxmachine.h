// zxmachine.h - the ZX Spectrum 48K / 128K machine around the Z80 core:
// memory and paging, the ULA (screen, border, keyboard, beeper port),
// the frame loop. Sound is in zxsound.h, tapes in zxtape.h, snapshots in
// zxsnap.h.

// ---- models -------------------------------------------------------------
int model=1;              // 0 = 48K, 1 = 128K
int frameT=69888;         // T-states per frame
int lineT=224;            // T-states per scanline
int paperT=14336;         // T-state of the first paper pixel
int intLen=32;            // how long the interrupt line is held
float cpuHz=3500000.0;

// ---- memory: RAM banks 0..7, then ROM banks 8 and 9 (16K each) ------------
// 48K: ROM in bank 8, RAM at 4000/8000/C000 = banks 5/2/0, like a 128K
// with its default paging, so snapshots convert directly.
int mem[163840];
int rp[4];                // offset in mem of each 16K page of the address space
int port7ffd=0;
int pagingLocked=0;
int scrBank=5;
int basicRom=8;           // the bank with the 48 BASIC ROM (tape traps need it)

#define RD(a) mem[rp[(a)>>14]+((a)&16383)]
#define WR(a,v) { int wa_=(a); if(wa_>=16384) mem[rp[wa_>>14]+(wa_&16383)]=(v); }

int PortIn(int port);
void PortOut(int port, int v);
int TrapLoad();
int TrapSave();
void TapeUpdate();
void MakeContention();
void LoaderDetect();
void SpeakerEvent(int t);
void AyWrite(int t, int v);
int AyRead();
void AySelect(int v);

// ULA contention: while the ULA fetches the screen, the CPU waits when it
// accesses contended memory (4000-7FFF, and odd RAM banks at C000 on the
// 128K) or the ULA port: ctab[T] is the wait for an access at T-state T.
int ctab[72000];
int cpg[4];               // 1 = the 16K page is contended

void MakeContention(){
    for(int i=0;i<72000;i++) ctab[i]=0;
    int start=14335; if(model==1) start=14361;
    for(int line=0;line<192;line++){
        for(int x=0;x<128;x++){
            int d=6-(x&7); if(d<0) d=0;
            ctab[start+line*lineT+x]=d;
        }
    }
}

int IoContended(int port){ return cpg[port>>14]; }

#define CM(a) if(cpg[(a)>>14]!=0) zT+=ctab[zT];
#define CP(p) zT+=ctab[zT];
#define Z80_HOOK_C0 if(zPC==0x056c){ if(TrapLoad()!=0) break; }
#define Z80_HOOK_08 if(zPC==0x04d1){ if(TrapSave()!=0) break; }

#include "z80.h"

// ---- ULA state ------------------------------------------------------------
int border=7;
int earOut=0;
int micOut=0;
int keyRow[8];            // pressed keys of each half row (bit set = pressed)
int kempston=0;           // Kempston joystick: bit 0 R, 1 L, 2 D, 3 U, 4 fire
int joyKempston=0;        // 1 = port 1F answers
int tapeLevel=0;
int tapePlaying=0;
int frameNo=0;
int flashPhase=0;
int flashChanged=0;

void MapPages(){
    if(model==0){
        rp[0]=8*16384; rp[3]=0;
        scrBank=5;
        cpg[3]=0;
    } else {
        rp[0]=(8+((port7ffd>>4)&1))*16384;
        rp[3]=(port7ffd&7)*16384;
        scrBank=5; if((port7ffd&8)!=0) scrBank=7;
        cpg[3]=port7ffd&1;
    }
    rp[1]=5*16384; rp[2]=2*16384;
    cpg[0]=0; cpg[1]=1; cpg[2]=0;
}

char romBuf[16384];

int LoadRom(char* name, int bank){
    FILE* f=fopen(name,"rb");
    if(f==0){ printf("cannot open %s\n",name); return 0; }
    int n=fread((void*)romBuf,1,16384,f);
    fclose(f);
    int o=bank*16384;
    for(int i=0;i<16384;i++) mem[o+i]=romBuf[i]&255;
    return n;
}

void SetModel(int m){
    model=m;
    if(m==0){
        frameT=69888; lineT=224; paperT=14336; intLen=32; cpuHz=3500000.0;
        basicRom=8;
        LoadRom("roms/48.rom",8);
        MakeContention();
    } else {
        frameT=70908; lineT=228; paperT=14362; intLen=36; cpuHz=3546900.0;
        basicRom=9;
        LoadRom("roms/128-0.rom",8);
        LoadRom("roms/128-1.rom",9);
        MakeContention();
    }
}

// ---- the screen: 256x192 paper with a 32 pixel border all round -----------
#define SW 320
#define SH 256
int* scr;
int pal[16];
int cB[6144];             // bitmap and attribute bytes drawn last time
int cA[6144];
int lineB[256];           // border colour of each line last time, -1 mixed
int bevT[8192];           // border changes of this frame: T and colour
int bevC[8192];
int bevN=0;
int bStart=7;             // border colour at the start of the frame
int bIdx=0;               // render position in the border events
int bCol=7;

void InvalidateScreen(){
    for(int i=0;i<6144;i++){ cB[i]=-1; cA[i]=-1; }
    for(int i=0;i<256;i++) lineB[i]=-1;
}

void InitScreen(){
    scr=(int*)malloc(SW*SH*4);
    for(int i=0;i<SW*SH;i++) scr[i]=0xff000000;
    int base[8]={0x000000,0x0000d8,0xd80000,0xd800d8,0x00d800,0x00d8d8,0xd8d800,0xd8d8d8};
    int brt[8]={0x000000,0x0000ff,0xff0000,0xff00ff,0x00ff00,0x00ffff,0xffff00,0xffffff};
    for(int i=0;i<8;i++){ pal[i]=0xff000000|base[i]; pal[8+i]=0xff000000|brt[i]; }
    InvalidateScreen();
}

void BorderEvent(int t, int c){
    if(bevN<8192){ bevT[bevN]=t; bevC[bevN]=c; bevN++; }
}

// fills pixels x0..x1-1 of row o, where pixel x0 is seen at T-state t0
// (2 pixels per T-state)
void BorderSpan(int o, int x0, int x1, int t0){
    int x=x0;
    while(x<x1){
        int t=t0+((x-x0)>>1);
        while(bIdx<bevN){
            if(bevT[bIdx]>t) break;
            bCol=bevC[bIdx]; bIdx++;
        }
        int xe=x1;
        if(bIdx<bevN){
            int xx=x0+(bevT[bIdx]-t0)*2;
            if(xx<xe) xe=xx;
        }
        int c=pal[bCol];
        for(int i=x;i<xe;i++) scr[o+i]=c;
        x=xe;
    }
}

void RenderLine(int y, int tl){
    int o=y*SW;
    int paper=0;
    if(y>=32) if(y<224) paper=1;
    // border: uniform over the line?
    int t0=tl-16;
    while(bIdx<bevN){
        if(bevT[bIdx]>t0) break;
        bCol=bevC[bIdx]; bIdx++;
    }
    int uniform=1;
    if(bIdx<bevN) if(bevT[bIdx]<tl+144) uniform=0;
    if(uniform!=0){
        if(lineB[y]!=bCol){
            lineB[y]=bCol;
            int c=pal[bCol];
            if(paper!=0){
                for(int i=0;i<32;i++){ scr[o+i]=c; scr[o+288+i]=c; }
            } else {
                for(int i=0;i<SW;i++) scr[o+i]=c;
            }
        }
    } else {
        lineB[y]=-1;
        if(paper!=0){
            BorderSpan(o,0,32,tl-16);
            BorderSpan(o,288,320,tl+128);
        } else {
            BorderSpan(o,0,320,tl-16);
        }
    }
    if(paper==0) return;
    int py=y-32;
    int bs=scrBank*16384;
    int ba=bs+((py&0xc0)<<5)+((py&7)<<8)+((py&0x38)<<2);
    int aa=bs+6144+(py>>3)*32;
    int ci=py*32;
    int p=o+32;
    for(int c=0;c<32;c++){
        int b=mem[ba+c];
        int a=mem[aa+c];
        int same=0;
        if(b==cB[ci+c]) if(a==cA[ci+c]) same=1;
        if(same!=0) if((a&0x80)!=0) if(flashChanged!=0) same=0;
        if(same==0){
            cB[ci+c]=b; cA[ci+c]=a;
            int ic=pal[(a&7)|((a>>3)&8)];
            int pc=pal[(a>>3)&15];
            if((a&0x80)!=0) if(flashPhase!=0){ int t=ic; ic=pc; pc=t; }
            if((b&128)!=0) scr[p]=ic; else scr[p]=pc;
            if((b&64)!=0) scr[p+1]=ic; else scr[p+1]=pc;
            if((b&32)!=0) scr[p+2]=ic; else scr[p+2]=pc;
            if((b&16)!=0) scr[p+3]=ic; else scr[p+3]=pc;
            if((b&8)!=0) scr[p+4]=ic; else scr[p+4]=pc;
            if((b&4)!=0) scr[p+5]=ic; else scr[p+5]=pc;
            if((b&2)!=0) scr[p+6]=ic; else scr[p+6]=pc;
            if((b&1)!=0) scr[p+7]=ic; else scr[p+7]=pc;
        }
        p+=8;
    }
}

// ---- ports ----------------------------------------------------------------
// The byte the ULA is fetching at the current T-state (what an unattached
// port returns on a real machine; some games sync to it).
int FloatingBus(){
    int t=zT-paperT;
    if(t<0) return 255;
    int line=t/lineT;
    if(line>=192) return 255;
    int x=t-line*lineT;
    if(x>=128) return 255;
    int k=x&7;
    if(k>=4) return 255;
    int col=(x>>3)*2+(k>>1);
    int bs=scrBank*16384;
    if((k&1)==0) return mem[bs+((line&0xc0)<<5)+((line&7)<<8)+((line&0x38)<<2)+col];
    return mem[bs+6144+(line>>3)*32+col];
}

int PortIn(int port){
    if((port&1)==0){
        LoaderDetect();
        TapeUpdate();
        int hi=port>>8;
        int k=0;
        for(int r=0;r<8;r++) if(((hi>>r)&1)==0) k=k|keyRow[r];
        int v=0xa0|(0x1f^(k&0x1f));
        if(tapePlaying!=0){ if(tapeLevel!=0) v=v|0x40; }
        else if(earOut!=0) v=v|0x40;
        return v;
    }
    if(joyKempston!=0) if((port&0xe0)==0) return kempston;
    if(model==1) if((port&0xc002)==0xc000) return AyRead();
    return FloatingBus();
}

void PortOut(int port, int v){
    if((port&1)==0){
        TapeUpdate();
        int nb=v&7;
        if(nb!=border){ BorderEvent(zT,nb); border=nb; }
        int e=(v>>4)&1;
        int m=(v>>3)&1;
        if(e!=earOut){ earOut=e; micOut=m; SpeakerEvent(zT); }
        else if(m!=micOut){ micOut=m; SpeakerEvent(zT); }
    }
    if(model==1){
        if((port&0x8002)==0){
            if(pagingLocked==0){
                port7ffd=v;
                if((v&0x20)!=0) pagingLocked=1;
                MapPages();
            }
        }
        if((port&0xc002)==0xc000) AySelect(v);
        else if((port&0xc002)==0x8000) AyWrite(zT,v);
    }
}

// ---- reset ----------------------------------------------------------------
void ResetMachine(){
    for(int i=0;i<8*16384;i++) mem[i]=0;
    port7ffd=0; pagingLocked=0;
    MapPages();
    Z80Reset();
    zT=0; eiAt=-1; intEnd=0;
    border=7; earOut=0; micOut=0;
    bevN=0; bStart=7;
    for(int r=0;r<8;r++) keyRow[r]=0;
    InvalidateScreen();
}
