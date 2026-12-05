// cputest.cpp - runs the SingleStepTests 6502 suite against cpu6502.h.
//
//   python3 sst_tests.py <65x02>/6502/v1 200 > cputests.txt
//   Scinc cputest.cpp [cputests.txt]
//
// Every test sets the registers and memory, runs one instruction and
// compares registers, memory, and every bus cycle (address, value, read or
// write) with the recorded chip. JAM opcodes lock the bus, so for them only
// the registers are compared.
#include <stdio.h>

typedef char* pchar;

int mem[65536];
int busA[64];
int busV[64];
int busW[64];
int nbus=0;

int BusR(int a){
    int v=mem[a];
    if(nbus<64){ busA[nbus]=a; busV[nbus]=v; busW[nbus]=0; }
    nbus++;
    return v;
}
void BusW(int a, int v){
    mem[a]=v;
    if(nbus<64){ busA[nbus]=a; busV[nbus]=v; busW[nbus]=1; }
    nbus++;
}
#define CPU_READ(v,a) v=BusR(a);
#define CPU_WRITE(a,v) BusW(a,v);
#define CPU_READZ(v,a) v=BusR(a);
#define CPU_WRITEZ(a,v) BusW(a,v);
#define CPU_WRITES(a,v) BusW(a,v);

#define CPU_SYNC
#include "cpu6502.h"

FILE* tf;
int eofHit=0;

int ReadInt(){
    int c=fgetc(tf);
    while(c==' ' || c=='\n' || c=='\r') c=fgetc(tf);
    if(c<0){ eofHit=1; return 0; }
    int v=0;
    while(c>='0' && c<='9'){ v=v*10+(c-'0'); c=fgetc(tf); }
    return v;
}

int st[8];
int ramA[256];
int ramV[256];
int nram=0;

void ReadState(){
    for(int i=0;i<6;i++) st[i]=ReadInt();
    nram=ReadInt();
    for(int i=0;i<nram;i++){ ramA[i]=ReadInt(); ramV[i]=ReadInt(); }
}

int failsOp[256];
int testsOp[256];

int main(int argc, pchar* argv){
    char* name="cputests.txt";
    if(argc>1) name=argv[1];
    tf=fopen(name,"rb");
    if(tf==0){ printf("cannot open %s\n",name); return 1; }
    for(int i=0;i<65536;i++) mem[i]=0;
    for(int i=0;i<256;i++){ failsOp[i]=0; testsOp[i]=0; }
    int total=0;
    int failed=0;
    int shown=0;
    int touched[512];
    int nt=0;
    while(1){
        int op=ReadInt();
        if(eofHit!=0) break;
        ReadState();
        CpuClear();
        rPC=st[0]; rS=st[1]; rA=st[2]; rX=st[3]; rY=st[4]; UnpackP(st[5]);
        nt=0;
        for(int i=0;i<nram;i++){ mem[ramA[i]]=ramV[i]; touched[nt]=ramA[i]; nt++; }
        nbus=0;
        CpuRun(1);
        ReadState();
        int bad=0;
        if(rPC!=st[0]) bad=1;
        if(rS!=st[1]) bad=bad|2;
        if(rA!=st[2]) bad=bad|4;
        if(rX!=st[3]) bad=bad|8;
        if(rY!=st[4]) bad=bad|16;
        if((PackP()|0x30)!=(st[5]|0x30)) bad=bad|32;
        for(int i=0;i<nram;i++) if(mem[ramA[i]]!=ramV[i]) bad=bad|64;
        int nc=ReadInt();
        int isJam=jam;
        for(int i=0;i<nc;i++){
            int a=ReadInt(); int v=ReadInt(); int w=ReadInt();
            if(isJam==0){
                if(i>=nbus) bad=bad|128;
                else if(busA[i]!=a || busV[i]!=v || busW[i]!=w) bad=bad|128;
            }
        }
        if(isJam==0) if(nbus!=nc) bad=bad|256;
        if(isJam==0) if(cy!=nc) bad=bad|512;
        for(int i=0;i<nt;i++) mem[touched[i]]=0;
        for(int i=0;i<nbus;i++) if(i<64) mem[busA[i]]=0;
        total++;
        testsOp[op]++;
        if(bad!=0){
            failed++;
            failsOp[op]++;
            if(shown<12){
                shown++;
                printf("FAIL op %02X: bad=%x  pc %d/%d s %d/%d a %d/%d x %d/%d y %d/%d p %02X/%02X bus %d/%d\n",op,bad,rPC,st[0],rS,st[1],rA,st[2],rX,st[3],rY,st[4],PackP(),st[5]|0x30,nbus,nc);
            }
        }
    }
    int opsBad=0;
    for(int i=0;i<256;i++) if(failsOp[i]>0){ opsBad++; printf("  %02X: %d of %d failed\n",i,failsOp[i],testsOp[i]); }
    printf("%d tests, %d failed (%d opcodes)\n",total,failed,opsBad);
    return 0;
}
