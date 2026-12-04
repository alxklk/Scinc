// zxsound.h - the beeper and the AY-3-8912 of the 128K, mixed to 48 kHz
// stereo once per frame from the events the CPU produced during the frame.

#define SR 48000
#define NEV 16384

CSound snd;
float sbuf[4096];
int soundOn=1;
FILE* wavOut;             // -w: the samples also go to this file (raw doubles)
int wavOn=0;
float volume=0.7;

// ---- beeper: speaker level changes with their T-states --------------------
int beT[NEV];
float beL[NEV];
int beN=0;
float spk=0.0;            // the speaker level now (after the events so far)
float spkFrame=0.0;       // the level at the start of the frame
float sPos=0.0;           // T-state of the next sample within the frame
float hpX=0.0;            // DC blocker state
float hpYL=0.0;
float hpYR=0.0;

float SpeakerLevel(){
    float l=0.0;
    if(earOut!=0) l=0.5;
    if(micOut!=0) l=l+0.04;
    if(tapePlaying!=0) if(tapeLevel!=0) l=l+0.12;
    return l;
}

void SpeakerEvent(int t){
    spk=SpeakerLevel();
    if(beN<NEV){ beT[beN]=t; beL[beN]=spk; beN++; }
}

// ---- AY-3-8912 --------------------------------------------------------------
int ayR[16];              // registers as the CPU sees them
int aySel=0;
int ayEvT[NEV];           // register writes of this frame
int ayEvR[NEV];
int ayEvV[NEV];
int ayEvN=0;
int ayMask[16]={255,15,255,15,255,15,31,255,31,31,31,255,255,15,255,255};
float ayVol[16]={0.0,0.0137,0.0205,0.0291,0.0423,0.0618,0.0847,0.1369,0.1691,0.2647,0.3527,0.4499,0.5704,0.6873,0.8482,1.0};

// sound generator state (registers applied at their T-state)
int ayS[16];
float tCnt[3];            // time to the next toggle of each tone, in AY ticks
int tOut[3];
float nCnt=0.0;
int nLfsr=1;
int nOut=1;
float eCnt=0.0;
int eStep=0;
int eUp=0;
int eHold=0;
int eVol=0;
float ayTick=4.618;       // AY ticks (clock/8) per output sample

void AyReset(){
    for(int i=0;i<16;i++){ ayR[i]=0; ayS[i]=0; }
    ayR[7]=255; ayS[7]=255;
    aySel=0; ayEvN=0;
    for(int c=0;c<3;c++){ tCnt[c]=1.0; tOut[c]=0; }
    nCnt=1.0; nLfsr=1; nOut=1; eCnt=1.0; eStep=0; eUp=0; eHold=1; eVol=0;
}

void AySelect(int v){ aySel=v&15; }

// Register 14 is the I/O port wired to the 128's RS232/MIDI socket. Nothing
// is plugged in: the CTS line reads as ready (bit 6 low), so LPRINT and
// printing to stream 3 do not wait forever (as in FUSE). In output mode the
// pins read as the register ANDed with the input.
int AyRead(){
    if(aySel==14){
        if((ayR[7]&0x40)!=0) return 0xbf&ayR[14];
        return 0xbf;
    }
    if(aySel==15) if((ayR[7]&0x80)==0) return 0xff;
    return ayR[aySel];
}

void AyWrite(int t, int v){
    v=v&ayMask[aySel];
    ayR[aySel]=v;
    if(ayEvN<NEV){ ayEvT[ayEvN]=t; ayEvR[ayEvN]=aySel; ayEvV[ayEvN]=v; ayEvN++; }
}

void AyApply(int r, int v){
    ayS[r]=v;
    if(r==13){
        eStep=0; eHold=0;
        eUp=0; if((v&4)!=0) eUp=1;
        eCnt=0.0;
        if(eUp!=0) eVol=0; else eVol=15;
    }
}

void EnvStep(){
    if(eHold!=0) return;
    eStep++;
    if(eStep>15){
        int sh=ayS[13];
        if((sh&8)==0){ eHold=1; eVol=0; return; }
        if((sh&1)!=0){
            eHold=1;
            int att=(sh>>2)&1; int alt=(sh>>1)&1;
            eVol=0; if((att^alt)!=0) eVol=15;
            return;
        }
        eStep=0;
        if((sh&2)!=0) eUp=1-eUp;
    }
    if(eUp!=0) eVol=eStep; else eVol=15-eStep;
}

// one sample of the three channels into ayL/ayRt
float ayL=0.0;
float ayRt=0.0;

void AySample(){
    float tk=ayTick;
    // noise
    nCnt=nCnt-tk;
    while(nCnt<=0.0){
        int np=ayS[6]; if(np==0) np=1;
        nCnt=nCnt+np*2;
        int b=(nLfsr^(nLfsr>>3))&1;
        nLfsr=(nLfsr>>1)|(b<<16);
        nOut=nLfsr&1;
    }
    // envelope
    eCnt=eCnt-tk;
    while(eCnt<=0.0){
        int ep=ayS[11]|(ayS[12]<<8); if(ep==0) ep=1;
        eCnt=eCnt+ep*2;
        EnvStep();
    }
    int mix=ayS[7];
    float o0=0.0;
    float o1=0.0;
    float o2=0.0;
    for(int c=0;c<3;c++){
        int per=ayS[c*2]|(ayS[c*2+1]<<8);
        if(per==0) per=1;
        float fr=1.0;
        if(((mix>>c)&1)==0){
            // fraction of the sample the tone output is high
            float rem=tk;
            float hi=0.0;
            float cnt=tCnt[c];
            int o=tOut[c];
            while(rem>cnt){
                if(o!=0) hi=hi+cnt;
                rem=rem-cnt;
                cnt=per;
                o=1-o;
            }
            if(o!=0) hi=hi+rem;
            tCnt[c]=cnt-rem;
            tOut[c]=o;
            fr=hi/tk;
            if(per<5) fr=0.5;   // ultrasonic: the real chip's output is a flat level
        }
        if(((mix>>(c+3))&1)==0) fr=fr*nOut;
        int vr=ayS[8+c];
        float vol=0.0;
        if((vr&16)!=0) vol=ayVol[eVol]; else vol=ayVol[vr&15];
        if(c==0) o0=fr*vol;
        if(c==1) o1=fr*vol;
        if(c==2) o2=fr*vol;
    }
    ayL=o0*0.8+o1*0.5+o2*0.2;
    ayRt=o2*0.8+o1*0.5+o0*0.2;
}

// ---- the frame's sound ------------------------------------------------------
// Produces the samples between sPos and the frame end and sends them.
void AudioFrame(int out){
    int send=out;
    if(wavOn!=0) out=1;
    float tps=cpuHz/SR;
    int n=0;
    int bi=0;
    int ai=0;
    float lev=spkFrame;
    float ft=frameT;
    while(sPos+tps<=ft){
        float t0=sPos;
        float t1=sPos+tps;
        // AY register writes up to the middle of the sample
        while(ai<ayEvN){
            if(ayEvT[ai]>t0) break;
            AyApply(ayEvR[ai],ayEvV[ai]); ai++;
        }
        // beeper: average level over the sample
        float acc=0.0;
        float t=t0;
        while(bi<beN){
            float et=beT[bi];
            if(et>=t1) break;
            if(et>t){ acc=acc+lev*(et-t); t=et; }
            lev=beL[bi]; bi++;
        }
        acc=acc+lev*(t1-t);
        float b=acc/tps;
        if(out!=0){
            if(model==1) AySample(); else { ayL=0.0; ayRt=0.0; }
            float xl=b+ayL*0.45;
            float xr=b+ayRt*0.45;
            // DC blocker on the beeper's offset (the AY is unipolar too)
            float m=(xl+xr)*0.5;
            float yl=xl-hpX;
            float yr=xr-hpX;
            hpX=hpX+(m-hpX)*0.002;
            sbuf[n*2]=yl*volume;
            sbuf[n*2+1]=yr*volume;
            n++;
        }
        sPos=t1;
    }
    while(ai<ayEvN){ AyApply(ayEvR[ai],ayEvV[ai]); ai++; }
    while(bi<beN){ lev=beL[bi]; bi++; }
    spkFrame=lev;
    sPos=sPos-ft;
    beN=0; ayEvN=0;
    if(wavOn!=0) if(n>0) fwrite((void*)sbuf,8,n*2,wavOut);
    if(send!=0) if(n>0) snd.snd_out_buf(sbuf,n);
}
