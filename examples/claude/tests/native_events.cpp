// native_events.cpp - typed characters arrive through SetEventCallback while
// the program loops on Present(). Checks that event callbacks work when the
// program runs as compiled C (Scinc -native): the window system calls the
// callback from inside a native (Poll), and with -native that is a direct
// call of the callback's compiled function. See native_events.md.
//
// Type some characters into the window, then '.' (or wait 20 s):
//   cd examples/claude/tests && Scinc native_events.cpp
//   Scinc -native native_events.cpp
// Without a person: native_events.sh types "scinc." with xdotool.

#include <stdio.h>

#define G_SCREEN_WIDTH 320
#define G_SCREEN_HEIGHT 200
#define G_SCREEN_SCALE 1
#define G_SCREEN_MODE 1

#include "graphics.h"
#include "../../ws.h"

int keys=0;
int calls=0;
char typed[64];
int done=0;

int OnEvent(SScincEvent e)
{
	calls++;
	if(e.type=='CHAR')
	{
		if(e.x=='.')
			done=1;
		else if(keys<60)
		{
			typed[keys]=e.x;
			keys++;
			typed[keys]=0;
		}
	}
	return 0;
}

int main()
{
	typed[0]=0;
	SetEventCallback(&OnEvent);
	double t0=Time();
	int frames=0;
	while((!done)&&(Time()-t0<20))
	{
		Present();
		frames++;
	}
	printf("typed '%s', %d characters\n", typed, keys);
	printf("callback called: %s\n", (calls>0)?"yes":"no");
	printf("frames drawn: %s\n", (frames>0)?"yes":"no");
	return 0;
}
