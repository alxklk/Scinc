#include <stdio.h>
#include "graphics.h"

int n=0;

int CallBack(SScincEvent ev)
{
	if(n%50==0)printf("Callback %i\n", n);
	n++;
	return 123;
}


int main()
{
	SetEventCallback(&CallBack);
	while(true)
	{
		Poll();
	}
	return 0;
}