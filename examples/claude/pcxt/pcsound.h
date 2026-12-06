// pcsound.h - the PC speaker. Its input is timer counter 2's output ANDed
// with port 61h bit 1 (counter 2 counts only while bit 0, its gate, is 1).
//
// Every change of those (a write to port 61h, counter 2 reprogrammed)
// saves a snapshot of the counter with its time. At the end of a frame the
// snapshots become a list of level changes - the square wave's edges
// worked out from the counter - and each 48 kHz sample is the average
// level over its time, as on a speaker cone.

#define SND_RATE 48000
#define SNAP_MAX 4096
#define EDGE_MAX 16384

CSound snd;

int spT[SNAP_MAX];          // snapshots: time, counter 2's mode, reload,
int spMode[SNAP_MAX];       // start time, run state, paused ticks, and
int spN[SNAP_MAX];          // the speaker data bit
int spT0[SNAP_MAX];
int spRun[SNAP_MAX];
int spPaused[SNAP_MAX];
int spData[SNAP_MAX];
int spCount=0;

float edT[EDGE_MAX];        // level changes in the frame: time (cycles)
int edL[EDGE_MAX];          // and the new level
int edN=0;

float sbuf[4096];
float sndPos=0;             // where the next sample starts (cycles)
int sndLevel=0;             // the level at the start of the frame
float hpX=0;                // DC removal
int soundOn=1;
FILE* wavF=0;               // -wav: the sound to a file (tests)
char wavB[16384];
float volume=0.25;

void SpeakerChange()
{
    if(spCount>=SNAP_MAX)return;
    int i=spCount;
    spT[i]=cT;
    spMode[i]=pitMode[2];
    spN[i]=pitN[2];
    spT0[i]=pitT[2];
    spRun[i]=pitRun[2];
    spPaused[i]=pitPaused[2];
    spData[i]=(ppiB>>1)&1;
    spCount++;
}

void SoundInit()
{
    spCount=0;
    SpeakerChange();
    spT[0]=0;
    sndPos=0;
    edN=0;
}

void Edge(float t, int l)
{
    if(edN<EDGE_MAX)
    {
        edT[edN]=t;
        edL[edN]=l;
        edN++;
    }
}

// the level changes from time a to b under snapshot i
void SnapEdges(int i, int a, int b)
{
    if(spData[i]==0)
    {
        Edge(a,0);
        return;
    }
    int m=spMode[i];
    int n=spN[i];
    if(spRun[i]!=1||m!=3)
    {
        // a still output: high unless a one-shot has not fired yet
        int lv=1;
        if(spRun[i]==0)
        {
            if(m==0)lv=0;
        }
        else if(spRun[i]==1)
        {
            if(m==0||m==1)
            {
                int e=(a-spT0[i])>>2;
                if(e<n)
                {
                    lv=0;
                    int at=spT0[i]+n*4;
                    if(at<b)
                    {
                        Edge(a,0);
                        Edge(at,1);
                        return;
                    }
                }
            }
        }
        Edge(a,lv);
        return;
    }
    // a square wave: high for (n+1)/2 ticks, low for n/2
    int hi=(n+1)>>1;
    if(n<60)
    {
        // above 20 kHz: heard as its average
        Edge(a,1);
        return;
    }
    // periods start (rise) at t0 + k*per and fall hi ticks later
    float per=n*4.0;
    int k=(a-spT0[i])/(n*4);
    if(k<0)k=0;
    float start=spT0[i]+k*per;
    float down=start+hi*4.0;
    float up=start+per;
    int lv=0;
    if(a<down)lv=1;
    Edge(a,lv);
    int guard=0;
    while(guard<4000)
    {
        if(down>a)
        {
            if(down<b)Edge(down,0);
        }
        if(up>=b)break;
        Edge(up,1);
        down=up+hi*4.0;
        up=up+per;
        guard++;
    }
}

void SbMix(float* buf, float t0, float tps, int n, int heard);

// makes the frame's samples (time 0..FRAME_T) and sends them out, with
// the Sound Blaster's (pcsb.h)
void SoundFrame(int send)
{
    float t0=sndPos;
    edN=0;
    for(int i=0;i<spCount;i++)
    {
        int a=spT[i];
        if(a<0)a=0;
        int b=FRAME_T;
        if(i+1<spCount)b=spT[i+1];
        if(b>FRAME_T)b=FRAME_T;
        if(b>a)SnapEdges(i,a,b);
    }
    float tps=(CPU_HZ*1.0)/SND_RATE;
    float t=sndPos;
    int lev=sndLevel;
    int ei=0;
    int n=0;
    while(t+tps<=FRAME_T&&n<2000)
    {
        float t1=t+tps;
        float acc=0;
        float tt=t;
        while(ei<edN)
        {
            float et=edT[ei];
            if(et>=t1)break;
            if(et>tt)
            {
                acc=acc+lev*(et-tt);
                tt=et;
            }
            lev=edL[ei];
            ei++;
        }
        acc=acc+lev*(t1-tt);
        float x=acc/tps;
        float y=x-hpX;
        hpX=hpX+(x-hpX)*0.002;
        sbuf[n*2]=y*volume;
        sbuf[n*2+1]=y*volume;
        n++;
        t=t1;
    }
    while(ei<edN)
    {
        lev=edL[ei];
        ei++;
    }
    sndLevel=lev;
    sndPos=t-FRAME_T;
    int heard=0;
    if(send!=0&&soundOn!=0)heard=1;
    if(wavF!=0)heard=1;
    SbMix(sbuf,t0,tps,n,heard);
    if(wavF!=0)
    {
        // (tests) 16 bit stereo, 48 kHz, raw
        for(int i=0;i<n*2;i++)
        {
            int v=sbuf[i]*32767;
            wavB[i*2]=v&255;
            wavB[i*2+1]=(v>>8)&255;
        }
        fwrite((void*)wavB,1,n*4,wavF);
    }
    if(send!=0)
    {
        if(soundOn!=0)
        {
            if(n>0)snd.snd_out_buf(sbuf,n);
        }
    }
    // the last snapshot carries over to the next frame
    int last=spCount-1;
    spT[0]=spT[last]-FRAME_T;
    spMode[0]=spMode[last];
    spN[0]=spN[last];
    spT0[0]=spT0[last]-FRAME_T;
    spRun[0]=spRun[last];
    spPaused[0]=spPaused[last];
    spData[0]=spData[last];
    spCount=1;
}
