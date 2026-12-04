// z80test.cpp - runs the FUSE Z80 test suite against the CPU core z80.h.
//
//   python3 fuse_tests.py <fuse-source>/z80/tests > z80tests.txt
//   Scinc z80test.cpp [z80tests.txt]
//
// Every test sets the registers and memory, runs for the given T-states
// and compares the registers, T-states and changed memory with what FUSE
// expects. Memory contention is not emulated, so the contention events in
// the FUSE files are not checked.
#include <stdio.h>

typedef char* pchar;

int mem[65536];
int written[65536];
int wlist[4096];
int nw=0;

#define RD(a) mem[a]
#define WR(a,v) { int wa_=(a); mem[wa_]=(v); if(written[wa_]==0){ written[wa_]=1; if(nw<4096){ wlist[nw]=wa_; nw++; } } }
// contention events, as the FUSE test core prints them (no delay added)
int evT[256];
int evK[256];
int evA[256];
int nev=0;
void Ev(int k, int a, int t){ if(nev<256){ evT[nev]=t; evK[nev]=k; evA[nev]=a&65535; } nev++; }
#define CM(a) Ev(0,a,zT);
#define CP(p) Ev(1,p,zT);
int IoContended(int port){ if((port&0xc000)==0x4000) return 1; return 0; }
#define Z80_HOOK_08
#define Z80_HOOK_C0

int PortIn(int port){ return port>>8; }
void PortOut(int port, int v){ }

#include "z80.h"

FILE* tf;
int eofHit=0;

int ReadInt(){
    int c=fgetc(tf);
    while(c==' ' || c=='\n' || c=='\r') c=fgetc(tf);
    if(c<0){ eofHit=1; return 0; }
    int neg=0;
    if(c=='-'){ neg=1; c=fgetc(tf); }
    int v=0;
    while(c>='0' && c<='9'){ v=v*10+(c-'0'); c=fgetc(tf); }
    if(neg!=0) v=-v;
    return v;
}

int regs[20];
int expMem[65536];
int expSet[65536];
char name[64];

void ReadState(){
    for(int i=0;i<20;i++) regs[i]=ReadInt();
}

void SetPair(int k, int v){
    int h=(v>>8)&255; int l=v&255;
    if(k==0){ zA=h; zF=l; } if(k==1){ zB=h; zC=l; } if(k==2){ zD=h; zE=l; }
    if(k==3){ zH=h; zL=l; } if(k==4){ zA2=h; zF2=l; } if(k==5){ zB2=h; zC2=l; }
    if(k==6){ zD2=h; zE2=l; } if(k==7){ zH2=h; zL2=l; } if(k==8){ zXH=h; zXL=l; }
    if(k==9){ zYH=h; zYL=l; }
}

int GetReg(int k){
    if(k==0) return (zA<<8)|zF;
    if(k==1) return (zB<<8)|zC;
    if(k==2) return (zD<<8)|zE;
    if(k==3) return (zH<<8)|zL;
    if(k==4) return (zA2<<8)|zF2;
    if(k==5) return (zB2<<8)|zC2;
    if(k==6) return (zD2<<8)|zE2;
    if(k==7) return (zH2<<8)|zL2;
    if(k==8) return (zXH<<8)|zXL;
    if(k==9) return (zYH<<8)|zYL;
    if(k==10) return zSP;
    if(k==11) return zPC;
    if(k==12) return zWZ;
    if(k==13) return zI;
    if(k==14) return (zR&127)|zR7;
    if(k==15) return zIFF1;
    if(k==16) return zIFF2;
    if(k==17) return zIM;
    if(k==18) return zHalt;
    return zT;
}

char* RNAME[20]={"AF","BC","DE","HL","AF'","BC'","DE'","HL'","IX","IY","SP","PC","WZ","I","R","IFF1","IFF2","IM","halt","T"};

int main(int argc, pchar* argv){
    Z80Tables();
    if(argc>1) tf=fopen(argv[1],"r");
    else tf=fopen("z80tests.txt","r");
    if(tf==0){ printf("cannot open the tests file (see fuse_tests.py)\n"); return 1; }
    for(int i=0;i<65536;i++){ mem[i]=0; written[i]=0; expSet[i]=0; }
    int ntests=0; int nfail=0;
    while(fgets(name,64,tf)!=0){
        for(int i=0;i<64;i++){ if(name[i]=='\n'){ name[i]=0; break; } }
        Z80Reset();
        for(int i=0;i<nw;i++){ written[wlist[i]]=0; mem[wlist[i]]=0; }
        nw=0;
        ReadState();
        for(int k=0;k<10;k++) SetPair(k,regs[k]);
        zSP=regs[10]; zPC=regs[11]; zWZ=regs[12]; zI=regs[13]; zR=regs[14]&127; zR7=regs[14]&128;
        zIFF1=regs[15]; zIFF2=regs[16]; zIM=regs[17]; zHalt=regs[18];
        int tEnd=regs[19];
        zT=0; intEnd=0; eiAt=-1; zQ=0;
        int nb=ReadInt();
        for(int b=0;b<nb;b++){
            int a=ReadInt(); int n=ReadInt();
            for(int j=0;j<n;j++){ int v=ReadInt(); int aa=(a+j)&65535; mem[aa]=v;
                if(written[aa]==0){ written[aa]=1; wlist[nw]=aa; nw++; } }
        }
        // initial memory is also the expected memory unless changed
        for(int i=0;i<nw;i++){ int aa=wlist[i]; expMem[aa]=mem[aa]; expSet[aa]=1; }
        nev=0;
        Z80Run(tEnd);
        ReadState();
        int bad=0;
        for(int k=0;k<20;k++){
            int want=regs[k];
            int got=GetReg(k);
            if(got!=want){
                if(bad==0) printf("FAIL %s:", name);
                printf(" %s=%04x(want %04x)", RNAME[k], got, want);
                bad=1;
            }
        }
        nb=ReadInt();
        for(int b=0;b<nb;b++){
            int a=ReadInt(); int n=ReadInt();
            for(int j=0;j<n;j++){ int v=ReadInt(); int aa=(a+j)&65535; expMem[aa]=v; expSet[aa]=1;
                if(written[aa]==0){ written[aa]=1; wlist[nw]=aa; nw++; } }
        }
        for(int i=0;i<nw;i++){
            int aa=wlist[i];
            int want=0; if(expSet[aa]!=0) want=expMem[aa];
            if(mem[aa]!=want){
                if(bad==0) printf("FAIL %s:", name);
                printf(" mem[%04x]=%02x(want %02x)", aa, mem[aa], want);
                bad=1;
            }
        }
        for(int i=0;i<nw;i++){ expSet[wlist[i]]=0; }
        int ne=ReadInt();
        int evBad=0;
        if(ne!=nev) evBad=1;
        for(int e=0;e<ne;e++){
            int et=ReadInt(); int ek=ReadInt(); int ea=ReadInt();
            if(e<nev) if(e<256){ if(evT[e]!=et || evK[e]!=ek || evA[e]!=ea) evBad=1; }
        }
        if(evBad!=0){
            if(bad==0) printf("FAIL %s:", name);
            printf(" contention events differ (%d, want %d)", nev, ne);
            bad=1;
        }
        if(bad!=0){ printf("\n"); nfail++; }
        ntests++;
    }
    printf("%d tests, %d failed\n", ntests, nfail);
    return 0;
}
