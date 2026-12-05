// cputest.cpp - runs the 8088 or 80286 single-step tests against the CPU
// core.
//
//   python3 sst_convert.py [N] > cputests.txt    (see README.md)
//   Scinc cputest.cpp [cputests.txt] [-v]
//   python3 sst286_convert.py [N] > cputests286.txt
//   Scinc cputest.cpp -286 [cputests286.txt] [-v]
//
// The 286's tests end with a HLT after the instruction (or where it jumped
// to), so IP moves one more; their memory goes past 1M (21 address lines).
//
// Every test sets the registers and the memory it uses, runs one
// instruction and compares all registers and the memory the instruction
// wrote with what the real 8088 did. Flags the 8088 leaves undefined for
// an instruction are masked out, as the test suite's metadata says.
// When the instruction raises an interrupt (a divide error), the flags it
// pushes are masked the same way. Cycle counts are not compared: the core's
// timing is approximate.
#include <stdio.h>

typedef char* pchar;

int mem[2097152];
int amask=1048575;

#define AMASK amask
#define RD(a) mem[a]
#define WR(a,v) { mem[a]=(v); }
int BusRd(int a){ return mem[a]; }

int irqLine=0;
int IrqAck(){ return 8; }
int PortIn(int port){ return 255; }
void PortOut(int port, int v){ }
int PortInW(int port){ return 65535; }
void PortOutW(int port, int v){ }

#include "cpu8088.h"

// a triple fault (protected mode, not in these tests)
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
int ini[14];
int flagAt=-1;      // where an exception pushed the flags (286 tests), or -1
int fin[14];
int wa[256];
int wv[256];
char rn[64];

void SetRegs(int* r)
{
    // test order: ax bx cx dx cs ss ds es sp bp si di ip flags
    rg[0]=r[0];
    rg[3]=r[1];
    rg[1]=r[2];
    rg[2]=r[3];
    sr[1]=r[4];
    sr[2]=r[5];
    sr[3]=r[6];
    sr[0]=r[7];
    rg[4]=r[8];
    rg[5]=r[9];
    rg[6]=r[10];
    rg[7]=r[11];
    ip=r[12];
    fl=r[13];
    for(int i=0;i<4;i++)sb[i]=sr[i]<<4;
}

int GetReg(int k)
{
    if(k==0)return rg[0];
    if(k==1)return rg[3];
    if(k==2)return rg[1];
    if(k==3)return rg[2];
    if(k==4)return sr[1];
    if(k==5)return sr[2];
    if(k==6)return sr[3];
    if(k==7)return sr[0];
    if(k==8)return rg[4];
    if(k==9)return rg[5];
    if(k==10)return rg[6];
    if(k==11)return rg[7];
    if(k==12)return ip;
    return fl;
}

// the bits of the byte at a to compare: the flags pushed at SS:SP-2 by an
// interrupt are masked like the flags register
int MemMask(int a, int mask)
{
    int fa=((ini[5]<<4)+((ini[8]-2)&65535))&1048575;
    int fb=((ini[5]<<4)+((ini[8]-1)&65535))&1048575;
    if(flagAt>=0)
    {
        fa=flagAt;
        fb=flagAt+1;
    }
    if(a==fa)return mask&255;
    if(a==fb)return mask>>8;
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
    char* path="cputests.txt";
    int verbose=0;
    int is286=0;
    for(int i=1;i<argc;i++)
    {
        if(argv[i][0]=='-'&&argv[i][1]=='v')verbose=1;
        else if(argv[i][0]=='-'&&argv[i][1]=='2')
        {
            is286=1;
            path="cputests286.txt";
        }
        else path=argv[i];
    }
    if(is286!=0)
    {
        cpu286=1;
        flTop=0;
        amask=2097151;
    }
    tf=fopen(path,"rb");
    if(tf==0)
    {
        printf("Can't open %s (see README.md: making the tests)\n",path);
        return 1;
    }
    char* names="ax bx cx dx cs ss ds es sp bp si di ip flags ";
    CpuTables();
    CpuReset();
    cpuStep=1;
    for(int i=0;i<2097152;i++)mem[i]=0;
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
        for(int i=0;i<14;i++)ini[i]=ReadInt();
        ReadWord(tag,8);
        int n=ReadInt();
        for(int i=0;i<n;i++)
        {
            int a=ReadInt();
            mem[a]=ReadInt();
        }
        ReadWord(tag,8);
        for(int i=0;i<14;i++)fin[i]=ReadInt();
        ReadWord(tag,8);
        int nw=ReadInt();
        for(int i=0;i<nw;i++)
        {
            int a=ReadInt();
            int v=ReadInt();
            if(i<256)
            {
                wa[i]=a;
                wv[i]=v;
            }
        }
        if(nw>256)nw=256;
        SetRegs(ini);
        halted=0;
        CpuRun(cT+100000000);
        // the HLT that ends a 286 test (unless it is the instruction)
        if(is286!=0&&cpuOp!=0xF4)ip=(ip+1)&65535;
        int bad=0;
        for(int i=0;i<14;i++)
        {
            int got=GetReg(i);
            int want=fin[i];
            if(i==13)
            {
                got=got&mask;
                want=want&mask;
            }
            if(got!=want)bad=1;
        }
        for(int i=0;i<nw;i++)
        {
            int mm=MemMask(wa[i],mask);
            if((mem[wa[i]]&mm)!=(wv[i]&mm))bad=1;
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
                for(int i=0;i<14;i++)
                {
                    int got=GetReg(i);
                    int want=fin[i];
                    if(i==13)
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
                        printf("    %s: got %04x want %04x (was %04x)\n",rn,got,want,ini[i]);
                    }
                }
                for(int i=0;i<nw;i++)
                {
                    int mm=MemMask(wa[i],mask);
                    if((mem[wa[i]]&mm)!=(wv[i]&mm))printf("    mem %05x: got %02x want %02x\n",wa[i],mem[wa[i]],wv[i]);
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
