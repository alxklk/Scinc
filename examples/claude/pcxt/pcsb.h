// pcsb.h - a Sound Blaster at 220h: a Sound Blaster Pro 2 (DSP 3.02, the
// CT1345 mixer, stereo by the mixer) or, on the AT, a Sound Blaster 16 (DSP
// 4.05, the CT1745 mixer, 16 bit sound on DMA channel 5). Both have the
// OPL3 (pcopl.h) at 220h-223h, 228h and 388h-38Bh. IRQ 5, DMA 1:
//   SET BLASTER=A220 I5 D1 T4        (Pro)
//   SET BLASTER=A220 I5 D1 H5 T6     (16)
//
// The DSP: reset, the version, the identification and test registers,
// direct output (10h), DMA output and input single cycle and auto-init (14h,
// 1Ch, 24h, 2Ch, 90h, 91h, 98h, 99h, the SB16's Bxh and Cxh), the time
// constant and the SB16's rates, the block size, silence (80h), pause and
// continue, the speaker, the interrupt commands, the copyright (SB16) and
// E2h's DMA identification. ADPCM transfers take their time and make no
// sound.
//
// A DMA transfer runs by time: each byte (or word) is taken at its moment
// of the sample rate, when the CPU reads the DMA controller or the DSP, at
// the block's end (the interrupt) and at the end of each frame. The frame's
// samples, with their times, are then mixed into the 48 kHz sound with the
// FM's.

int sbIrqN=5;
int sbDma8=1;
int sbDma16=5;

// the DSP's read buffer
int sbOutQ[64];
int sbOutH=0;
int sbOutT=0;
int sbLastRd=0xAA;
int sbResetting=0;
int sbCmd=-1;               // the command whose parameters come
int sbNeed=0;
int sbParam[4];
int sbPn=0;
int sbHigh=0;               // high speed mode: commands ignored until a reset
int sbSpeaker=0;
int sbTc=0;                 // the time constant
int sbRate=11025;           // the SB16's rate (41h, 42h)
int sbRateTc=1;             // the rate is the time constant's
int sbBlock=0x7FF;          // 48h: the block length - 1
int sbTest=0;
int sbE2v=0xAA;
int sbE2n=0;
int sbE2Pend=0;             // E2h's byte waits for its DMA channel
int sbIrq8=0;
int sbIrq16=0;
int sbLine=0;

// the transfer
int xOn=0;
int xPaused=0;
int xAuto=0;
int xExit=0;                // DAh, D9h: the auto-init ends with the block
int xIn=0;                  // input (recording)
int x16=0;                  // 16 bit samples
int xSt=0;                  // stereo
int xSigned=0;
int xKind=0;                // 0 samples, 1 silence (80h), 2 ADPCM
int xDma=1;
int xLeft=0;                // units left in the block (bytes, or words on a 16 bit channel)
int xLen=0;                 // the block's units (auto-init)
float xPer=0;               // the time of a unit (CPU_HZ ticks)
float xNext=0;              // when the next unit goes
int xIrq16=0;               // the block end interrupts as the 16 bit DMA's
int xChan=0;                // the next sample's channel (stereo)
float xHeldL=0;             // a stereo pair's left sample
int xLo=0;                  // a 16 bit sample's low byte (on an 8 bit channel)
int xHalf=0;
int sbAt=NEVER;             // the block's end (the event)

// the frame's samples: time and value
#define SBP_MAX 8192
float pT[SBP_MAX];
float pL[SBP_MAX];
float pR[SBP_MAX];
int pN=0;
float dacL=0;               // the DAC's value now
float dacR=0;
float lpL=0;                // the output filter
float lpR=0;
float hpL=0;                // DC removal
float hpR=0;

// the mixer
int mixIdx=0;
int mixR[256];
float gVoiceL=1;
float gVoiceR=1;
float gFmL=1;
float gFmR=1;

void SbOutByte(int v)
{
    int n=(sbOutT+1)&63;
    if(n==sbOutH)return;
    sbOutQ[sbOutT]=v;
    sbOutT=n;
}

// the IRQ line: an edge when it rises
void SbLine()
{
    int on=0;
    if(sbIrq8!=0||sbIrq16!=0)on=1;
    if(on!=0&&sbLine==0)PicIrq(sbIrqN);
    sbLine=on;
}

void SbIrq(int is16)
{
    if(is16!=0)sbIrq16=1; else sbIrq8=1;
    SbLine();
}

// ---------------------------------------------------------------- the mixer

float SbDb(float db)
{
    if(db<=-60)return 0;
    return pow(10.0,db/20.0);
}

// the gains from the registers (1 at the reset's levels)
void SbGains()
{
    float mL=0;
    float mR=0;
    if(sbType==2)
    {
        // 5 bits (in the top of each register), 2 dB a step
        mL=((mixR[0x30]>>3)-31)*2.0;
        mR=((mixR[0x31]>>3)-31)*2.0;
        float vl=((mixR[0x32]>>3)-31)*2.0;
        float vr=((mixR[0x33]>>3)-31)*2.0;
        float fl=((mixR[0x34]>>3)-31)*2.0;
        float fr=((mixR[0x35]>>3)-31)*2.0;
        // reset: 24 of 31 each, -14 dB twice
        gVoiceL=SbDb(mL+vl+28);
        gVoiceR=SbDb(mR+vr+28);
        gFmL=SbDb(mL+fl+28);
        gFmR=SbDb(mR+fr+28);
        return;
    }
    // the Pro: 4 bits a side (left high), about 3 dB a step
    mL=((mixR[0x22]>>4)-15)*3.0;
    mR=((mixR[0x22]&15)-15)*3.0;
    float vl=((mixR[0x04]>>4)-15)*3.0;
    float vr=((mixR[0x04]&15)-15)*3.0;
    float fl=((mixR[0x26]>>4)-15)*3.0;
    float fr=((mixR[0x26]&15)-15)*3.0;
    // reset: 9 of 15 (master and voice), 9 (FM)
    gVoiceL=SbDb(mL+vl+36);
    gVoiceR=SbDb(mR+vr+36);
    gFmL=SbDb(mL+fl+36);
    gFmR=SbDb(mR+fr+36);
}

void MixerReset()
{
    for(int i=0;i<256;i++)mixR[i]=0;
    mixR[0x04]=0x99;
    mixR[0x22]=0x99;
    mixR[0x26]=0x99;
    mixR[0x28]=0x11;
    mixR[0x2E]=0x11;
    mixR[0x0E]=0;
    if(sbType==2)
    {
        for(int i=0x30;i<0x36;i++)mixR[i]=0xC0;
        mixR[0x3C]=0x1F;
        mixR[0x3D]=0x15;
        mixR[0x3E]=0x0B;
        for(int i=0x44;i<0x48;i++)mixR[i]=0x80;
    }
    SbGains();
}

int MixerRead()
{
    int r=mixIdx;
    if(sbType==2)
    {
        if(r==0x80)
        {
            if(sbIrqN==9)return 1;
            if(sbIrqN==7)return 4;
            if(sbIrqN==10)return 8;
            return 2;
        }
        if(r==0x81)return (1<<sbDma8)|(1<<sbDma16);
        if(r==0x82)return sbIrq8|(sbIrq16<<1)|0x20;
        // the Pro's registers, from the 16's
        if(r==0x04)return (mixR[0x32]&0xF0)|(mixR[0x33]>>4);
        if(r==0x22)return (mixR[0x30]&0xF0)|(mixR[0x31]>>4);
        if(r==0x26)return (mixR[0x34]&0xF0)|(mixR[0x35]>>4);
    }
    return mixR[r];
}

void MixerWrite(int v)
{
    int r=mixIdx;
    if(r==0)
    {
        MixerReset();
        return;
    }
    mixR[r]=v;
    if(sbType==2)
    {
        // the Pro's registers set the 16's
        if(r==0x04)
        {
            mixR[0x32]=(v&0xF0)|8;
            mixR[0x33]=((v&15)<<4)|8;
        }
        else if(r==0x22)
        {
            mixR[0x30]=(v&0xF0)|8;
            mixR[0x31]=((v&15)<<4)|8;
        }
        else if(r==0x26)
        {
            mixR[0x34]=(v&0xF0)|8;
            mixR[0x35]=((v&15)<<4)|8;
        }
        else if(r==0x80)
        {
            if((v&1)!=0)sbIrqN=9;
            else if((v&4)!=0)sbIrqN=7;
            else if((v&8)!=0)sbIrqN=10;
            else if((v&2)!=0)sbIrqN=5;
        }
        else if(r==0x81)
        {
            if((v&1)!=0)sbDma8=0;
            else if((v&2)!=0)sbDma8=1;
            else if((v&8)!=0)sbDma8=3;
            if((v&0x20)!=0)sbDma16=5;
            else if((v&0x40)!=0)sbDma16=6;
            else if((v&0x80)!=0)sbDma16=7;
        }
    }
    SbGains();
}

// ---------------------------------------------------------------- transfers

void SbSchedule()
{
    sbAt=NEVER;
    if(xOn==0||xPaused!=0)return;
    float t=xNext+(xLeft-1)*xPer;
    if(t<cT)t=cT;
    if(t>NEVER-2)return;
    // (after the last unit's moment, not before it)
    int ti=t;
    sbAt=ti+1;
    Wake(sbAt);
}

void SbSample(float l, float r, float t)
{
    if(pN>=SBP_MAX)return;
    pT[pN]=t;
    pL[pN]=l;
    pR[pN]=r;
    pN++;
}

// a sample's value from its bytes
float SbValue(int v)
{
    if(x16!=0)
    {
        if(xSigned!=0)
        {
            if(v>=32768)v=v-65536;
            return v/32768.0;
        }
        return (v-32768)/32768.0;
    }
    if(xSigned!=0)
    {
        if(v>=128)v=v-256;
        return v/128.0;
    }
    return (v-128)/128.0;
}

// one unit from (or to) the DMA channel: -1 when it is masked
int SbUnit()
{
    int c=xDma;
#ifdef PCAT
    if(c>=4)
    {
        if(xIn!=0)
        {
            int w=0;
            if(xSigned==0)w=0x8000;
            return DmaWord(c,w,0);
        }
        return DmaWord(c,0,1);
    }
#endif
    if(xIn!=0)
    {
        int b=0x80;
        if(xSigned!=0)b=0;
        return DmaByte(c,b,0);
    }
    return DmaByte(c,0,1);
}

// a sample to the DAC (and the stereo pair's halves)
void SbPut(float v, float t)
{
    if(xSt==0)
    {
        SbSample(v,v,t);
        return;
    }
    if(xChan==0)
    {
        xHeldL=v;
        xChan=1;
        return;
    }
    xChan=0;
    SbSample(xHeldL,v,t);
}

// the block ended
void SbBlockEnd()
{
    SbIrq(xIrq16);
    if(xAuto!=0&&xExit==0)
    {
        xLeft=xLen;
        return;
    }
    xOn=0;
    if(xAuto!=0)xAuto=0;
    sbHigh=0;           // a high speed single cycle block (91h, 99h) leaves the mode
}

// the transfer up to time t
void SbRun(float t)
{
    int guard=0;
    while(xOn!=0&&xPaused==0&&xNext<=t&&guard<20000)
    {
        guard++;
        float at=xNext;
        xNext=xNext+xPer;
        if(xKind==0)
        {
            int v=SbUnit();
            if(v<0)continue;            // masked: the DSP waits
            if(xIn==0)
            {
                int c=xDma;
                if(x16!=0&&c<4)
                {
                    // 16 bit samples on an 8 bit channel: two bytes
                    if(xHalf==0)
                    {
                        xLo=v;
                        xHalf=1;
                    }
                    else
                    {
                        xHalf=0;
                        SbPut(SbValue(xLo|(v<<8)),at);
                    }
                }
                else SbPut(SbValue(v),at);
            }
        }
        else if(xKind==2)
        {
            if(SbUnit()<0)continue;
        }
        xLeft--;
        if(xLeft<=0)SbBlockEnd();
    }
}

// the transfer caught up with the CPU (the DMA controller or the DSP read)
void SbCatchUp()
{
    if(sbType==0||xOn==0)return;
    SbRun(cT);
    SbSchedule();
}

void SbEvent()
{
    sbAt=NEVER;
    SbRun(cT);
    SbSchedule();
}

// starts a transfer: units of the block, units a second
void SbStart(int units, float rate, int autoInit, int input, int bits16, int stereo, int sgn, int dma, int is16irq, int kind)
{
    if(rate<1000)rate=1000;
    xOn=1;
    xPaused=0;
    xAuto=autoInit;
    xExit=0;
    xIn=input;
    x16=bits16;
    xSt=stereo;
    xSigned=sgn;
    xKind=kind;
    xDma=dma;
    xLeft=units;
    xLen=units;
    xPer=CPU_HZ/rate;
    xNext=cT+xPer;
    xIrq16=is16irq;
    xChan=0;
    xHalf=0;
    SbSchedule();
}

// the time constant's rate: bytes a second (the Pro's stereo: both sides)
float SbTcRate()
{
    return 1000000.0/(256-sbTc);
}

// a transfer by an SB16 command (Bxh, Cxh): mode byte, length
void SbStart16(int cmd, int mode, int len)
{
    int bits16=0;
    if((cmd&0xF0)==0xB0)bits16=1;
    int input=(cmd>>3)&1;
    int autoInit=(cmd>>2)&1;
    int stereo=(mode>>5)&1;
    int sgn=(mode>>4)&1;
    int dma=sbDma8;
    if(bits16!=0)dma=sbDma16;
    float rate=sbRate;
    if(sbRateTc!=0)rate=SbTcRate();
    int ch=1;
    if(stereo!=0)ch=2;
    // units: bytes, or words on a 16 bit channel; a 16 bit sample on an 8
    // bit channel is two
    float ups=rate*ch;
    int units=len+1;
    if(bits16!=0&&dma<4)
    {
        ups=ups*2;
        units=units*2;
    }
    SbStart(units,ups,autoInit,input,bits16,stereo,sgn,dma,bits16,0);
}

// an 8 bit transfer of the older commands; the Pro's stereo by the mixer
void SbStart8(int len, int autoInit, int input)
{
    int st=0;
    if(sbType==1&&(mixR[0x0E]&2)!=0)st=1;
    SbStart(len+1,SbTcRate(),autoInit,input,0,st,0,sbDma8,0,0);
}

// ---------------------------------------------------------------- the DSP

void SbStop()
{
    xOn=0;
    sbAt=NEVER;
}

void DspReset()
{
    SbStop();
    sbOutH=0;
    sbOutT=0;
    sbCmd=-1;
    sbNeed=0;
    sbPn=0;
    sbHigh=0;
    sbSpeaker=0;
    if(sbType==2)sbSpeaker=1;
    sbTc=0xA5;              // 11 kHz
    sbRate=11025;
    sbRateTc=1;
    sbBlock=0x7FF;
    sbIrq8=0;
    sbIrq16=0;
    sbLine=0;
    xAuto=0;
    sbE2Pend=0;
    SbOutByte(0xAA);
}

int DspParams(int c)
{
    if(c==0x10||c==0x38||c==0x40||c==0xE0||c==0xE2||c==0xE4||c==0xF9)return 1;
    if(c==0x14||c==0x16||c==0x17||c==0x24||c==0x41||c==0x42||c==0x48)return 2;
    if(c>=0x74&&c<=0x77)return 2;
    if(c==0x80)return 2;
    if(sbType==2&&c>=0xB0&&c<0xD0)return 3;
    return 0;
}

int e2Incr[36]={0x01,-0x02,-0x04,0x08,-0x10,0x20,0x40,-0x80,-106,
                -0x01,0x02,-0x04,0x08,0x10,-0x20,0x40,-0x80,165,
                -0x01,0x02,0x04,-0x08,0x10,-0x20,-0x40,0x80,-151,
                0x01,-0x02,0x04,-0x08,-0x10,0x20,-0x40,0x80,90};

char* sbCopyright="COPYRIGHT (C) CREATIVE TECHNOLOGY LTD, 1992.";

void DspCommand()
{
    int c=sbCmd;
    int p0=sbParam[0];
    int p1=sbParam[1];
    int len=p0|(p1<<8);
    sbCmd=-1;
    if(c==0x10)
    {
        // direct output: the sample now
        float v=(p0-128)/128.0;
        SbSample(v,v,cT);
        return;
    }
    if(c==0x14)
    {
        SbStart8(len,0,0);
        return;
    }
    if(c==0x1C||c==0x90)
    {
        SbStart8(sbBlock,1,0);
        if(c==0x90)sbHigh=1;
        return;
    }
    if(c==0x91)
    {
        SbStart8(sbBlock,0,0);
        sbHigh=1;
        return;
    }
    if(c==0x24)
    {
        SbStart8(len,0,1);
        return;
    }
    if(c==0x2C||c==0x98)
    {
        SbStart8(sbBlock,1,1);
        if(c==0x98)sbHigh=1;
        return;
    }
    if(c==0x99)
    {
        SbStart8(sbBlock,0,1);
        sbHigh=1;
        return;
    }
    if(c==0x16||c==0x17||(c>=0x74&&c<=0x77))
    {
        // ADPCM: 4, 3 or 2 samples a byte
        float spb=2;
        if(c==0x16||c==0x17)spb=4;
        if(c==0x76||c==0x77)spb=3;
        SbStart(len+1,SbTcRate()/spb,0,0,0,0,0,sbDma8,0,2);
        return;
    }
    if(c==0x1F||c==0x7D||c==0x7F)
    {
        float spb2=2;
        if(c==0x1F)spb2=4;
        if(c==0x7F)spb2=3;
        SbStart(sbBlock+1,SbTcRate()/spb2,1,0,0,0,0,sbDma8,0,2);
        return;
    }
    if(c==0x20)
    {
        SbOutByte(0x80);
        return;
    }
    if(c==0x40)
    {
        sbTc=p0;
        sbRateTc=1;
        return;
    }
    if(c==0x41||c==0x42)
    {
        // the SB16's rate: high byte first
        sbRate=(p0<<8)|p1;
        if(sbRate<5000)sbRate=5000;
        if(sbRate>45000)sbRate=45000;
        sbRateTc=0;
        return;
    }
    if(c==0x48)
    {
        sbBlock=len;
        return;
    }
    if(c==0x80)
    {
        // silence: the interrupt after len+1 samples
        SbStart(len+1,SbTcRate(),0,0,0,0,0,sbDma8,0,1);
        return;
    }
    if(c>=0xB0&&c<0xD0)
    {
        SbStart16(c,p0,sbParam[1]|(sbParam[2]<<8));
        return;
    }
    if(c==0xD0||c==0xD5)
    {
        if(xOn!=0)
        {
            SbRun(cT);
            xPaused=1;
            sbAt=NEVER;
        }
        return;
    }
    if(c==0xD4||c==0xD6||c==0x45||c==0x47)
    {
        if(xOn!=0&&xPaused!=0)
        {
            xPaused=0;
            xNext=cT+xPer;
            SbSchedule();
        }
        return;
    }
    if(c==0xD1)
    {
        sbSpeaker=1;
        return;
    }
    if(c==0xD3)
    {
        if(sbType!=2)sbSpeaker=0;
        return;
    }
    if(c==0xD8)
    {
        if(sbSpeaker!=0)SbOutByte(0xFF); else SbOutByte(0);
        return;
    }
    if(c==0xD9||c==0xDA)
    {
        xExit=1;
        return;
    }
    if(c==0xE0)
    {
        SbOutByte((~p0)&255);
        return;
    }
    if(c==0xE1)
    {
        if(sbType==2)
        {
            SbOutByte(4);
            SbOutByte(5);
        }
        else
        {
            SbOutByte(3);
            SbOutByte(2);
        }
        return;
    }
    if(c==0xE2)
    {
        // a byte worked out from the parameter, by DMA
        int k=(sbE2n&3)*9;
        for(int i=0;i<8;i++)
        {
            if(((p0>>i)&1)!=0)sbE2v=sbE2v+e2Incr[k+i];
        }
        sbE2v=(sbE2v+e2Incr[k+8])&255;
        sbE2n++;
        sbE2Pend=1;
        if(DmaByte(sbDma8,sbE2v,0)>=0)sbE2Pend=0;
        return;
    }
    if(c==0xE3)
    {
        if(sbType==2)
        {
            for(int i=0;sbCopyright[i]!=0;i++)SbOutByte(sbCopyright[i]);
            SbOutByte(0);
        }
        return;
    }
    if(c==0xE4)
    {
        sbTest=p0;
        return;
    }
    if(c==0xE8)
    {
        SbOutByte(sbTest);
        return;
    }
    if(c==0xF2)
    {
        SbIrq(0);
        return;
    }
    if(c==0xF3)
    {
        if(sbType==2)SbIrq(1);
        return;
    }
    if(c==0xF8)
    {
        SbOutByte(0);
        return;
    }
}

void DspWrite(int v)
{
    if(sbHigh!=0)return;
    if(sbCmd<0)
    {
        sbCmd=v;
        sbNeed=DspParams(v);
        sbPn=0;
        if(sbNeed==0)DspCommand();
        return;
    }
    if(sbPn<4)sbParam[sbPn]=v;
    sbPn++;
    if(sbPn>=sbNeed)DspCommand();
}

// ---------------------------------------------------------------- ports

int SbIn(int port)
{
    if(port>=0x388)
    {
        if(port==0x388||port==0x38A)return OplStatus();
        return 255;
    }
    int r=port-0x220;
    if(r==0||r==2||r==8)return OplStatus();
    if(r==4)return mixIdx;
    if(r==5)return MixerRead();
    if(r==0xA)
    {
        SbCatchUp();
        if(sbOutH!=sbOutT)
        {
            sbLastRd=sbOutQ[sbOutH];
            sbOutH=(sbOutH+1)&63;
        }
        return sbLastRd;
    }
    if(r==0xC)
    {
        SbCatchUp();
        return 0x7F;
    }
    if(r==0xE)
    {
        SbCatchUp();
        sbIrq8=0;
        SbLine();
        if(sbOutH!=sbOutT)return 0xFF;
        return 0x7F;
    }
    if(r==0xF&&sbType==2)
    {
        sbIrq16=0;
        SbLine();
        return 0xFF;
    }
    return 255;
}

void SbOut(int port, int v)
{
    if(port>=0x388)
    {
        if(port==0x388)oplIdx[0]=v;
        else if(port==0x389)OplWrite(oplIdx[0],v);
        else if(port==0x38A)oplIdx[1]=v;
        else OplWrite(0x100|oplIdx[1],v);
        return;
    }
    int r=port-0x220;
    if(r==0||r==8)oplIdx[0]=v;
    else if(r==1||r==9)OplWrite(oplIdx[0],v);
    else if(r==2)oplIdx[1]=v;
    else if(r==3)OplWrite(0x100|oplIdx[1],v);
    else if(r==4)mixIdx=v;
    else if(r==5)MixerWrite(v);
    else if(r==6)
    {
        if((v&1)!=0)
        {
            sbResetting=1;
            SbStop();
            sbHigh=0;
        }
        else if(sbResetting!=0)
        {
            sbResetting=0;
            DspReset();
        }
    }
    else if(r==0xC)
    {
        SbCatchUp();
        DspWrite(v);
    }
}

// the DMA controller was read: the transfer caught up first; E2h's byte
// goes when its channel is unmasked
void SbDmaRead()
{
    if(sbType==0)return;
    SbCatchUp();
    if(sbE2Pend!=0)
    {
        if(DmaByte(sbDma8,sbE2v,0)>=0)sbE2Pend=0;
    }
}

void SbReset()
{
    sbIrqN=5;
    sbDma8=1;
    sbDma16=5;
    sbResetting=0;
    sbTest=0;
    sbE2v=0xAA;
    sbE2n=0;
    mixIdx=0;
    DspReset();
    sbOutH=0;
    sbOutT=0;
    sbLastRd=0;
    MixerReset();
    OplReset();
    pN=0;
    dacL=0;
    dacR=0;
    lpL=0;
    lpR=0;
    hpL=0;
    hpR=0;
}

// ---------------------------------------------------------------- the sound

// adds the frame's DSP and FM sound to n samples of buf (l r l r ...), the
// first at time t0, tps apart; makes the FM only if it is heard
void SbMix(float* buf, float t0, float tps, int n, int heard)
{
    if(sbType==0)return;
    SbRun(FRAME_T);
    int j=0;
    int qi=0;
    int fm=0;
    if(heard!=0)fm=OplActive();
    // the DSP's output filter: 1 pole, at about half the rate (up to 12 kHz)
    float fc=12000;
    if(xOn!=0)
    {
        float r=CPU_HZ/xPer;
        if(xSt!=0)r=r/2;
        if(x16!=0&&xDma<4)r=r/2;
        if(r/2<fc)fc=r/2;
    }
    float a=1-exp(-6.2831853*fc/48000.0);
    float vl=gVoiceL*0.5;
    float vr=gVoiceR*0.5;
    if(sbSpeaker==0)
    {
        vl=0;
        vr=0;
    }
    float fl=gFmL/16384.0;
    float fr=gFmR/16384.0;
    int recheck=0;
    // nothing to hear: the DAC still, its filters settled, no FM
    if(pN==0&&fm==0&&oqN==0)
    {
        float dl=dacL-lpL;
        float dr=dacR-lpR;
        float el=lpL-hpL;
        float er=lpR-hpR;
        if(dl*dl+dr*dr+el*el+er*er<0.0000000001)return;
    }
    for(int k=0;k<n;k++)
    {
        float t=t0+k*tps;
        while(j<pN)
        {
            if(pT[j]>t)break;
            dacL=pL[j];
            dacR=pR[j];
            j++;
        }
        lpL=lpL+(dacL-lpL)*a;
        lpR=lpR+(dacR-lpR)*a;
        float yl=lpL-hpL;
        float yr=lpR-hpR;
        hpL=hpL+yl*0.0005;
        hpR=hpR+yr*0.0005;
        float ol=yl*vl;
        float orr=yr*vr;
        int applied=0;
        while(qi<oqN)
        {
            if(oqT[qi]>t)break;
            OplApply(oqR[qi],oqV[qi]);
            qi++;
            applied=1;
        }
        if(heard!=0)
        {
            if(applied!=0)fm=OplActive();
            if(fm!=0)
            {
                OplSample();
                ol=ol+oplL*fl;
                orr=orr+oplR*fr;
                recheck++;
                if(recheck>=256)
                {
                    recheck=0;
                    fm=OplActive();
                }
            }
        }
        float bl=buf[k*2]+ol;
        float br=buf[k*2+1]+orr;
        if(bl>1)bl=1;
        if(bl<-1)bl=-1;
        if(br>1)br=1;
        if(br<-1)br=-1;
        buf[k*2]=bl;
        buf[k*2+1]=br;
    }
    while(j<pN)
    {
        dacL=pL[j];
        dacR=pR[j];
        j++;
    }
    while(qi<oqN)
    {
        OplApply(oqR[qi],oqV[qi]);
        qi++;
    }
    pN=0;
    oqN=0;
}

// the frame's end: times back by a frame
void SbFrameEnd()
{
    if(sbType==0)return;
    xNext=xNext-FRAME_T;
    if(sbAt!=NEVER)sbAt=sbAt-FRAME_T;
}
