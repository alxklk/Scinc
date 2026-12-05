// c64sid.h - the SID (6581): three voices with saw, triangle, pulse and
// noise, ring modulation and hard sync, the ADSR envelopes with the chip's
// rate tables and exponential decay, and the resonant multimode filter.
// Register writes are kept with their cycle and the frame's sound is made
// at its end at 48 kHz, each write applied at its sample.
//
// Saw and pulse are band limited (PolyBLEP), so high notes don't alias into
// noise as a plain digital model would. The filter is a state variable
// filter run at twice the sample rate, with a 6581-like cutoff curve. The
// volume register carries a DC offset, as on the 6581: programs that play
// samples by writing $D418 are heard.

#define SR 48000
#define NSEV 8192

CSound snd;
float sbuf[4096];
int soundOn=1;
FILE* wavOut;             // -w: the samples also go to this file (raw doubles)
int wavOn=0;
float volume=0.7;

int sidReg[32];           // the registers as written
int sevC[NSEV];           // writes of this frame: cycle, register, value
int sevR[NSEV];
int sevV[NSEV];
int sevN=0;

// the sound model: registers applied at their sample
int sr_[32];
float vPh[3];             // oscillator phase 0..1
float vInc[3];            // phase step per sample
int vLfsr[3];
int vNoise[3];            // the noise output, 0..255
int vEnv[3];              // envelope 0..255
int vState[3];            // 0 attack, 1 decay/sustain, 2 release
float vRate[3];           // cycles towards the next envelope step
int vGate[3];
int vWrap[3];             // the oscillator wrapped in this sample (sync)
float fLp=0.0;
float fBp=0.0;
float hpX=0.0;
float hpY=0.0;
float sPos=0.0;           // cycle of the next sample in the frame

float FloorF(float x){ int i=x; float f=i; if(f>x) f=f-1.0; return f; }

int ratePer[16]={9,32,63,95,149,220,267,313,392,977,1954,3126,3907,11720,19532,31251};

void SidReset(){
    for(int i=0;i<32;i++){ sidReg[i]=0; sr_[i]=0; }
    for(int v=0;v<3;v++){
        vPh[v]=0.0; vInc[v]=0.0; vLfsr[v]=0x7ffff8; vNoise[v]=0;
        vEnv[v]=0; vState[v]=2; vRate[v]=0.0; vGate[v]=0; vWrap[v]=0;
    }
    sevN=0;
    fLp=0.0; fBp=0.0;
}

// ---- voice 3 as the CPU reads it ($D41B, $D41C) -----------------------------
// A small copy of voice 3's oscillator, brought up to the cycle of the read.
float r3Acc=0.0;          // 24-bit accumulator
int r3Lfsr=0x7ffff8;
int r3Last=0;             // frame cycle it was brought up to
int frameNoS=0;

void R3Run(){
    int n=cy-r3Last;
    if(n<0) n=0;
    r3Last=cy;
    int ctrl=sidReg[18];
    if((ctrl&8)!=0){ r3Acc=0.0; r3Lfsr=0x7ffff8; return; }
    float f=sidReg[14]|(sidReg[15]<<8);
    float a=r3Acc+f*n;
    float clocks=FloorF(a/1048576.0)-FloorF(r3Acc/1048576.0);
    int k=clocks;
    if(k>64) k=64;
    for(int i=0;i<k;i++){
        int b=((r3Lfsr>>22)^(r3Lfsr>>17))&1;
        r3Lfsr=((r3Lfsr<<1)|b)&0x7fffff;
    }
    r3Acc=a-FloorF(a/16777216.0)*16777216.0;
}

int NoiseOut(int l){
    int v=((l>>20)&1)<<7;
    v=v|(((l>>18)&1)<<6);
    v=v|(((l>>14)&1)<<5);
    v=v|(((l>>11)&1)<<4);
    v=v|(((l>>9)&1)<<3);
    v=v|(((l>>5)&1)<<2);
    v=v|(((l>>2)&1)<<1);
    v=v|(l&1);
    return v;
}

int SidRead(int r){
    if(r==25 || r==26) return 0xff;      // paddles: none
    if(r==27){
        R3Run();
        int ctrl=sidReg[18];
        int acc=r3Acc;
        int out=255;
        int any=0;
        if((ctrl&0x80)!=0){ out=out&NoiseOut(r3Lfsr); any=1; }
        if((ctrl&0x20)!=0){ out=out&(acc>>16); any=1; }
        if((ctrl&0x10)!=0){
            int t=(acc>>15)&255;
            if((acc&0x800000)!=0) t=t^255;
            out=out&t; any=1;
        }
        if((ctrl&0x40)!=0){
            int pw=sidReg[16]|((sidReg[17]&15)<<8);
            int p=0; if((acc>>12)>=pw) p=255;
            out=out&p; any=1;
        }
        if(any==0) return 0;
        return out&255;
    }
    if(r==28) return vEnv[2];
    return 0;             // the write-only registers read as the bus: 0 here
}

void SidWrite(int r, int v){
    if(r>24) return;
    if(r==14 || r==15 || r==18) R3Run();
    sidReg[r]=v;
    if(sevN<NSEV){
        int c=cy; if(c>FRAMECY) c=FRAMECY;
        sevC[sevN]=c; sevR[sevN]=r; sevV[sevN]=v; sevN++;
    }
}

// a register write reaching the sound model
void SidApply(int r, int v){
    int old=sr_[r];
    sr_[r]=v;
    int voice=r/7;
    if(voice<3){
        int k=r-voice*7;
        if(k==0 || k==1){
            float f=sr_[voice*7]|(sr_[voice*7+1]<<8);
            vInc[voice]=f*(cpuHz/SR)/16777216.0;
        }
        if(k==4){
            int g=v&1;
            if(g!=0) if((old&1)==0){ vState[voice]=0; }
            if(g==0) if((old&1)!=0) vState[voice]=2;
            vGate[voice]=g;
            if((v&8)!=0){ vPh[voice]=0.0; vLfsr[voice]=0x7ffff8; }
        }
    }
}

// one envelope generator over the cycles of a sample
void EnvRun(int v, float cyc){
    int st=vState[v];
    int idx=0;
    int ad=sr_[v*7+5];
    int sr=sr_[v*7+6];
    if(st==0) idx=ad>>4; else if(st==1) idx=ad&15; else idx=sr&15;
    float per=ratePer[idx];
    if(st!=0){
        // decay and release slow down as the level falls
        int e=vEnv[v];
        if(e<93){
            if(e>=54) per=per*2;
            else if(e>=26) per=per*4;
            else if(e>=14) per=per*8;
            else if(e>=6) per=per*16;
            else per=per*30;
        }
    }
    vRate[v]=vRate[v]+cyc;
    int guard=0;
    while(vRate[v]>=per){
        vRate[v]=vRate[v]-per;
        guard++;
        if(guard>8) { vRate[v]=0.0; break; }
        if(st==0){
            vEnv[v]++;
            if(vEnv[v]>=255){ vEnv[v]=255; vState[v]=1; return; }
        } else if(st==1){
            int sus=(sr>>4)*17;
            if(vEnv[v]>sus) vEnv[v]--;
            else return;
        } else {
            if(vEnv[v]>0) vEnv[v]--;
            else return;
        }
        if(st!=0) return;     // the decay period changes with the level
    }
}

// PolyBLEP: the correction near a step of the phase t (dt = step per sample)
float Blep(float t, float dt){
    if(t<dt){ float x=t/dt; return x+x-x*x-1.0; }
    if(t>1.0-dt){ float x=(t-1.0)/dt; return x*x+x+x+1.0; }
    return 0.0;
}

// voice v's output for this sample, -1..1, before the envelope
float VoiceWave(int v){
    int b=v*7;
    int ctrl=sr_[b+4];
    float ph=vPh[v];
    float dt=vInc[v];
    if(dt>0.5) dt=0.5;
    int wav=(ctrl>>4)&15;
    if(wav==0) return 0.0;
    int src=v-1; if(src<0) src=2;
    // one waveform: band limited
    if(wav==2){
        float s=ph*2.0-1.0;
        if(dt>0.0) s=s-Blep(ph,dt);
        return s;
    }
    if(wav==4){
        float pw=(sr_[b+2]|((sr_[b+3]&15)<<8))/4096.0;
        if((ctrl&8)!=0) return 1.0;
        float s=-1.0;
        if(ph>=pw) s=1.0;
        if(dt>0.0){
            s=s-Blep(ph,dt);
            float q=ph-pw; if(q<0.0) q=q+1.0;
            s=s+Blep(q,dt);
        }
        return s;
    }
    if(wav==1){
        float t=ph*2.0;
        if(t>1.0) t=2.0-t;
        float s=t*2.0-1.0;
        if((ctrl&4)!=0) if(vPh[src]>=0.5) s=-s;   // ring modulation
        return s;
    }
    if(wav==8) return vNoise[v]/127.5-1.0;
    // combined waveforms: the bits of the selected ones ANDed, as the chip
    // roughly does
    int acc=ph*4095.0;
    int o=4095;
    if((wav&1)!=0){ int t=acc*2; if(t>4095) t=8191-t; if((ctrl&4)!=0) if(vPh[src]>=0.5) t=4095-t; o=o&t; }
    if((wav&2)!=0) o=o&acc;
    if((wav&4)!=0){ int pw=sr_[b+2]|((sr_[b+3]&15)<<8); if(acc<pw) o=0; }
    if((wav&8)!=0) o=o&(vNoise[v]<<4);
    return o/2047.5-1.0;
}

void OscStep(int v){
    vWrap[v]=0;
    int ctrl=sr_[v*7+4];
    if((ctrl&8)!=0){ vPh[v]=0.0; return; }
    float old=vPh[v];
    float p=old+vInc[v];
    // the noise register is clocked by bit 19 of the accumulator: 16 times
    // a cycle of the phase
    if((ctrl&0x80)!=0){
        int c0=old*16.0;
        int c1=p*16.0;
        int k=c1-c0;
        if(k>16) k=16;
        for(int i=0;i<k;i++){
            int l=vLfsr[v];
            int bb=((l>>22)^(l>>17))&1;
            vLfsr[v]=((l<<1)|bb)&0x7fffff;
        }
        if(k>0) vNoise[v]=NoiseOut(vLfsr[v]);
    }
    if(p>=1.0){ p=p-1.0; vWrap[v]=1; }
    vPh[v]=p;
}

float filtF=0.1;
float filtD=1.4;

void FilterParams(){
    int fc=(sr_[21]&7)|(sr_[22]<<3);
    float x=fc/2047.0;
    float hz=220.0+11800.0*pow(x,1.9);
    filtF=2.0*sin(3.14159265*hz/(SR*2.0));
    int res=sr_[23]>>4;
    float q=0.707+res*0.18;
    filtD=1.0/q;
}

// ---- the frame's sound --------------------------------------------------------------
void AudioFrame(int out){
    int send=out;
    if(wavOn!=0) out=1;
    float tps=cpuHz/SR;
    int n=0;
    int ei=0;
    float ft=FRAMECY;
    FilterParams();
    if(out==0){
        // no sound wanted (turbo): only the registers move on; the
        // envelopes jump to where the gates leave them
        while(ei<sevN){ SidApply(sevR[ei],sevV[ei]); ei++; }
        for(int v=0;v<3;v++){
            if(vState[v]==0){ vEnv[v]=255; vState[v]=1; }
            if(vState[v]==1){ int sus=(sr_[v*7+6]>>4)*17; if(vEnv[v]>sus) vEnv[v]=sus; }
            if(vState[v]==2) vEnv[v]=0;
        }
        sevN=0;
        R3Run();
        r3Last=r3Last-FRAMECY;
        return;
    }
    while(sPos+tps<=ft){
        // the writes up to this sample
        int changed=0;
        while(ei<sevN){
            if(sevC[ei]>sPos) break;
            SidApply(sevR[ei],sevV[ei]); ei++;
            changed=1;
        }
        if(changed!=0) FilterParams();
        for(int v=0;v<3;v++){ OscStep(v); EnvRun(v,tps); }
        // hard sync: a voice restarts when its source wraps
        for(int v=0;v<3;v++){
            if((sr_[v*7+4]&2)==0) continue;
            int src=v-1; if(src<0) src=2;
            if(vWrap[src]!=0){
                float r=0.0;
                if(vInc[src]>0.0) r=vPh[src]/vInc[src]*vInc[v];
                vPh[v]=r;
            }
        }
        if(out!=0){
            int filt=sr_[23];
            int mode=sr_[24];
            float vol=(mode&15)/15.0;
            float fin=0.0;
            float dry=0.0;
            for(int v=0;v<3;v++){
                float s=VoiceWave(v)*(vEnv[v]/255.0);
                if(((filt>>v)&1)!=0) fin=fin+s;
                else if(v!=2 || (mode&0x80)==0) dry=dry+s;
            }
            // the filter, twice per sample
            float fo=0.0;
            for(int k=0;k<2;k++){
                float hp=fin-fLp-filtD*fBp;
                fBp=fBp+filtF*hp;
                fLp=fLp+filtF*fBp;
                if(k==1){
                    if((mode&0x10)!=0) fo=fo+fLp;
                    if((mode&0x20)!=0) fo=fo+fBp;
                    if((mode&0x40)!=0) fo=fo+hp;
                }
            }
            // keep the filter's state finite whatever the registers do
            if(fBp>8.0) fBp=8.0;
            if(fBp<-8.0) fBp=-8.0;
            if(fLp>8.0) fLp=8.0;
            if(fLp<-8.0) fLp=-8.0;
            float x=((dry+fo)*0.33+0.35)*vol;   // 0.35: the 6581's DC offset
            // DC blocker
            float y=x-hpX+0.995*hpY;
            hpX=x; hpY=y;
            y=y*volume;
            sbuf[n*2]=y;
            sbuf[n*2+1]=y;
            n++;
        }
        sPos=sPos+tps;
    }
    while(ei<sevN){ SidApply(sevR[ei],sevV[ei]); ei++; }
    sPos=sPos-ft;
    sevN=0;
    R3Run();
    r3Last=r3Last-FRAMECY;
    if(wavOn!=0) if(n>0) fwrite((void*)sbuf,8,n*2,wavOut);
    if(send!=0) if(n>0) snd.snd_out_buf(sbuf,n);
}
