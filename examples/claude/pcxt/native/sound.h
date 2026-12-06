// The Scinc intrinsic "sound.h" for the native build (sdl_native.cpp): 48 kHz
// stereo through SDL's audio queue. snd_bufhealth is the number of samples
// (frames of two channels) queued and not yet played.
#ifndef SOUND_H
#define SOUND_H

class CSound
{
public:
	void snd_out(double l, double r);
	void snd_out_buf(double* buf, int count);   // count samples, l r l r ...
	static int snd_bufhealth();
	void Poll();
};

#endif // SOUND_H
