// pcopl.h - the Sound Blaster's FM chip, a Yamaha OPL3 (YMF262), which is
// also an OPL2 (YM3812, the AdLib's) until a program sets its NEW bit.
//
// 36 operators in 18 two-operator channels (or 6 four-operator ones and 6
// two-operator ones), the eight waveforms, feedback, the envelopes (attack,
// decay, sustain, release, key scaling of rate and level, the total
// level), tremolo and vibrato, the rhythm mode's five drums, stereo, and the
// two timers with the status register (programs find the chip by them).
//
// The waveforms are made as the chip makes them: a quarter of a sine as a
// table of logarithms, the attenuation added to the logarithm, and a table
// of powers of 2 back to a 13 bit sample; the rhythm mode's hi-hat, snare
// and cymbal take bits of two operators' phases and a noise generator, as
// the chip's do. The envelopes' times are the data sheet's. The chip's
// 49716 Hz is made at 48 kHz (each step scaled).
//
// A register write is kept with its time; the sound of a frame is made at
// its end, each write taking effect at its own sample.

#define OPL_RATE 48000

int logsinT[256];
int expT[256];
int multT[16]={1,2,4,6,8,10,12,14,16,18,20,20,24,24,30,30};   // the multiple x2
int kslT[16]={0,32,40,45,48,51,53,55,56,58,59,60,61,62,63,64};
int kslShT[4]={8,1,2,0};

// the operators (slots): 0..17 the first register bank, 18..35 the second
int oMult[36];
int oKsr[36];
int oEgt[36];               // sustain held while the key is on
int oVib[36];
int oAm[36];
int oTl[36];                // total level x4 (0.1875 dB units)
int oKsl[36];
int oAr[36];
int oDr[36];
int oSl[36];                // the sustain level, in the same units
int oRr[36];
int oWave[36];
int oWb[36];                // where its waveform starts in waveT
int oPhase[36];             // 20 bits: 10 of the sine's 1024 steps, 10 below
int oInc[36];               // the phase's step a sample
float oEnv[36];             // the attenuation, 0 (loudest) .. 511
int oState[36];             // 0 off, 1 attack, 2 decay, 3 sustain, 4 release
float oAk[36];              // attack: the part of the attenuation gone a sample (>=1 at once)
float oDi[36];              // decay: added a sample
float oRi[36];              // release
int oKslA[36];              // the key scaling's attenuation
int oOut[36];               // the last two outputs (the feedback's)
int oPrev[36];
int oKey[36];               // the key on: 1 by the channel, 2 by the rhythm

int oCh[36];                // the operator's channel, and which of its two
int oOp[36];

int cFnum[18];
int cBlock[18];
int cFb[18];
int cCnt[18];
int cLeft[18];
int cRight[18];
int cKon[18];
int cSlot1[18];
int cSlot2[18];

int oplNew=0;               // OPL3 mode (105h bit 0)
int opl4op=0;               // 104h: the four-operator pairs
int oplWse=0;               // 01h bit 5: the OPL2's waveform select
int oplNts=0;               // 08h bit 6: the key split
int oplDam=0;               // BDh: deep tremolo, deep vibrato, rhythm mode
int oplDvb=0;
int oplRhy=0;
int oplRhyKeys=0;           // BDh bits 0-4: BD SD TT CY HH
int oplNoise=1;
int vibPos=0;
int vibCnt=0;
int tremPos=0;
int tremCnt=0;
int tremVal=0;

// the timers
int oplTv[2];               // 02h, 03h: their counts
int oplTrun[2];
int oplTmask[2];
float oplTnext[2];          // the next overflow (time in CPU_HZ ticks from the start)
int oplFlags=0;             // status bits 6 (timer 1) and 5 (timer 2)
int oplIdx[2];              // the register chosen in each bank

// the writes of the frame: time, register (bank in bit 8), value
#define OPLQ_MAX 8192
int oqT[OPLQ_MAX];
int oqR[OPLQ_MAX];
int oqV[OPLQ_MAX];
int oqN=0;

// log2(x) for 0 < x <= 1 (Scinc has no log): the exponent by halving,
// then ln by the atanh series
float OplLog2(float x)
{
    int e=0;
    while(x<0.5)
    {
        x=x*2;
        e--;
    }
    float y=(x-1)/(x+1);
    float y2=y*y;
    float sum=0;
    float p=y;
    for(int k=1;k<40;k=k+2)
    {
        sum=sum+p/k;
        p=p*y2;
    }
    return e+2*sum/0.69314718055994530942;
}

void OplWaveTables();

void OplTables()
{
    for(int i=0;i<256;i++)
    {
        float s=sin((i+0.5)*3.14159265358979/512.0);
        float l=-OplLog2(s)*256.0;
        logsinT[i]=l+0.5;
        float e=pow(2.0,(255-i)/256.0)*1024.0;
        expT[i]=e+0.5;
    }
    for(int s=0;s<36;s++)
    {
        int b=s/18;
        int l=s%18;
        int g=l/6;
        int k=l%6;
        oCh[s]=b*9+g*3+(k%3);
        oOp[s]=k/3;
    }
    for(int c=0;c<18;c++)
    {
        int b=c/9;
        int l=c%9;
        int s1=b*18+(l/3)*6+(l%3);
        cSlot1[c]=s1;
        cSlot2[c]=s1+3;
    }
    OplWaveTables();
}

// the channel whose frequency an operator's channel takes (a four-operator
// pair's second channel takes the first's)
int OplFreqCh(int c)
{
    if(oplNew==0)return c;
    int l=c%9;
    int b=c/9;
    if(l>=3&&l<6)
    {
        if(((opl4op>>(b*3+l-3))&1)!=0)return c-3;
    }
    return c;
}

// the times in seconds of the data sheet, at rate r (0..63)
float OplDecayStep(int r)
{
    if(r<4)return 0;
    if(r>60)r=60;
    float t=39.28*pow(2.0,1-(r>>2))*4.0/(4+(r&3));
    return 512.0/(t*OPL_RATE);
}

float OplAttackK(int r)
{
    if(r<4)return 0;
    if(r>=60)return 2;
    float t=2.826*pow(2.0,1-(r>>2))*4.0/(4+(r&3));
    float k=6.24/(t*OPL_RATE);
    if(k>=1)k=1;
    return k;
}

int OplWaveOf(int s);

// an operator's step, rates and key scaling, from its channel's frequency;
// its waveform
void OplSlotFreq(int s)
{
    oWb[s]=OplWaveOf(s)*1024;
    int c=OplFreqCh(oCh[s]);
    int fn=cFnum[c];
    int bl=cBlock[c];
    if(oVib[s]!=0)
    {
        int range=(fn>>7)&7;
        if((vibPos&3)==0)range=0;
        else if((vibPos&1)!=0)range=range>>1;
        if(oplDvb==0)range=range>>1;
        if((vibPos&4)!=0)range=-range;
        fn=fn+range;
    }
    float inc=(fn<<bl)*multT[oMult[s]]*(49716.0/(2.0*OPL_RATE));
    oInc[s]=inc;
    int fnc=cFnum[c];
    int ksv=(bl<<1)|((fnc>>(9-oplNts))&1);
    if(oKsr[s]==0)ksv=ksv>>2;
    int ra=0;
    if(oAr[s]!=0)ra=oAr[s]*4+ksv;
    if(ra>63)ra=63;
    int rd=0;
    if(oDr[s]!=0)rd=oDr[s]*4+ksv;
    if(rd>63)rd=63;
    int rr=0;
    if(oRr[s]!=0)rr=oRr[s]*4+ksv;
    if(rr>63)rr=63;
    oAk[s]=OplAttackK(ra);
    oDi[s]=OplDecayStep(rd);
    oRi[s]=OplDecayStep(rr);
    int ksl=(kslT[fnc>>6]<<2)-((8-bl)<<5);
    if(ksl<0)ksl=0;
    oKslA[s]=ksl>>kslShT[oKsl[s]];
}

void OplChanFreq(int c)
{
    OplSlotFreq(cSlot1[c]);
    OplSlotFreq(cSlot2[c]);
    // a pair's first channel changes the second's operators too
    int l=c%9;
    if(oplNew!=0&&l<3)
    {
        int b=c/9;
        if(((opl4op>>(b*3+l))&1)!=0)
        {
            OplSlotFreq(cSlot1[c+3]);
            OplSlotFreq(cSlot2[c+3]);
        }
    }
}

void OplKey(int s, int on, int by)
{
    int was=oKey[s];
    if(on!=0)oKey[s]=was|by; else oKey[s]=was&~by;
    if(was==0&&oKey[s]!=0)
    {
        oPhase[s]=0;
        oState[s]=1;
        if(oAk[s]>=2)
        {
            oEnv[s]=0;
            oState[s]=2;
        }
    }
    else if(was!=0&&oKey[s]==0)
    {
        if(oState[s]!=0)oState[s]=4;
    }
}

void OplChanKey(int c, int on)
{
    OplKey(cSlot1[c],on,1);
    OplKey(cSlot2[c],on,1);
    int l=c%9;
    if(oplNew!=0&&l<3)
    {
        int b=c/9;
        if(((opl4op>>(b*3+l))&1)!=0)
        {
            OplKey(cSlot1[c+3],on,1);
            OplKey(cSlot2[c+3],on,1);
        }
    }
}

void OplRhythmKeys(int v)
{
    int on=0;
    if(oplRhy!=0)on=v;
    OplKey(cSlot1[6],on&16,2);      // bass drum: both operators
    OplKey(cSlot2[6],on&16,2);
    OplKey(cSlot1[7],on&1,2);       // hi-hat
    OplKey(cSlot2[7],on&8,2);       // snare
    OplKey(cSlot1[8],on&4,2);       // tom-tom
    OplKey(cSlot2[8],on&2,2);       // cymbal
}

void OplReset()
{
    for(int s=0;s<36;s++)
    {
        oMult[s]=0;
        oKsr[s]=0;
        oEgt[s]=0;
        oVib[s]=0;
        oAm[s]=0;
        oTl[s]=0;
        oKsl[s]=0;
        oAr[s]=0;
        oDr[s]=0;
        oSl[s]=0;
        oRr[s]=0;
        oWave[s]=0;
        oWb[s]=0;
        oPhase[s]=0;
        oInc[s]=0;
        oEnv[s]=511;
        oState[s]=0;
        oAk[s]=0;
        oDi[s]=0;
        oRi[s]=0;
        oKslA[s]=0;
        oOut[s]=0;
        oPrev[s]=0;
        oKey[s]=0;
    }
    for(int c=0;c<18;c++)
    {
        cFnum[c]=0;
        cBlock[c]=0;
        cFb[c]=0;
        cCnt[c]=0;
        cLeft[c]=1;
        cRight[c]=1;
        cKon[c]=0;
    }
    oplNew=0;
    opl4op=0;
    oplWse=0;
    oplNts=0;
    oplDam=0;
    oplDvb=0;
    oplRhy=0;
    oplRhyKeys=0;
    oplNoise=1;
    vibPos=0;
    vibCnt=0;
    tremPos=0;
    tremCnt=0;
    tremVal=0;
    for(int i=0;i<2;i++)
    {
        oplTv[i]=0;
        oplTrun[i]=0;
        oplTmask[i]=0;
        oplTnext[i]=0;
        oplIdx[i]=0;
    }
    oplFlags=0;
    oqN=0;
}

// ---------------------------------------------------------------- the timers

float OplNow()
{
    return frameNo*(FRAME_T*1.0)+cT;
}

float OplTimerPeriod(int i)
{
    // 80 us (timer 1) or 320 us (timer 2) a count
    float us=80.0;
    if(i==1)us=320.0;
    return (256-oplTv[i])*us*CPU_HZ/1000000.0;
}

void OplTimers()
{
    float now=OplNow();
    for(int i=0;i<2;i++)
    {
        if(oplTrun[i]!=0&&now>=oplTnext[i])
        {
            if(oplTmask[i]==0)oplFlags=oplFlags|(0x40>>i);
            float p=OplTimerPeriod(i);
            int k=(now-oplTnext[i])/p;
            oplTnext[i]=oplTnext[i]+(k+1)*p;
        }
    }
}

int OplStatus()
{
    OplTimers();
    int v=oplFlags;
    if(v!=0)v=v|0x80;
    return v;
}

void OplTimerCtl(int v)
{
    OplTimers();
    if((v&0x80)!=0)
    {
        oplFlags=0;
        return;
    }
    oplTmask[0]=(v>>6)&1;
    oplTmask[1]=(v>>5)&1;
    float now=OplNow();
    for(int i=0;i<2;i++)
    {
        int st=(v>>i)&1;
        if(st!=0&&oplTrun[i]==0)oplTnext[i]=now+OplTimerPeriod(i);
        oplTrun[i]=st;
    }
}

// ---------------------------------------------------------------- registers

// a write takes effect now (in the frame's sound, at its sample)
void OplApply(int r, int v)
{
    int b=r>>8;
    int reg=r&255;
    if((reg>=0x20&&reg<0xA0)||reg>=0xE0)
    {
        int off=reg&0x1F;
        if((off&7)>=6||off>0x15)return;
        int s=b*18+(off>>3)*6+(off&7);
        int top=reg&0xE0;
        if(top==0x20)
        {
            oAm[s]=(v>>7)&1;
            oVib[s]=(v>>6)&1;
            oEgt[s]=(v>>5)&1;
            oKsr[s]=(v>>4)&1;
            oMult[s]=v&15;
        }
        else if(top==0x40)
        {
            oKsl[s]=(v>>6)&3;
            oTl[s]=(v&63)*4;
        }
        else if(top==0x60)
        {
            oAr[s]=(v>>4)&15;
            oDr[s]=v&15;
        }
        else if(top==0x80)
        {
            int sl=(v>>4)&15;
            if(sl==15)sl=31;
            oSl[s]=sl*16;
            oRr[s]=v&15;
        }
        else
        {
            oWave[s]=v&7;
        }
        OplSlotFreq(s);
        return;
    }
    if(reg>=0xA0&&reg<0xD0&&(reg&15)<9)
    {
        int l=reg&15;
        if(l>8)return;
        int c=b*9+l;
        int top=reg&0xF0;
        if(top==0xA0)
        {
            cFnum[c]=(cFnum[c]&0x300)|v;
            OplChanFreq(c);
        }
        else if(top==0xB0)
        {
            cFnum[c]=(cFnum[c]&0xFF)|((v&3)<<8);
            cBlock[c]=(v>>2)&7;
            OplChanFreq(c);
            int k=(v>>5)&1;
            if(k!=cKon[c])
            {
                cKon[c]=k;
                // a pair's second channel has no key of its own
                if(OplFreqCh(c)==c)OplChanKey(c,k);
            }
        }
        else if(top==0xC0)
        {
            cFb[c]=(v>>1)&7;
            cCnt[c]=v&1;
            cLeft[c]=(v>>4)&1;
            cRight[c]=(v>>5)&1;
        }
        return;
    }
    if(b==0)
    {
        if(reg==0x01)
        {
            oplWse=(v>>5)&1;
            for(int s=0;s<36;s++)OplSlotFreq(s);
        }
        else if(reg==0x02)oplTv[0]=v;
        else if(reg==0x03)oplTv[1]=v;
        else if(reg==0x04)OplTimerCtl(v);
        else if(reg==0x08)oplNts=(v>>6)&1;
        else if(reg==0xBD)
        {
            oplDam=(v>>7)&1;
            oplDvb=(v>>6)&1;
            oplRhy=(v>>5)&1;
            oplRhyKeys=v&31;
            OplRhythmKeys(v&31);
        }
        return;
    }
    if(reg==0x04)
    {
        opl4op=v&63;
        for(int c=0;c<18;c++)OplChanFreq(c);
    }
    else if(reg==0x05)
    {
        oplNew=v&1;
        for(int c=0;c<18;c++)OplChanFreq(c);
    }
}

// a write from the CPU: the timers' registers at once, the sound's at its
// time in the frame
void OplWrite(int r, int v)
{
    if(r==0x02||r==0x03||r==0x04)
    {
        OplApply(r,v);
        return;
    }
    if(oqN>=OPLQ_MAX)return;
    oqT[oqN]=cT;
    oqR[oqN]=r;
    oqV[oqN]=v;
    oqN++;
}

// ---------------------------------------------------------------- the sound

// The eight waveforms as tables of 1024 steps: the logarithm of the
// sample's size (0x1FFF: silent), and bit 15 for a negative one. Made from
// the quarter sine as the chip makes them.
int waveT[8192];

int OplWaveLog(int w, int p)
{
    int neg=0;
    int l=0x1FFF;
    if(w==0)
    {
        if((p&512)!=0)neg=1;
        if((p&256)!=0)l=logsinT[(p&255)^255]; else l=logsinT[p&255];
    }
    else if(w==1)
    {
        if((p&512)==0)
        {
            if((p&256)!=0)l=logsinT[(p&255)^255]; else l=logsinT[p&255];
        }
    }
    else if(w==2)
    {
        if((p&256)!=0)l=logsinT[(p&255)^255]; else l=logsinT[p&255];
    }
    else if(w==3)
    {
        if((p&256)==0)l=logsinT[p&255];
    }
    else if(w==4)
    {
        if((p&0x300)==0x100)neg=1;
        if((p&512)==0)
        {
            if((p&128)!=0)l=logsinT[((p^255)<<1)&255]; else l=logsinT[(p<<1)&255];
        }
    }
    else if(w==5)
    {
        if((p&512)==0)
        {
            if((p&128)!=0)l=logsinT[((p^255)<<1)&255]; else l=logsinT[(p<<1)&255];
        }
    }
    else if(w==6)
    {
        if((p&512)!=0)neg=1;
        l=0;
    }
    else
    {
        int q=p;
        if((p&512)!=0)
        {
            neg=1;
            q=(p&511)^511;
        }
        l=q<<3;
    }
    if(l>0x1FFF)l=0x1FFF;
    return l|(neg<<15);
}

void OplWaveTables()
{
    for(int w=0;w<8;w++)
    {
        for(int p=0;p<1024;p++)waveT[w*1024+p]=OplWaveLog(w,p);
    }
}

// the waveform an operator plays (the OPL2's: only with WSE, the first 4)
int OplWaveOf(int s)
{
    int w=oWave[s];
    if(oplNew==0)
    {
        if(oplWse==0)return 0;
        return w&3;
    }
    return w;
}

// an operator's sample: its envelope a sample on, its phase with the
// modulation m (in the sine's steps)
int OplOp(int s, int m)
{
    int st=oState[s];
    float e=oEnv[s];
    if(st==2)
    {
        e=e+oDi[s];
        if(e>=oSl[s])
        {
            e=oSl[s];
            oState[s]=3;
        }
    }
    else if(st==3)
    {
        if(oEgt[s]==0)
        {
            e=e+oRi[s];
            if(e>=511)
            {
                e=511;
                oState[s]=0;
            }
        }
    }
    else if(st==4)
    {
        e=e+oRi[s];
        if(e>=511)
        {
            e=511;
            oState[s]=0;
        }
    }
    else if(st==1)
    {
        float k=oAk[s];
        e=e-e*k-k;
        if(e<=0)
        {
            e=0;
            oState[s]=2;
        }
    }
    oEnv[s]=e;
    int ph=oPhase[s];
    oPhase[s]=(ph+oInc[s])&0xFFFFF;
    oPrev[s]=oOut[s];
    if(st==0)
    {
        oOut[s]=0;
        return 0;
    }
    int a=e;
    a=a+oTl[s]+oKslA[s];
    if(oAm[s]!=0)a=a+tremVal;
    if(a>511)a=511;
    int v=waveT[oWb[s]+(((ph>>10)+m)&1023)];
    int l=(v&0x7FFF)+(a<<3);
    int o=0;
    if(l<0x1FFF)o=(expT[l&255]<<1)>>(l>>8);
    if(v>=32768)o=-o-1;
    oOut[s]=o;
    return o;
}

// the rhythm mode's hi-hat, snare and cymbal: an envelope with a phase of
// their own
int OplDrum(int s, int p)
{
    int keep=oPhase[s];
    int m=p-((keep>>10)&1023);
    return OplOp(s,m);
}

int oplL=0;                 // the sample made by OplSample
int oplR=0;

void OplOutCh(int c, int o)
{
    if(oplNew==0)
    {
        oplL=oplL+o;
        oplR=oplR+o;
        return;
    }
    if(cLeft[c]!=0)oplL=oplL+o;
    if(cRight[c]!=0)oplR=oplR+o;
}

// the rhythm mode's channels 6, 7, 8
void OplRhythm()
{
    // bass drum: channel 6, two operators (doubled)
    int s1=cSlot1[6];
    int s2=cSlot2[6];
    if(oState[s1]!=0||oState[s2]!=0)
    {
        int fb=0;
        if(cFb[6]!=0)fb=(oPrev[s1]+oOut[s1])>>(9-cFb[6]);
        int o=OplOp(s1,fb);
        if(cCnt[6]!=0)o=OplOp(s2,0); else o=OplOp(s2,o);
        OplOutCh(6,o*2);
    }
    // hi-hat (7's first), snare (7's second), tom (8's first), cymbal (8's second)
    int hh=cSlot1[7];
    int sd=cSlot2[7];
    int tt=cSlot1[8];
    int tc=cSlot2[8];
    int ph=oPhase[hh]>>10;
    int pt=oPhase[tc]>>10;
    int h2=(ph>>2)&1;
    int h3=(ph>>3)&1;
    int h7=(ph>>7)&1;
    int h8=(ph>>8)&1;
    int t3=(pt>>3)&1;
    int t5=(pt>>5)&1;
    int rx=(h2^h7)|(h3^t5)|(t3^t5);
    int nb=oplNoise&1;
    int p=rx<<9;
    if((rx^nb)!=0)p=p|0xD0; else p=p|0x34;
    int o7=OplDrum(hh,p);
    o7=o7+OplDrum(sd,(h8<<9)|((h8^nb)<<8));
    int o8=OplOp(tt,0);
    o8=o8+OplDrum(tc,(rx<<9)|0x80);
    OplOutCh(7,o7*2);
    OplOutCh(8,o8*2);
}

// the channels to make: those with an operator sounding (made again every
// 256 samples and after writes)
int chList[18];
int chN=0;
int chQuad[18];             // 1: a four-operator pair's first channel

void OplList()
{
    chN=0;
    for(int c=0;c<18;c++)
    {
        if(oplRhy!=0&&c>=6&&c<9)
        {
            if(c==6)
            {
                chList[chN]=6;
                chQuad[chN]=2;
                chN++;
            }
            continue;
        }
        int l=c%9;
        int quad=0;
        if(oplNew!=0&&l<6)
        {
            int b=c/9;
            int bit=l;
            if(l>=3)bit=l-3;
            quad=(opl4op>>(b*3+bit))&1;
            if(quad!=0&&l>=3)continue;
        }
        int on=0;
        if(oState[cSlot1[c]]!=0||oState[cSlot2[c]]!=0)on=1;
        if(quad!=0)
        {
            if(oState[cSlot1[c+3]]!=0||oState[cSlot2[c+3]]!=0)on=1;
        }
        if(on!=0)
        {
            chList[chN]=c;
            chQuad[chN]=quad;
            chN++;
        }
    }
}

// one sample of every channel into oplL, oplR
void OplSample()
{
    oplL=0;
    oplR=0;
    // the noise (the rhythm mode's) and the LFOs
    int nbit=((oplNoise>>14)^oplNoise)&1;
    oplNoise=(oplNoise>>1)|(nbit<<22);
    tremCnt++;
    if(tremCnt>=62)
    {
        tremCnt=0;
        tremPos++;
        if(tremPos>=210)tremPos=0;
        int tp=tremPos;
        if(tp>=105)tp=210-tp;
        if(oplDam!=0)tremVal=tp>>2; else tremVal=tp>>4;
    }
    vibCnt++;
    if(vibCnt>=989)
    {
        vibCnt=0;
        vibPos=(vibPos+1)&7;
        for(int s=0;s<36;s++)
        {
            if(oVib[s]!=0)OplSlotFreq(s);
        }
    }
    for(int i=0;i<chN;i++)
    {
        int c=chList[i];
        int quad=chQuad[i];
        if(quad==2)
        {
            OplRhythm();
            continue;
        }
        int s1=cSlot1[c];
        int s2=cSlot2[c];
        int fb=0;
        if(cFb[c]!=0)fb=(oPrev[s1]+oOut[s1])>>(9-cFb[c]);
        int a1=OplOp(s1,fb);
        if(quad==0)
        {
            int o=0;
            if(cCnt[c]!=0)o=a1+OplOp(s2,0); else o=OplOp(s2,a1);
            OplOutCh(c,o);
            continue;
        }
        // four operators: c's two, then c+3's
        int s3=cSlot1[c+3];
        int s4=cSlot2[c+3];
        int alg=cCnt[c]|(cCnt[c+3]<<1);
        int o4=0;
        if(alg==0)
        {
            int a2=OplOp(s2,a1);
            int a3=OplOp(s3,a2);
            o4=OplOp(s4,a3);
        }
        else if(alg==1)
        {
            int b2=OplOp(s2,0);
            int b3=OplOp(s3,b2);
            o4=a1+OplOp(s4,b3);
        }
        else if(alg==2)
        {
            int c2=OplOp(s2,a1);
            int c3=OplOp(s3,0);
            o4=c2+OplOp(s4,c3);
        }
        else
        {
            int d2=OplOp(s2,0);
            int d3=OplOp(s3,d2);
            o4=a1+d3+OplOp(s4,0);
        }
        OplOutCh(c,o4);
    }
}

// any operator sounding (and the list of channels made again)
int OplActive()
{
    OplList();
    if(chN>0)return 1;
    return 0;
}
