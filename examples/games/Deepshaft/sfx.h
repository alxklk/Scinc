// sfx.h: Deepshaft's sounds, made as they play: a small pool of voices,
// each a noise burst, a falling tone, a rumble, mixed in stereo. Every sound
// is placed: quieter with distance, panned to the side it comes from.
#ifndef SFX_H
#define SFX_H

#define S_PISTOL 0
#define S_SHOTGUN 1
#define S_RIFLE 2
#define S_BOLT 3          // a husk fires
#define S_BRUTE 4         // a brute fires
#define S_EXPLODE 5
#define S_PAIN 6          // a creature is hurt
#define S_DIE 7
#define S_ALERT 8         // a creature sees you
#define S_BITE 9
#define S_HURT 10         // you are hurt
#define S_PICKUP 11
#define S_WEAPON 12
#define S_DOOR 13
#define S_SWITCH 14
#define S_CLICK 15        // out of ammo, or a locked door

#define NV 16
#define SR 48000.0

CSound snd;

int vOn[NV];
int vType[NV];
int vT[NV];          // samples since the start
int vLen[NV];
float vAmp[NV];
float vPan[NV];      // -1 left .. 1 right
float vPh[NV];
float vPh2[NV];
float vLp[NV];       // one-pole low-pass state
float vPitch[NV];    // a random variation
int nseed=987654;
float masterVol=0.8;

float Noise()
{
	nseed=(nseed*1103515245+12345)&0x7fffffff;
	return ((nseed>>8)&0xffff)/32768.0-1;
}

void InitSfx()
{
	for(int i=0;i<NV;i++)vOn[i]=0;
}

float SfxLen(int t)
{
	if(t==S_PISTOL)return 0.25;
	if(t==S_SHOTGUN)return 0.6;
	if(t==S_RIFLE)return 0.13;
	if(t==S_BOLT)return 0.3;
	if(t==S_BRUTE)return 0.45;
	if(t==S_EXPLODE)return 1.2;
	if(t==S_PAIN)return 0.2;
	if(t==S_DIE)return 0.6;
	if(t==S_ALERT)return 0.5;
	if(t==S_BITE)return 0.25;
	if(t==S_HURT)return 0.25;
	if(t==S_PICKUP)return 0.14;
	if(t==S_WEAPON)return 0.35;
	if(t==S_DOOR)return 0.7;
	if(t==S_SWITCH)return 0.4;
	if(t==S_CLICK)return 0.05;
	return 0.1;
}

// starts a sound with loudness amp (0..1) and pan (-1..1)
void Sfx(int t, float amp, float pan)
{
	if(amp<0.02)return;
	int best=-1;
	int oldest=-1;
	int ot=-1;
	for(int i=0;i<NV;i++)
	{
		if(vOn[i]==0)
		{
			best=i;
			break;
		}
		if(vT[i]>ot)
		{
			ot=vT[i];
			oldest=i;
		}
	}
	if(best<0)best=oldest;
	vOn[best]=1;
	vType[best]=t;
	vT[best]=0;
	vLen[best]=int(SfxLen(t)*SR);
	vAmp[best]=amp;
	vPan[best]=pan;
	vPh[best]=0;
	vPh2[best]=0;
	vLp[best]=0;
	vPitch[best]=0.9+((nseed>>9)&255)/255.0*0.2;
}

float Square(float ph)
{
	if(ph-int(ph)<0.5)return 1;
	return -1;
}
float Saw(float ph)
{
	return 2*(ph-int(ph))-1;
}

// one sample of voice i
float Voice(int i)
{
	int t=vType[i];
	float u=vT[i]/(vLen[i]*1.0);
	float s=vT[i]/SR;
	float env=1-u;
	float x=0;
	float p=vPitch[i];
	if(t==S_PISTOL||t==S_RIFLE||t==S_SHOTGUN)
	{
		// a crack of noise closing down, and a thump under it
		float cut=0.6*(1-u)+0.05;
		if(t==S_SHOTGUN)cut=0.45*(1-u)+0.03;
		vLp[i]+=(Noise()-vLp[i])*cut;
		float th=70;
		if(t==S_PISTOL)th=130;
		if(t==S_RIFLE)th=160;
		vPh[i]+=th*p*(1-u*0.6)/SR;
		x=vLp[i]*env*env*1.6+sin(vPh[i]*6.2832)*env*env*env*0.9;
	}
	else if(t==S_BOLT||t==S_BRUTE)
	{
		// a falling zap
		float f=900*(1-u*0.7)*p;
		if(t==S_BRUTE)f=320*(1-u*0.6)*p;
		vPh[i]+=f/SR;
		vPh2[i]+=f*1.51/SR;
		x=(Square(vPh[i])*0.5+Saw(vPh2[i])*0.4)*env*0.5;
	}
	else if(t==S_EXPLODE)
	{
		vLp[i]+=(Noise()-vLp[i])*(0.25*(1-u)+0.01);
		vPh[i]+=(55-30*u)/SR;
		x=vLp[i]*env*2.2+sin(vPh[i]*6.2832)*env*1.0;
	}
	else if(t==S_PAIN||t==S_HURT)
	{
		float f=420*(1-u*0.45)*p;
		if(t==S_HURT)f=200*(1-u*0.35)*p;
		f=f*(1+0.06*sin(s*60));
		vPh[i]+=f/SR;
		float w=Saw(vPh[i]);
		if(t==S_HURT)w=sin(vPh[i]*6.2832)*1.8;
		if(w>1)w=1;
		if(w<-1)w=-1;
		x=w*env*0.55;
	}
	else if(t==S_DIE||t==S_ALERT)
	{
		// a growl: a saw sliding down (or up), roughened by noise
		float f=280*(1-u*0.75)*p;
		if(t==S_ALERT)f=(110+150*u)*p;
		vPh[i]+=f/SR;
		vLp[i]+=(Noise()-vLp[i])*0.2;
		float e=env;
		if(u<0.1)e=u*10;
		x=(Saw(vPh[i])*(0.7+0.5*vLp[i]))*e*0.5;
	}
	else if(t==S_BITE)
	{
		vLp[i]+=(Noise()-vLp[i])*0.5;
		vPh[i]+=90/SR;
		x=vLp[i]*Square(vPh[i])*env*0.8;
	}
	else if(t==S_PICKUP||t==S_WEAPON)
	{
		float f=660;
		if(u>0.5)f=990;
		if(t==S_WEAPON)
		{
			f=440;
			if(u>0.33)f=554;
			if(u>0.66)f=660;
		}
		vPh[i]+=f/SR;
		x=Square(vPh[i])*0.25*(1-u*0.5);
	}
	else if(t==S_DOOR)
	{
		vLp[i]+=(Noise()-vLp[i])*0.04;
		vPh[i]+=60/SR;
		float e=1;
		if(u<0.15)e=u/0.15;
		if(u>0.8)e=(1-u)/0.2;
		x=(vLp[i]*3+sin(vPh[i]*6.2832)*0.3)*e*0.6;
	}
	else if(t==S_SWITCH)
	{
		float f=520;
		if(u>0.4)f=780;
		vPh[i]+=f/SR;
		x=sin(vPh[i]*6.2832)*0.4*env;
		if(u<0.05)x+=Noise()*0.6;
	}
	else
	{
		x=Noise()*env*0.5;
	}
	return x*vAmp[i];
}

#define BLK 256
float sbuf[BLK*2];

// keeps the sound device fed; call every frame. Mixes a block at a time,
// one voice after another.
void PumpSfx()
{
	snd.Poll();
	int guard=0;
	while(snd.snd_bufhealth()<2400&&guard<12)
	{
		guard++;
		for(int k=0;k<BLK*2;k++)sbuf[k]=0;
		for(int i=0;i<NV;i++)
		{
			if(vOn[i]==0)continue;
			float pl=(0.5-vPan[i]*0.45)*masterVol;
			float pr=masterVol-pl;
			for(int k=0;k<BLK;k++)
			{
				float x=Voice(i);
				sbuf[k*2]+=x*pl;
				sbuf[k*2+1]+=x*pr;
				vT[i]++;
				if(vT[i]>=vLen[i])
				{
					vOn[i]=0;
					break;
				}
			}
		}
		for(int k=0;k<BLK*2;k++)
		{
			// soft limit
			float v=sbuf[k];
			if(v<0)sbuf[k]=v/(1-v*0.5);
			else sbuf[k]=v/(1+v*0.5);
		}
		snd.snd_out_buf(sbuf,BLK);
	}
}

#endif
