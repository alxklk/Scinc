// fpu287.h - the 80287 numeric coprocessor (pcat286.cpp). The CPU core
// (cpu8088.h, built with FPU) hands it every ESC instruction (D8h-DFh)
// after decoding the address: FpuEsc(opcode, ModR/M byte).
//
// The 287 computes in 80 bits; this one keeps its eight registers as
// doubles (53 bit mantissas, the host's arithmetic), which is what the
// precision control's 53 bit setting gives on the real chip. Everything
// else is the 287's: the register stack and its tags, the status and
// control words, every instruction of the 8087/287 set with its memory
// formats (16, 32 and 64 bit integers, 32, 64 and 80 bit reals, 18 digit
// packed BCD), the rounding modes for FIST, FBSTP, FRNDINT and the 32 bit
// stores, 24 bit precision control, the exceptions with their masked
// responses (the indefinite NaN, infinities), the environment in its real
// and protected mode layouts, FSAVE and FRSTOR, and the 287's partial
// remainder and transcendental instructions (computed here: Scinc has
// sqrt, exp, tan and atan2, the logarithms are series). An unmasked
// exception sets ES and asks for the machine's interrupt (FpuIrq: IRQ 13 on
// the AT, which its BIOS turns into an NMI).
//
// Scinc reads decimal literals as 32 bit floats: the constants below are
// made from their bit patterns, and only literals a float holds exactly
// (powers of two, small integers) are written as numbers.

double fr[8];               // the registers, by physical number
int fempty[8];              // 1: tag empty
int ftop=0;
int fsw=0;                  // the status word but TOP
int fcw=0x37F;
int fx=0;                   // the exceptions of the instruction under way
int fipOff=0;               // the last instruction and operand (FSTENV)
int fipSel=0;
int fopc=0;
int fdpOff=0;
int fdpSel=0;
int fpuOn=1;                // 0: no coprocessor (-nofpu)
int fpuMul=9;               // CPU cycles per two 287 clocks (the AT: 4.5)

#define FIE 1
#define FDE 2
#define FZE 4
#define FOE 8
#define FUE 16
#define FPE 32

double fpP2[2200];          // 2^n, n=-1100..1099
double fpInf=1.0;
double fpNan=0.0;           // the indefinite (a negative quiet NaN)
double fpZero=0.0;
double fpL2T=0.0;
double fpL2E=0.0;
double fpPi=0.0;
double fpLG2=0.0;
double fpLN2=0.0;
double fpE9=1000000000.0;   // 10^9 (a float holds it)
double fpE18=0.0;

void FpuIrq();

double FpP2(int n)
{
    if(n<-1099)n=-1099;
    if(n>1099)n=1099;
    return fpP2[n+1100];
}

int FpIsNan(double x)
{
    if(x>=x)return 0;
    return 1;
}

// a double from its IEEE bits
double FpMake(int hi, int lo)
{
    int e=(hi>>20)&0x7FF;
    double m=(double)(hi&0xFFFFF)*FpP2(32)+(double)((lo>>16)&0xFFFF)*65536.0+(double)(lo&0xFFFF);
    double v=0.0;
    if(e==0x7FF)
    {
        v=fpInf;
        if(m!=0.0)v=-fpNan;
    }
    else if(e==0)v=m*FpP2(-1074);
    else v=(m+FpP2(52))*FpP2(e-1075);
    if(hi<0)v=-v;
    return v;
}

void FpuInitTables()
{
    fpP2[1100]=1.0;
    for(int i=1101;i<2200;i++)fpP2[i]=fpP2[i-1]*2.0;
    for(int i=1099;i>=0;i--)fpP2[i]=fpP2[i+1]*0.5;
    fpInf=1.0/fpZero;
    fpNan=fpInf-fpInf;
    if(fpNan>=fpNan)fpNan=fpZero/fpZero;
    fpL2T=FpMake(0x400A934F,0x0979A371);
    fpL2E=FpMake(0x3FF71547,0x652B82FE);
    fpPi=FpMake(0x400921FB,0x54442D18);
    fpLG2=FpMake(0x3FD34413,0x509F79FF);
    fpLN2=FpMake(0x3FE62E42,0xFEFA39EF);
    fpE18=fpE9*fpE9;
}

// ---------------------------------------------------------------- the parts of a double
int fdC=0;                  // 0 zero, 1 finite, 2 infinity, 3 NaN
int fdS=0;                  // the sign
int fdE=0;                  // the exponent (finite): x = fdM * 2^fdE
double fdM=1.0;             // in [1,2)

void FpDec(double x)
{
    fdS=0;
    if(FpIsNan(x)!=0)
    {
        fdC=3;
        fdS=1;
        return;
    }
    double a=x;
    if(x<0.0)
    {
        fdS=1;
        a=-x;
    }
    if(a==0.0)
    {
        fdC=0;
        if((1.0/x)<0.0)fdS=1;
        return;
    }
    if(a==fpInf)
    {
        fdC=2;
        return;
    }
    fdC=1;
    int lo=0;
    int hi=2045;
    while(lo<hi)
    {
        int mid=(lo+hi+1)/2;
        if(FpP2(mid-1022)<=a)lo=mid; else hi=mid-1;
    }
    fdE=lo-1022;
    fdM=a*FpP2(-fdE);
}

// y >= 0 (below 2^64): the integer at or below
double FpFloorPos(double y)
{
    if(y>=FpP2(52))return y;
    double t=(y+FpP2(52))-FpP2(52);
    if(t>y)t=t-1.0;
    return t;
}

// rounded to an integer by the control word's RC (PE if it changed)
double FpRint(double x)
{
    double a=x;
    if(x<0.0)a=-x;
    if((a<FpP2(52))==0)return x;
    if(a==0.0)return x;
    double r=(a+FpP2(52))-FpP2(52);
    if(x<0.0)r=-r;
    int rc=(fcw>>10)&3;
    if(rc==1)
    {
        if(r>x)r=r-1.0;
    }
    else if(rc==2)
    {
        if(r<x)r=r+1.0;
    }
    else if(rc==3)
    {
        if(x>=0.0)
        {
            if(r>x)r=r-1.0;
        }
        else
        {
            if(r<x)r=r+1.0;
        }
    }
    if(r!=x)fx=fx|FPE;
    if(r==0.0)
    {
        if(x<0.0)r=-fpZero;
    }
    return r;
}

// x rounded to n bits of mantissa by RC
double FpRound(double x, int n)
{
    FpDec(x);
    if(fdC!=1)return x;
    double sm=fdM*FpP2(n-1);
    if(fdS!=0)sm=-sm;
    return FpRint(sm)*FpP2(fdE-n+1);
}

// the precision control (24 bits; 53 and 64 are the host's)
double FpPrec(double x)
{
    if((fcw&0x300)==0)return FpRound(x,24);
    return x;
}

// ---------------------------------------------------------------- memory
int FpChk(int n, int w)
{
    if(pe!=0)
    {
        if(SegChk(eaSeg,eaOff,n,w)!=0)return 1;
    }
    return 0;
}

#ifdef CPU386
// the operand's bytes (a fault stops the instruction after the ESC)
int FpRdB(int i)
{
    if(faultN>=0)return 0;
    return Rd8(eaSeg,(eaOff+i)&(asz*-65536|65535));
}
#else
int FpRdB(int i)
{
    int x=0;
    LBR(x,eaSeg,(eaOff+i)&65535)
    return x;
}
#endif

int FpRdW(int i)
{
    return FpRdB(i)|(FpRdB(i+1)<<8);
}

#ifdef CPU386
void FpWrB(int i, int v)
{
    if(faultN>=0)return;
    Wr8(eaSeg,(eaOff+i)&(asz*-65536|65535),v);
}
#else
void FpWrB(int i, int v)
{
    WR(PH(eaSeg,(eaOff+i)&65535),v&255)
}
#endif

void FpWrW(int i, int v)
{
    FpWrB(i,v);
    FpWrB(i+1,v>>8);
}

double FpLdM32(int o)
{
    int f=FpRdB(o)|(FpRdB(o+1)<<8)|((FpRdB(o+2)&127)<<16);
    int e=((FpRdB(o+3)&127)<<1)|(FpRdB(o+2)>>7);
    double v=0.0;
    if(e==255)
    {
        v=fpInf;
        if(f!=0)v=-fpNan;
    }
    else if(e==0)v=(double)f*FpP2(-149);
    else v=(double)(f+8388608)*FpP2(e-150);
    if((FpRdB(o+3)&128)!=0)v=-v;
    return v;
}

double FpLdM64(int o)
{
    int lo=FpRdW(o)|(FpRdW(o+2)<<16);
    int hi=FpRdW(o+4)|(FpRdW(o+6)<<16);
    return FpMake(hi,lo);
}

double FpLdM80(int o)
{
    int se=FpRdW(o+8);
    int e=se&0x7FFF;
    double m=(((double)FpRdW(o+6)*65536.0+(double)FpRdW(o+4))*65536.0+(double)FpRdW(o+2))*65536.0+(double)FpRdW(o);
    double v=0.0;
    if(e==0x7FFF)
    {
        v=fpInf;
        if(((FpRdW(o+6)&0x7FFF)|FpRdW(o+4)|FpRdW(o+2)|FpRdW(o))!=0)v=-fpNan;
    }
    else if(m!=0.0)
    {
        e=e-16383;
        if(e<-1100)e=-1100;
        if(e>1100)e=1100;
        v=(m*FpP2(-63))*FpP2(e);
    }
    if((se&0x8000)!=0)v=-v;
    return v;
}

// an integer of n bytes (2, 4, 8)
double FpLdInt(int o, int n)
{
    if(n==2)
    {
        int w=FpRdW(o);
        if(w>=32768)w=w-65536;
        return (double)w;
    }
    int top=FpRdW(o+n-2);
    if(top>=32768)top=top-65536;
    double v=(double)top;
    for(int i=n-4;i>=0;i=i-2)v=v*65536.0+(double)FpRdW(o+i);
    return v;
}

double FpLdBcd(int o)
{
    int lo=0;
    int hi=0;
    for(int i=8;i>=0;i--)
    {
        int b=FpRdB(o+i);
        int d1=b>>4;
        int d0=b&15;
        if(i>=5)
        {
            hi=hi*100+d1*10+d0;
        }
        else if(i==4)
        {
            hi=hi*10+d1;
            lo=d0;
        }
        else lo=lo*100+d1*10+d0;
    }
    double v=(double)hi*fpE9+(double)lo;
    if((FpRdB(o+9)&128)!=0)v=-v;
    return v;
}

void FpStM32(int o, double x)
{
    int bits=0;
    FpDec(x);
    int s=fdS<<31;
    if(fdC==3)bits=0xFFC00000;
    else if(fdC==2)bits=s|0x7F800000;
    else if(fdC==1)
    {
        int e=fdE;
        double m=0.0;
        // the signed value rounded (RC), then its magnitude
        double sm=0.0;
        if(e<-126)sm=fdM*FpP2(e+149); else sm=fdM*8388608.0;
        if(fdS!=0)sm=-sm;
        m=FpRint(sm);
        if(m<0.0)m=-m;
        if(e<-126)
        {
            // a denormal: the fraction at 2^-149
            fx=fx|FUE;
            if(m>=8388608.0)bits=s|0x00800000;
            else bits=s|(int)m;
        }
        else
        {
            if(m>=16777216.0)
            {
                m=8388608.0;
                e++;
            }
            if(e>127)
            {
                fx=fx|FOE|FPE;
                bits=s|0x7F800000;
            }
            else bits=s|((e+127)<<23)|((int)m-8388608);
        }
    }
    else bits=s;
    FpWrW(o,bits&65535);
    FpWrW(o+2,(bits>>16)&65535);
}

void FpStM64(int o, double x)
{
    FpDec(x);
    int hi=fdS<<31;
    int lo=0;
    if(fdC==3)hi=0xFFF80000;
    else if(fdC==2)hi=hi|0x7FF00000;
    else if(fdC==1)
    {
        double f=(fdM-1.0)*1048576.0;
        int h=(int)f;
        f=(f-(double)h)*65536.0;
        int l1=(int)f;
        f=(f-(double)l1)*65536.0;
        int l0=(int)f;
        hi=hi|((fdE+1023)<<20)|h;
        lo=(l1<<16)|l0;
    }
    FpWrW(o,lo&65535);
    FpWrW(o+2,(lo>>16)&65535);
    FpWrW(o+4,hi&65535);
    FpWrW(o+6,(hi>>16)&65535);
}

void FpStM80(int o, double x)
{
    FpDec(x);
    int se=fdS<<15;
    int w3=0;
    int w2=0;
    int w1=0;
    int w0=0;
    if(fdC==3)
    {
        se=0xFFFF;
        w3=0xC000;
    }
    else if(fdC==2)
    {
        se=se|0x7FFF;
        w3=0x8000;
    }
    else if(fdC==1)
    {
        se=se|(fdE+16383);
        double f=fdM*32768.0;
        w3=(int)f;
        f=(f-(double)w3)*65536.0;
        w2=(int)f;
        f=(f-(double)w2)*65536.0;
        w1=(int)f;
        f=(f-(double)w1)*65536.0;
        w0=(int)f;
    }
    FpWrW(o,w0);
    FpWrW(o+2,w1);
    FpWrW(o+4,w2);
    FpWrW(o+6,w3);
    FpWrW(o+8,se);
}

// FIST: n bytes (2, 4, 8); out of range: invalid (the integer indefinite)
void FpStInt(int o, int n, double x)
{
    double r=FpRint(x);
    double lim=FpP2(n*8-1);
    int bad=FpIsNan(r);
    if(r>=lim)bad=1;
    if(r<-lim)bad=1;
    int w[4];
    for(int i=0;i<4;i++)w[i]=0;
    if(bad!=0)
    {
        fx=fx|FIE;
        if((fcw&FIE)==0)return;
        w[n/2-1]=0x8000;
    }
    else
    {
        double a=r;
        if(r<0.0)a=-r;
        for(int i=0;i<n/2;i++)
        {
            double q=FpFloorPos(a/65536.0);
            w[i]=(int)(a-q*65536.0);
            a=q;
        }
        if(r<0.0)
        {
            int c=1;
            for(int i=0;i<n/2;i++)
            {
                int t=((~w[i])&65535)+c;
                w[i]=t&65535;
                c=t>>16;
            }
        }
    }
    for(int i=0;i<n/2;i++)FpWrW(o+i*2,w[i]);
}

void FpStBcd(int o, double x)
{
    double r=FpRint(x);
    double a=r;
    if(r<0.0)a=-r;
    if((FpIsNan(r)!=0)|(a>=fpE18))
    {
        fx=fx|FIE;
        if((fcw&FIE)==0)return;
        for(int i=0;i<7;i++)FpWrB(o+i,0);
        FpWrB(o+7,0xC0);
        FpWrB(o+8,0xFF);
        FpWrB(o+9,0xFF);
        return;
    }
    double q=FpFloorPos(a/fpE9);
    double l=a-q*fpE9;
    while(l<0.0)
    {
        q=q-1.0;
        l=l+fpE9;
    }
    while(l>=fpE9)
    {
        q=q+1.0;
        l=l-fpE9;
    }
    int hi=(int)q;
    int lo=(int)l;
    int d[18];
    for(int i=0;i<9;i++)
    {
        d[i]=lo%10;
        lo=lo/10;
        d[9+i]=hi%10;
        hi=hi/10;
    }
    for(int i=0;i<9;i++)FpWrB(o+i,d[i*2]|(d[i*2+1]<<4));
    FpDec(r);
    FpWrB(o+9,fdS<<7);
}

// ---------------------------------------------------------------- the stack
// ST(i); an empty register is invalid (the masked response: the indefinite)
double FpSt(int i)
{
    int p=(ftop+i)&7;
    if(fempty[p]!=0)
    {
        fx=fx|FIE;
        return fpNan;
    }
    return fr[p];
}

void FpSet(int i, double v)
{
    int p=(ftop+i)&7;
    fr[p]=v;
    fempty[p]=0;
}

// the invalid, denormal or divide by zero exception is unmasked: the
// destination stays as it was
int FpBlocked()
{
    if((fx&(~fcw)&(FIE|FDE|FZE))!=0)return 1;
    return 0;
}

void FpPush(double v)
{
    int p=(ftop-1)&7;
    if(fempty[p]==0)
    {
        // stack overflow
        fx=fx|FIE;
        if((fcw&FIE)==0)return;
        v=fpNan;
    }
    ftop=p;
    fr[p]=v;
    fempty[p]=0;
}

void FpPop()
{
    fempty[ftop]=1;
    ftop=(ftop+1)&7;
}

// ---------------------------------------------------------------- arithmetic
// k: the reg field of D8h: 0 a+b, 1 a*b, 4 a-b, 5 b-a, 6 a/b, 7 b/a
double FpArith(int k, double a, double b)
{
    if(FpIsNan(a)!=0)return a;
    if(FpIsNan(b)!=0)return b;
    double r=0.0;
    if(k==0)r=a+b;
    else if(k==1)r=a*b;
    else if(k==4)r=a-b;
    else if(k==5)r=b-a;
    else
    {
        double n=a;
        double d=b;
        if(k==7)
        {
            n=b;
            d=a;
        }
        if(d==0.0)
        {
            if(n==0.0)
            {
                fx=fx|FIE;
                return fpNan;
            }
            if(FpIsNan(n-n)==0)fx=fx|FZE;
        }
        r=n/d;
    }
    if(FpIsNan(r)!=0)
    {
        fx=fx|FIE;
        return fpNan;
    }
    // infinite from finite operands: an overflow (but not x/0)
    if((FpIsNan(r-r)!=0)&(FpIsNan(a-a)==0)&(FpIsNan(b-b)==0)&((fx&FZE)==0))fx=fx|FOE|FPE;
    return FpPrec(r);
}

// FCOM: C3 C2 C0 (unordered: all, and invalid)
void FpCom(double a, double b)
{
    fsw=fsw&~0x4500;
    if((FpIsNan(a)|FpIsNan(b))!=0)
    {
        fx=fx|FIE;
        fsw=fsw|0x4500;
    }
    else if(a<b)fsw=fsw|0x0100;
    else if(a==b)fsw=fsw|0x4000;
}

// the 387's FUCOM: as FCOM, no invalid operation for NaNs
void FpUcom(double a, double b)
{
    int f0=fx;
    FpCom(a,b);
    fx=f0;
}

// e^t - 1, exact near 0
double FpExpm1(double t)
{
    double a=t;
    if(t<0.0)a=-t;
    if(a>=0.5)return exp(t)-1.0;
    double s=0.0;
    double term=t;
    for(int n=2;n<30;n++)
    {
        s=s+term;
        term=term*t/(double)n;
    }
    return s;
}

// 2 atanh(s): ln((1+s)/(1-s))
double FpAtanh2(double s)
{
    double s2=s*s;
    double sum=0.0;
    double term=s;
    for(int k=0;k<24;k++)
    {
        sum=sum+term/(double)(2*k+1);
        term=term*s2;
    }
    return 2.0*sum;
}

// x > 0, finite
double FpLog2(double x)
{
    FpDec(x);
    double m=fdM;
    int e=fdE;
    if(m*m>2.0)
    {
        m=m*0.5;
        e++;
    }
    return (double)e+FpAtanh2((m-1.0)/(m+1.0))*fpL2E;
}

double FpLog2p1(double x)
{
    double a=x;
    if(x<0.0)a=-x;
    if(a<0.25)return FpAtanh2(x/(2.0+x))*fpL2E;
    return FpLog2(1.0+x);
}

// FPREM: ST(0) = ST(0) - q*ST(1), q chopped; C0 C3 C1 the low bits of q,
// C2 when the exponents are 64 or more apart (a part done). The 387's
// FPREM1 (ieee 1): q rounded to the nearest (even)
void FpPrem(int ieee)
{
    double a=FpSt(0);
    double b=FpSt(1);
    if(FpBlocked()!=0)return;
    fsw=fsw&~0x4700;
    if((FpIsNan(a)|FpIsNan(b))!=0)
    {
        if(FpIsNan(a)==0)FpSet(0,b);
        return;
    }
    if((b==0.0)|(FpIsNan(a-a)!=0))
    {
        fx=fx|FIE;
        if((fcw&FIE)!=0)FpSet(0,fpNan);
        return;
    }
    if((a==0.0)|(FpIsNan(b-b)!=0))return;
    double A=a;
    if(a<0.0)A=-a;
    double B=b;
    if(b<0.0)B=-b;
    FpDec(A);
    int ea=fdE;
    FpDec(B);
    int d=ea-fdE;
    if(d<0)return;
    int kmin=0;
    if(d>=64)
    {
        kmin=d-63;
        fsw=fsw|0x0400;
    }
    int q=0;
    double r=A;
    for(int k=d;k>=kmin;k--)
    {
        q=(q<<1)&7;
        double t=(B*FpP2(k/2))*FpP2(k-k/2);
        if(r>=t)
        {
            r=r-t;
            q=q|1;
        }
    }
    if((ieee!=0)&(kmin==0))
    {
        // past half of B (or half, q odd): one more, the remainder negative
        if((r>B-r)|((r==B-r)&((q&1)!=0)))
        {
            r=r-B;
            q=q+1;
        }
    }
    if(a<0.0)r=-r;
    if(r==0.0)
    {
        if(a<0.0)r=-fpZero;
    }
    FpSet(0,r);
    if(kmin==0)
    {
        if((q&4)!=0)fsw=fsw|0x0100;
        if((q&2)!=0)fsw=fsw|0x4000;
        if((q&1)!=0)fsw=fsw|0x0200;
    }
}

// ---------------------------------------------------------------- state
void FpuReset()
{
    fcw=0x37F;
    fsw=0;
    ftop=0;
    for(int i=0;i<8;i++)
    {
        fempty[i]=1;
        fr[i]=0.0;
    }
    fipOff=0;
    fipSel=0;
    fopc=0;
    fdpOff=0;
    fdpSel=0;
}

int FpSw()
{
    return (fsw&~0x3800)|(ftop<<11);
}

int FpTag()
{
    int t=0;
    for(int p=0;p<8;p++)
    {
        int g=3;
        if(fempty[p]==0)
        {
            FpDec(fr[p]);
            g=2;
            if(fdC==1)g=0;
            if(fdC==0)g=1;
        }
        t=t|(g<<(p*2));
    }
    return t;
}

#ifdef CPU386
// the 387's 32 bit layouts (operand size 32): 28 bytes, each item a dword
int FpEnvLen()
{
    if(osz!=0)return 28;
    return 14;
}

void FpWrD(int i, int v)
{
    FpWrW(i,v);
    FpWrW(i+2,v>>16);
}

int FpRdD(int i)
{
    return (FpRdW(i)&65535)|(FpRdW(i+2)<<16);
}
#else
int FpEnvLen()
{
    return 14;
}
#endif

void FpStEnv()
{
#ifdef CPU386
    if(osz!=0)
    {
        FpWrD(0,fcw);
        FpWrD(4,FpSw());
        FpWrD(8,FpTag());
        if((pe!=0)&(v86==0))
        {
            FpWrD(12,fipOff);
            FpWrD(16,fipSel|(fopc<<16));
            FpWrD(20,fdpOff);
            FpWrD(24,fdpSel);
        }
        else
        {
            int ia=(fipSel<<4)+fipOff;
            int da=(fdpSel<<4)+fdpOff;
            FpWrD(12,ia&65535);
            FpWrD(16,((ia>>16)<<12)|fopc);
            FpWrD(20,da&65535);
            FpWrD(24,(da>>16)<<12);
        }
        return;
    }
#endif
    FpWrW(0,fcw);
    FpWrW(2,FpSw());
    FpWrW(4,FpTag());
    if(pe!=0)
    {
        FpWrW(6,fipOff);
        FpWrW(8,fipSel);
        FpWrW(10,fdpOff);
        FpWrW(12,fdpSel);
    }
    else
    {
        int ia=(fipSel<<4)+fipOff;
        int da=(fdpSel<<4)+fdpOff;
        FpWrW(6,ia&65535);
        FpWrW(8,(((ia>>16)&15)<<12)|fopc);
        FpWrW(10,da&65535);
        FpWrW(12,((da>>16)&15)<<12);
    }
}

void FpLdEnv()
{
#ifdef CPU386
    if(osz!=0)
    {
        fcw=FpRdW(0);
        int sw3=FpRdW(4);
        ftop=(sw3>>11)&7;
        fsw=sw3&~0x3800;
        int tw3=FpRdW(8);
        for(int p=0;p<8;p++)
        {
            fempty[p]=0;
            if(((tw3>>(p*2))&3)==3)fempty[p]=1;
        }
        if((pe!=0)&(v86==0))
        {
            fipOff=FpRdD(12);
            fipSel=FpRdW(16);
            fopc=FpRdW(18)&0x7FF;
            fdpOff=FpRdD(20);
            fdpSel=FpRdW(24);
        }
        else
        {
            fipOff=FpRdW(12);
            fipSel=(FpRdD(16)>>12)<<12;
            fopc=FpRdW(16)&0x7FF;
            fdpOff=FpRdW(20);
            fdpSel=(FpRdD(24)>>12)<<12;
        }
        return;
    }
#endif
    fcw=FpRdW(0);
    int sw=FpRdW(2);
    ftop=(sw>>11)&7;
    fsw=sw&~0x3800;
    int tw=FpRdW(4);
    for(int p=0;p<8;p++)
    {
        fempty[p]=0;
        if(((tw>>(p*2))&3)==3)fempty[p]=1;
    }
    if(pe!=0)
    {
        fipOff=FpRdW(6);
        fipSel=FpRdW(8);
        fdpOff=FpRdW(10);
        fdpSel=FpRdW(12);
    }
    else
    {
        fipOff=FpRdW(6);
        fipSel=(FpRdW(8)>>12)<<12;
        fopc=FpRdW(8)&0x7FF;
        fdpOff=FpRdW(10);
        fdpSel=(FpRdW(12)>>12)<<12;
    }
}

// ---------------------------------------------------------------- the instructions
int fpClk=0;

// ST(0) op mem or ST(i) (D8h, and the memory forms of DAh DCh DEh)
void FpArithSt0(int reg, double src)
{
    double a=FpSt(0);
    if((reg==2)|(reg==3))
    {
        FpCom(a,src);
        fpClk=45;
        if(FpBlocked()!=0)return;
        if(reg==3)FpPop();
        return;
    }
    double r=FpArith(reg,a,src);
    fpClk=85;
    if(reg==1)fpClk=130;
    if(reg>=6)fpClk=200;
    if(FpBlocked()!=0)return;
    FpSet(0,r);
}

void FpMemOp(int o, int reg)
{
    double v=0.0;
    if((o==0xD8)|(o==0xDA)|(o==0xDC)|(o==0xDE))
    {
        int n=4;
        if(o==0xDC)n=8;
        if(o==0xDE)n=2;
        if(FpChk(n,0)!=0)return;
        if(o==0xD8)v=FpLdM32(0);
        else if(o==0xDC)v=FpLdM64(0);
        else v=FpLdInt(0,n);
        FpArithSt0(reg,v);
        if(o!=0xD8)fpClk=fpClk+20;
        return;
    }
    if(o==0xD9)
    {
        if(reg==0)
        {
            if(FpChk(4,0)!=0)return;
            FpPush(FpLdM32(0));
            fpClk=45;
        }
        else if((reg==2)|(reg==3))
        {
            if(FpChk(4,1)!=0)return;
            v=FpSt(0);
            if(FpBlocked()!=0)return;
            FpStM32(0,v);
            if(reg==3)FpPop();
            fpClk=90;
        }
        else if(reg==4)
        {
            if(FpChk(FpEnvLen(),0)!=0)return;
            FpLdEnv();
            fpClk=40;
        }
        else if(reg==5)
        {
            if(FpChk(2,0)!=0)return;
            fcw=FpRdW(0)&0x1FFF;
            fpClk=10;
        }
        else if(reg==6)
        {
            if(FpChk(FpEnvLen(),1)!=0)return;
            FpStEnv();
            fcw=fcw|0x3F;
            fpClk=45;
        }
        else if(reg==7)
        {
            if(FpChk(2,1)!=0)return;
            FpWrW(0,fcw);
            fpClk=15;
        }
        return;
    }
    if(o==0xDB)
    {
        if(reg==0)
        {
            if(FpChk(4,0)!=0)return;
            FpPush(FpLdInt(0,4));
            fpClk=60;
        }
        else if((reg==2)|(reg==3))
        {
            if(FpChk(4,1)!=0)return;
            v=FpSt(0);
            if(FpBlocked()!=0)return;
            FpStInt(0,4,v);
            if(FpBlocked()!=0)return;
            if(reg==3)FpPop();
            fpClk=90;
        }
        else if(reg==5)
        {
            if(FpChk(10,0)!=0)return;
            FpPush(FpLdM80(0));
            fpClk=55;
        }
        else if(reg==7)
        {
            if(FpChk(10,1)!=0)return;
            v=FpSt(0);
            if(FpBlocked()!=0)return;
            FpStM80(0,v);
            FpPop();
            fpClk=60;
        }
        return;
    }
    if(o==0xDD)
    {
        if(reg==0)
        {
            if(FpChk(8,0)!=0)return;
            FpPush(FpLdM64(0));
            fpClk=45;
        }
        else if((reg==2)|(reg==3))
        {
            if(FpChk(8,1)!=0)return;
            v=FpSt(0);
            if(FpBlocked()!=0)return;
            FpStM64(0,v);
            if(reg==3)FpPop();
            fpClk=100;
        }
        else if(reg==4)
        {
            if(FpChk(FpEnvLen()+80,0)!=0)return;
            FpLdEnv();
            for(int i=0;i<8;i++)fr[(ftop+i)&7]=FpLdM80(FpEnvLen()+i*10);
            fpClk=210;
        }
        else if(reg==6)
        {
            if(FpChk(FpEnvLen()+80,1)!=0)return;
            FpStEnv();
            for(int i=0;i<8;i++)FpStM80(FpEnvLen()+i*10,fr[(ftop+i)&7]);
            FpuReset();
            fpClk=210;
        }
        else if(reg==7)
        {
            if(FpChk(2,1)!=0)return;
            FpWrW(0,FpSw());
            fpClk=15;
        }
        return;
    }
    if(o==0xDF)
    {
        if(reg==0)
        {
            if(FpChk(2,0)!=0)return;
            FpPush(FpLdInt(0,2));
            fpClk=50;
        }
        else if((reg==2)|(reg==3)|(reg==7))
        {
            int n=2;
            if(reg==7)n=8;
            if(FpChk(n,1)!=0)return;
            v=FpSt(0);
            if(FpBlocked()!=0)return;
            FpStInt(0,n,v);
            if(FpBlocked()!=0)return;
            if(reg!=2)FpPop();
            fpClk=90;
        }
        else if(reg==4)
        {
            if(FpChk(10,0)!=0)return;
            FpPush(FpLdBcd(0));
            fpClk=300;
        }
        else if(reg==5)
        {
            if(FpChk(8,0)!=0)return;
            FpPush(FpLdInt(0,8));
            fpClk=60;
        }
        else if(reg==6)
        {
            if(FpChk(10,1)!=0)return;
            v=FpSt(0);
            if(FpBlocked()!=0)return;
            FpStBcd(0,v);
            if(FpBlocked()!=0)return;
            FpPop();
            fpClk=530;
        }
    }
}

// D9h E0h-FFh: one operand ST(0) (or ST(0) and ST(1)), constants
void FpD9(int m)
{
    double a=0.0;
    double b=0.0;
    double r=0.0;
    fpClk=20;
    if(m==0xE0)
    {
        a=FpSt(0);
        if(FpBlocked()==0)FpSet(0,-a);
    }
    else if(m==0xE1)
    {
        a=FpSt(0);
        if(a<0.0)a=-a;
        if(a==0.0)a=fpZero;
        if(FpBlocked()==0)FpSet(0,a);
    }
    else if(m==0xE4)
    {
        FpCom(FpSt(0),fpZero);
        fpClk=42;
    }
    else if(m==0xE5)
    {
        // FXAM: C3 C2 C0 the class, C1 the sign
        int p=ftop;
        fsw=fsw&~0x4700;
        if(fempty[p]!=0)fsw=fsw|0x4100;
        else
        {
            FpDec(fr[p]);
            if(fdC==0)fsw=fsw|0x4000;
            else if(fdC==1)fsw=fsw|0x0400;
            else if(fdC==2)fsw=fsw|0x0500;
            else fsw=fsw|0x0100;
            if(fdS!=0)fsw=fsw|0x0200;
        }
        fpClk=17;
    }
    else if((m>=0xE8)&(m<=0xEE))
    {
        if(m==0xE8)r=1.0;
        else if(m==0xE9)r=fpL2T;
        else if(m==0xEA)r=fpL2E;
        else if(m==0xEB)r=fpPi;
        else if(m==0xEC)r=fpLG2;
        else if(m==0xED)r=fpLN2;
        else r=fpZero;
        FpPush(r);
    }
    else if(m==0xF0)
    {
        // F2XM1
        a=FpSt(0);
        if(FpBlocked()==0)
        {
            if(FpIsNan(a)==0)a=FpPrec(FpExpm1(a*fpLN2));
            FpSet(0,a);
        }
        fpClk=500;
    }
    else if((m==0xF1)|(m==0xF9))
    {
        // FYL2X, FYL2XP1
        a=FpSt(0);
        b=FpSt(1);
        fpClk=950;
        if(FpBlocked()!=0)return;
        double x=a;
        if(m==0xF9)x=a+1.0;
        if(FpIsNan(a)!=0)r=a;
        else if(FpIsNan(b)!=0)r=b;
        else if(x<0.0)
        {
            fx=fx|FIE;
            r=fpNan;
        }
        else if(x==0.0)
        {
            fx=fx|FZE;
            r=-fpInf*b;
            if(b==0.0)
            {
                fx=fx|FIE;
                r=fpNan;
            }
        }
        else if(x==fpInf)r=fpInf*b;
        else
        {
            double l=0.0;
            if(m==0xF9)l=FpLog2p1(a); else l=FpLog2(a);
            r=FpPrec(b*l);
            if(FpIsNan(r)!=0)
            {
                fx=fx|FIE;
                r=fpNan;
            }
        }
        if(FpBlocked()!=0)return;
        FpPop();
        FpSet(0,r);
    }
    else if(m==0xF2)
    {
        // FPTAN: ST(0) = tan, then 1.0 pushed
        a=FpSt(0);
        fpClk=450;
        if(FpBlocked()!=0)return;
        if(FpIsNan(a)==0)a=FpPrec(tan(a));
        FpSet(0,a);
        FpPush(1.0);
    }
    else if(m==0xF3)
    {
        // FPATAN: ST(1) = atan(ST(1)/ST(0)), popped
        a=FpSt(0);
        b=FpSt(1);
        fpClk=650;
        if(FpBlocked()!=0)return;
        if(FpIsNan(a)!=0)r=a;
        else if(FpIsNan(b)!=0)r=b;
        else r=FpPrec(atan2(b,a));
        FpPop();
        FpSet(0,r);
    }
    else if(m==0xF4)
    {
        // FXTRACT: ST(0) = the exponent, then the significand pushed
        a=FpSt(0);
        fpClk=50;
        if(FpBlocked()!=0)return;
        FpDec(a);
        if(fdC==3)
        {
            r=a;
            b=a;
        }
        else if(fdC==2)
        {
            r=fpInf;
            b=a;
        }
        else if(fdC==0)
        {
            fx=fx|FZE;
            if(FpBlocked()!=0)return;
            r=-fpInf;
            b=a;
        }
        else
        {
            r=(double)fdE;
            b=fdM;
            if(fdS!=0)b=-b;
        }
        FpSet(0,r);
        FpPush(b);
    }
    else if(m==0xF6)ftop=(ftop-1)&7;
    else if(m==0xF7)ftop=(ftop+1)&7;
    else if(m==0xF8)
    {
        FpPrem(0);
        fpClk=125;
    }
#ifdef CPU386
    else if(m==0xF5)
    {
        // the 387's FPREM1
        FpPrem(1);
        fpClk=125;
    }
    else if((m==0xFB)|(m==0xFE)|(m==0xFF))
    {
        // the 387's FSINCOS, FSIN, FCOS: past 2^63 C2, nothing done
        a=FpSt(0);
        fpClk=250;
        if(FpBlocked()!=0)return;
        fsw=fsw&~0x0400;
        double aa=a;
        if(a<0.0)aa=-a;
        if(FpIsNan(a)!=0)
        {
            if(m==0xFB)FpPush(a);
            return;
        }
        if(FpIsNan(a-a)!=0)
        {
            fx=fx|FIE;
            if(FpBlocked()!=0)return;
            FpSet(0,fpNan);
            if(m==0xFB)FpPush(fpNan);
            return;
        }
        if(aa>=9.2233720368547758e18)
        {
            fsw=fsw|0x0400;
            return;
        }
        if(m==0xFE)FpSet(0,FpPrec(sin(a)));
        else if(m==0xFF)FpSet(0,FpPrec(cos(a)));
        else
        {
            FpSet(0,FpPrec(sin(a)));
            FpPush(FpPrec(cos(a)));
        }
    }
#endif
    else if(m==0xFA)
    {
        a=FpSt(0);
        fpClk=183;
        if(FpBlocked()!=0)return;
        if(FpIsNan(a)==0)
        {
            if(a<0.0)
            {
                fx=fx|FIE;
                a=fpNan;
            }
            else a=FpPrec(sqrt(a));
        }
        if(FpBlocked()==0)FpSet(0,a);
    }
    else if(m==0xFC)
    {
        a=FpSt(0);
        fpClk=45;
        if(FpBlocked()!=0)return;
        if(FpIsNan(a)==0)a=FpRint(a);
        FpSet(0,a);
    }
    else if(m==0xFD)
    {
        // FSCALE: ST(0) * 2^chop(ST(1))
        a=FpSt(0);
        b=FpSt(1);
        fpClk=35;
        if(FpBlocked()!=0)return;
        if(FpIsNan(a)!=0)r=a;
        else if(FpIsNan(b)!=0)r=b;
        else
        {
            int rc=fcw;
            fcw=fcw|0xC00;
            int f0=fx;
            double n=FpRint(b);
            fx=f0;
            fcw=rc;
            if(n>4400.0)n=4400.0;
            if(n<-4400.0)n=-4400.0;
            int k=(int)n;
            r=a;
            while(k>1000)
            {
                r=r*FpP2(1000);
                k=k-1000;
            }
            while(k<-1000)
            {
                r=r*FpP2(-1000);
                k=k+1000;
            }
            r=r*FpP2(k);
            if((FpIsNan(r-r)!=0)&(FpIsNan(a-a)==0))fx=fx|FOE|FPE;
        }
        FpSet(0,r);
    }
}

void FpRegOp(int o, int m)
{
    int reg=(m>>3)&7;
    int i=m&7;
    double a=0.0;
    double b=0.0;
    if(o==0xD8)
    {
        FpArithSt0(reg,FpSt(i));
        return;
    }
    if((o==0xDC)|(o==0xDE))
    {
        if((reg==2)|(reg==3))
        {
            // FCOM, FCOMP aliases; DE D9h FCOMPP
            FpCom(FpSt(0),FpSt(i));
            fpClk=45;
            if(FpBlocked()!=0)return;
            if((o==0xDE)&(reg==3))
            {
                if(i!=1)return;
                FpPop();
                FpPop();
            }
            else if((reg==3)|(o==0xDE))FpPop();
            return;
        }
        // ST(i) op ST(0): the subtractions and divisions turned round
        int k=reg;
        if(reg>=4)k=reg^1;
        a=FpSt(i);
        b=FpSt(0);
        double r=FpArith(k,a,b);
        fpClk=85;
        if(k==1)fpClk=130;
        if(k>=6)fpClk=200;
        if(FpBlocked()!=0)return;
        FpSet(i,r);
        if(o==0xDE)FpPop();
        return;
    }
    if(o==0xD9)
    {
        if(reg==0)
        {
            a=FpSt(i);
            if(FpBlocked()==0)FpPush(a);
            fpClk=20;
        }
        else if(reg==1)
        {
            a=FpSt(0);
            b=FpSt(i);
            if(FpBlocked()!=0)return;
            FpSet(0,b);
            FpSet(i,a);
            fpClk=12;
        }
        else if(reg==3)
        {
            a=FpSt(0);
            if(FpBlocked()!=0)return;
            FpSet(i,a);
            FpPop();
        }
        else if(reg>=4)FpD9(m);
        return;
    }
    if(o==0xDB)
    {
        if(m==0xE2)fsw=fsw&~0x80FF;
        else if(m==0xE3)FpuReset();
        return;
    }
#ifdef CPU386
    if((o==0xDA)&(m==0xE9))
    {
        // the 387's FUCOMPP: a quiet NaN is no invalid operation
        FpUcom(FpSt(0),FpSt(1));
        fpClk=45;
        if(FpBlocked()!=0)return;
        FpPop();
        FpPop();
        return;
    }
    if((o==0xDD)&((reg==4)|(reg==5)))
    {
        // FUCOM, FUCOMP
        FpUcom(FpSt(0),FpSt(i));
        fpClk=45;
        if(FpBlocked()!=0)return;
        if(reg==5)FpPop();
        return;
    }
#endif
    if(o==0xDD)
    {
        if(reg==0)fempty[(ftop+i)&7]=1;
        else if(reg==1)
        {
            a=FpSt(0);
            b=FpSt(i);
            if(FpBlocked()!=0)return;
            FpSet(0,b);
            FpSet(i,a);
        }
        else if((reg==2)|(reg==3))
        {
            a=FpSt(0);
            if(FpBlocked()!=0)return;
            FpSet(i,a);
            if(reg==3)FpPop();
        }
        fpClk=18;
        return;
    }
    if(o==0xDF)
    {
        if(m==0xE0)rg[0]=(rg[0]&-65536)|FpSw();
        else if(reg==0)
        {
            fempty[(ftop+i)&7]=1;
            FpPop();
        }
        else if(reg==1)
        {
            a=FpSt(0);
            b=FpSt(i);
            if(FpBlocked()!=0)return;
            FpSet(0,b);
            FpSet(i,a);
        }
        else if((reg==2)|(reg==3))
        {
            a=FpSt(0);
            if(FpBlocked()!=0)return;
            FpSet(i,a);
            FpPop();
        }
    }
}

// the CPU's ESC: o the opcode, m the ModR/M byte (eaSeg, eaOff decoded)
void FpuEsc(int o, int m)
{
    if(fpuOn==0)return;
    int reg=(m>>3)&7;
    fx=0;
    fpClk=0;
    // the control instructions keep the last instruction's pointers
    int ctl=0;
    if(m<192)
    {
        if((o==0xD9)&(reg>=4))ctl=1;
        if((o==0xDD)&(reg>=4))ctl=1;
    }
    else
    {
        if((o==0xDB)&(m>=0xE0))ctl=1;
        if((o==0xDF)&(m==0xE0))ctl=1;
    }
    if(ctl==0)
    {
        fipOff=cpuIP;
        fipSel=sr[1];
        fopc=((o&7)<<8)|m;
        if(m<192)
        {
            fdpOff=eaOff;
            fdpSel=sr[eaSeg];
        }
    }
    if(m<192)FpMemOp(o,reg); else FpRegOp(o,m);
    fsw=fsw|(fx&0x3F);
    // an unmasked exception: ES (and B), and the interrupt
    if((fsw&(~fcw)&0x3F)!=0)
    {
        if((fsw&0x80)==0)
        {
            fsw=fsw|0x8080;
            FpuIrq();
        }
    }
    cT+=(fpClk*fpuMul)/2;
}
