// cputest386.cpp - runs the 80386 single-step tests (real mode, recorded
// from a 386EX) against the 386 core, cpu386.h.
//
//   python3 sst386_convert.py [N] > cputests386.txt    (see README.md)
//   Scinc cputest386.cpp [cputests386.txt] [-v]
//
// Every test sets the registers and the memory it uses, runs the
// instruction and the HLT after it (or after where it went: an exception's
// handler is a HLT too), and compares the registers and the memory written
// with what the real 386 did. Flags the 386 leaves undefined for an
// instruction are masked out, as the suite's metadata says, in the register
// and where an exception pushed them. Cycle counts are not compared.
#include <stdio.h>

typedef char* pchar;

int mem[16777220];
int amask=16777215;

#define MEMSIZE 16777216
#define RAMLO 0x100000
#define RD(a) mem[a]
#define WR(a,v) { mem[a]=(v); }
int BusRd(int a){ return mem[a]; }

int irqLine=0;
int IrqAck(){ return 8; }
int PortIn(int port){ return 255; }
void PortOut(int port, int v){ }
int PortInW(int port){ return 65535; }
void PortOutW(int port, int v){ }

#include "cpu386.h"

// a triple fault (not in these tests)
void CpuShutdown()
{
}

FILE* tf;
int eofHit=0;

int ReadInt()
{
    int c=fgetc(tf);
    while(c==' '||c=='\n'||c=='\r')c=fgetc(tf);
    if(c<0)
    {
        eofHit=1;
        return 0;
    }
    int neg=0;
    if(c=='-')
    {
        neg=1;
        c=fgetc(tf);
    }
    int v=0;
    while(c>='0'&&c<='9')
    {
        v=v*10+(c-'0');
        c=fgetc(tf);
    }
    if(neg!=0)v=-v;
    return v;
}

// a word (the next non-blank characters) into s
void ReadWord(char* s, int max)
{
    int c=fgetc(tf);
    while(c==' '||c=='\n'||c=='\r')c=fgetc(tf);
    int n=0;
    while(c>32)
    {
        if(n<max-1)
        {
            s[n]=c;
            n++;
        }
        c=fgetc(tf);
    }
    s[n]=0;
    if(c<0)eofHit=1;
}

// the rest of the line into s
void ReadLine(char* s, int max)
{
    int c=fgetc(tf);
    while(c==' ')c=fgetc(tf);
    int n=0;
    while(c>=0&&c!='\n')
    {
        if(n<max-1)
        {
            s[n]=c;
            n++;
        }
        c=fgetc(tf);
    }
    s[n]=0;
}

char tag[8];
char file[16];
char lastFile[16];
char name[128];
int ini[16];
int flagAt=-1;      // where an exception pushed the flags, or -1
int fin[16];
int wa[256];
int wvl[256];
char rn[64];

// test order: eax ebx ecx edx esi edi ebp esp cs ds es fs gs ss eip eflags
int regOf[8]={0,3,1,2,6,7,5,4};
int segOf[6]={1,3,0,4,5,2};

void SetRegs(int* r)
{
    for(int i=0;i<8;i++)rg[regOf[i]]=r[i];
    for(int i=0;i<6;i++)
    {
        int s=segOf[i];
        int acc=0x93;
        if(s==1)acc=0x9B;
        SegSet(s,r[8+i]&65535,(r[8+i]&65535)<<4,65535,acc);
    }
    ip=r[14];
    fl=r[15];
}

int GetReg(int k)
{
    if(k<8)return rg[regOf[k]];
    if(k<14)return sr[segOf[k-8]];
    if(k==14)return ip;
    return fl;
}

// the bits of the byte at a to compare: the flags an exception pushed are
// masked like the flags register
int MemMask(int a, int mask)
{
    if(flagAt>=0)
    {
        if(a==flagAt)return mask&255;
        if(a==flagAt+1)return (mask>>8)&255;
    }
    return 255;
}

int SameStr(char* a, char* b)
{
    int i=0;
    while(a[i]!=0)
    {
        if(a[i]!=b[i])return 0;
        i++;
    }
    if(b[i]!=0)return 0;
    return 1;
}

void CopyStr(char* d, char* s)
{
    int i=0;
    while(s[i]!=0)
    {
        d[i]=s[i];
        i++;
    }
    d[i]=0;
}

int main(int argc, pchar* argv)
{
    char* path="cputests386.txt";
    int verbose=0;
    for(int i=1;i<argc;i++)
    {
        if(argv[i][0]=='-'&&argv[i][1]=='v')verbose=1;
        else path=argv[i];
    }
    tf=fopen(path,"rb");
    if(tf==0)
    {
        printf("Can't open %s (see README.md: making the tests)\n",path);
        return 1;
    }
    char* names="eax ebx ecx edx esi edi ebp esp cs ds es fs gs ss eip eflags ";
    CpuTables();
    CpuReset();
    cpuStep=1;
    for(int i=0;i<16777220;i++)mem[i]=0;
    int total=0;
    int failed=0;
    int fileFail=0;
    int fileTotal=0;
    int filesBad=0;
    lastFile[0]=0;
    while(1)
    {
        ReadWord(tag,8);
        if(eofHit!=0)break;
        ReadWord(file,16);
        int idx=ReadInt();
        int mask=ReadInt();
        ReadLine(name,128);
        if(SameStr(file,lastFile)==0)
        {
            if(lastFile[0]!=0&&fileFail!=0)
            {
                printf("  %s: %d of %d failed\n",lastFile,fileFail,fileTotal);
                filesBad++;
            }
            CopyStr(lastFile,file);
            fileFail=0;
            fileTotal=0;
        }
        ReadWord(tag,8);
        flagAt=-1;
        if(tag[0]=='E')
        {
            flagAt=ReadInt();
            ReadWord(tag,8);
        }
        for(int i=0;i<16;i++)ini[i]=ReadInt();
        ReadWord(tag,8);
        int n=ReadInt();
        for(int i=0;i<n;i++)
        {
            int a=ReadInt();
            mem[a]=ReadInt();
        }
        ReadWord(tag,8);
        for(int i=0;i<16;i++)fin[i]=ReadInt();
        ReadWord(tag,8);
        int nw=ReadInt();
        for(int i=0;i<nw;i++)
        {
            int a=ReadInt();
            int v=ReadInt();
            if(i<256)
            {
                wa[i]=a;
                wvl[i]=v;
            }
        }
        if(nw>256)nw=256;
        SetRegs(ini);
        halted=0;
        faultN=-1;
        for(int j=0;j<4;j++)
        {
            if(halted!=0)break;
            CpuRun(cT+100000000);
        }
        int bad=0;
        for(int i=0;i<16;i++)
        {
            int got=GetReg(i);
            int want=fin[i];
            if(i==15)
            {
                got=got&mask;
                want=want&mask;
            }
            if(got!=want)bad=1;
        }
        for(int i=0;i<nw;i++)
        {
            int mm=MemMask(wa[i],mask);
            if((mem[wa[i]]&mm)!=(wvl[i]&mm))bad=1;
        }
        total++;
        fileTotal++;
        if(bad!=0)
        {
            failed++;
            fileFail++;
            if(fileFail<=1||verbose!=0)
            {
                printf("FAIL %s #%d %s\n",file,idx,name);
                for(int i=0;i<16;i++)
                {
                    int got=GetReg(i);
                    int want=fin[i];
                    if(i==15)
                    {
                        got=got&mask;
                        want=want&mask;
                    }
                    if(got!=want)
                    {
                        int k=0;
                        int j=0;
                        while(k<i)
                        {
                            if(names[j]==' ')k++;
                            j++;
                        }
                        int l=0;
                        while(names[j]!=' ')
                        {
                            rn[l]=names[j];
                            l++;
                            j++;
                        }
                        rn[l]=0;
                        printf("    %s: got %08x want %08x (was %08x)\n",rn,got,want,ini[i]);
                    }
                }
                for(int i=0;i<nw;i++)
                {
                    int mm=MemMask(wa[i],mask);
                    if((mem[wa[i]]&mm)!=(wvl[i]&mm))printf("    mem %06x: got %02x want %02x\n",wa[i],mem[wa[i]],wvl[i]);
                }
            }
        }
    }
    if(fileFail!=0)
    {
        printf("  %s: %d of %d failed\n",lastFile,fileFail,fileTotal);
        filesBad++;
    }
    printf("%d tests, %d failed (%d opcode files with failures)\n",total,failed,filesBad);
    fclose(tf);
    return 0;
}
