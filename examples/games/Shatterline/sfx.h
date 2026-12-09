// sfx.h: Shatterline's sounds, made as they play: a small pool of voices,
// each a tone, a bell or a noise burst with its own envelope, mixed in
// stereo and panned to where the sound happens.
#ifndef SFX_H
#define SFX_H

#define S_BAT 0       // the ball on the bat
#define S_BRICK 1     // a bell: its note climbs while the ball keeps hitting
#define S_HARD 2      // a hard or steel brick that holds
#define S_GOLD 3      // a gold brick
#define S_BOMB 4
#define S_WALL 5
#define S_CAPSULE 6   // a capsule caught: a rising arpeggio
#define S_LASER 7
#define S_POP 8       // a drifter bursts
#define S_LOSE 9      // the last ball is gone
#define S_CLEAR 10    // a level cleared: a short tune
#define S_LAUNCH 11
#define S_BAD 12      // a capsule that does harm
#define S_REVEAL 13   // an invisible brick shows itself

#define NV 16
#define SR 48000.0
#define BLK 512

CSound snd;

int vOn[NV];
int vType[NV];
int vT[NV];           // samples since the start
int vLen[NV];
float vAmp[NV];
float vPan[NV];       // -1 left .. 1 right
float vF[NV];         // the base frequency
float vPh[NV];
float vPh2[NV];
float vLp[NV];        // one-pole low-pass state
int nseed=24681357;
float masterVol=0.7;
int muted=0;

float Noise(){
    nseed=(nseed*1103515245+12345)&0x7fffffff;
    return ((nseed>>8)&0xffff)/32768.0-1;
}

float SfxLen(int t){
    if(t==S_BAT) return 0.12;
    if(t==S_BRICK) return 0.9;
    if(t==S_HARD) return 0.25;
    if(t==S_GOLD) return 0.5;
    if(t==S_BOMB) return 1.1;
    if(t==S_WALL) return 0.04;
    if(t==S_CAPSULE) return 0.36;
    if(t==S_LASER) return 0.18;
    if(t==S_POP) return 0.3;
    if(t==S_LOSE) return 1.2;
    if(t==S_CLEAR) return 1.6;
    if(t==S_LAUNCH) return 0.2;
    if(t==S_BAD) return 0.45;
    if(t==S_REVEAL) return 0.4;
    return 0.1;
}

// starts sound t at frequency f (0: its own), loudness amp and pan
void Sfx(int t, float f, float amp, float pan){
    if(muted!=0 || amp<0.02) return;
    int best=-1, oldest=0, ot=-1;
    for(int i=0;i<NV;++i){
        if(vOn[i]==0){ best=i; break; }
        if(vT[i]>ot){ ot=vT[i]; oldest=i; }
    }
    if(best<0) best=oldest;
    vOn[best]=1;
    vType[best]=t;
    vT[best]=0;
    vLen[best]=int(SfxLen(t)*SR);
    vAmp[best]=amp;
    vPan[best]=pan<-1 ? -1.0 : pan>1 ? 1.0 : pan;
    vF[best]=f;
    vPh[best]=0;
    vPh2[best]=0;
    vLp[best]=0;
}

// the pentatonic scale over three octaves, for the brick bells
int pentDeg[5]={0,2,4,7,9};
float clearNotes[7]={523.25,659.25,783.99,1046.5,1318.5,1568.0,2093.0};

float Pent(int n){
    int o=n/5;
    float semi=pentDeg[n%5]+12*o;
    return 392.0*pow(2.0,semi/12.0);
}

float Square(float ph){ return ph-int(ph)<0.5 ? 1 : -1; }

#define TAU 6.283185307

// one sample of voice i
float Voice(int i){
    int t=vType[i];
    float u=vT[i]/(vLen[i]*1.0);
    float s=vT[i]/SR;
    float env=1-u;
    float x=0;
    if(t==S_BAT){
        // a soft thump with a blip on top
        vPh[i]+=(180+260*env)/SR;
        x=sin(vPh[i]*TAU)*env*env*0.9;
    } else if(t==S_BRICK){
        // a two-operator FM bell: the brightness dies away faster than the tone
        float f=vF[i];
        vPh[i]+=f/SR;
        if(vPh[i]>1) vPh[i]-=1;
        vPh2[i]+=f*3.5/SR;
        if(vPh2[i]>1) vPh2[i]-=1;
        float idx=2.2*exp(-s*9);
        float a=exp(-s*4.5);
        if(s<0.003) a=a*s/0.003;
        x=sin(vPh[i]*TAU+idx*sin(vPh2[i]*TAU))*a*0.55;
    } else if(t==S_HARD){
        // a clank: inharmonic partials, quick
        float f=310.0;
        if(vF[i]>0) f=vF[i];
        float a=exp(-s*22);
        x=(sin(s*f*TAU)+0.7*sin(s*f*2.76*TAU)+0.5*sin(s*f*5.4*TAU))*a*0.35;
        x+=Noise()*exp(-s*90)*0.3;
    } else if(t==S_GOLD){
        // a high clink that rings
        float a=exp(-s*7);
        x=(sin(s*1870*TAU)+0.6*sin(s*2985*TAU)+0.4*sin(s*4410*TAU))*a*0.22;
    } else if(t==S_BOMB){
        // a low boom under falling noise
        float cut=0.5*env+0.02;
        vLp[i]+=(Noise()-vLp[i])*cut;
        vPh[i]+=(38+90*env*env)/SR;
        x=vLp[i]*env*env*1.3+sin(vPh[i]*TAU)*env*1.1;
    } else if(t==S_WALL){
        vPh[i]+=1400/SR;
        x=Square(vPh[i])*env*0.12;
    } else if(t==S_CAPSULE){
        // three notes going up, a major arpeggio
        int step=int(u*3);
        float f=523.25;
        if(step==1) f=659.25;
        if(step>=2) f=783.99;
        vPh[i]+=f/SR;
        float k=u*3-step;
        x=(sin(vPh[i]*TAU)+0.3*sin(vPh[i]*2*TAU))*(1-k*0.6)*0.4;
    } else if(t==S_LASER){
        vPh[i]+=(1800-1500*u)/SR;
        x=Square(vPh[i])*env*0.2;
    } else if(t==S_POP){
        // a wobbling burst
        vPh[i]+=(500+300*sin(s*60))*(1-u*0.7)/SR;
        x=sin(vPh[i]*TAU)*env*0.45+Noise()*env*env*env*0.3;
    } else if(t==S_LOSE){
        // a slide down with a slow wobble
        vPh[i]+=(440*pow(0.25,u)*(1+0.03*sin(s*30)))/SR;
        x=(Square(vPh[i])*0.25+sin(vPh[i]*TAU)*0.35)*env;
    } else if(t==S_CLEAR){
        // a little tune: C E G C' E' G' C''
        int n=int(u*7);
        if(n>6) n=6;
        float f=clearNotes[n];
        float k=u*7-n;
        vPh[i]+=f/SR;
        vPh2[i]+=f*2/SR;
        float a=exp(-k*3)*(n==6 ? env*2 : 1.0);
        x=(sin(vPh[i]*TAU+0.8*sin(vPh2[i]*TAU)))*a*0.35;
    } else if(t==S_LAUNCH){
        vLp[i]+=(Noise()-vLp[i])*(0.05+0.3*u);
        vPh[i]+=(300+600*u)/SR;
        x=vLp[i]*env*0.8+sin(vPh[i]*TAU)*env*0.2;
    } else if(t==S_BAD){
        // a low buzz going down
        vPh[i]+=(160-70*u)/SR;
        x=(Square(vPh[i])*0.3+Square(vPh[i]*1.01)*0.3)*env;
    } else if(t==S_REVEAL){
        // a shimmer: two close tones beating
        float a=env*env;
        x=(sin(s*1320*TAU)+sin(s*1336*TAU))*a*0.18;
    }
    return x*vAmp[i];
}

float sbuf[BLK*2];

// keeps the sound device fed; call every frame
void PumpSfx(){
    snd.Poll();
    int guard=0;
    while(snd.snd_bufhealth()<2400 && guard<12){
        ++guard;
        for(int k=0;k<BLK*2;++k) sbuf[k]=0;
        for(int i=0;i<NV;++i){
            if(vOn[i]==0) continue;
            float pl=(0.5-vPan[i]*0.4)*masterVol;
            float pr=masterVol-pl;
            for(int k=0;k<BLK;++k){
                float x=Voice(i);
                sbuf[k*2]+=x*pl;
                sbuf[k*2+1]+=x*pr;
                ++vT[i];
                if(vT[i]>=vLen[i]){ vOn[i]=0; break; }
            }
        }
        for(int k=0;k<BLK*2;++k){
            // soft limit
            float v=sbuf[k];
            sbuf[k]=v<0 ? v/(1-v*0.6) : v/(1+v*0.6);
        }
        snd.snd_out_buf(sbuf,BLK);
    }
}

#endif
