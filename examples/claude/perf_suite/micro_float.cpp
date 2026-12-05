// Micro-benchmark: floating point arithmetic with a compare and branch.
#include <stdio.h>

int main()
{
	float x=0;
	float y=1;
	for(int i=0;i<30000000;i++)
	{
		x=x*0.999+y*0.001;
		y=y+x*0.5;
		if(y>10)
			y=y-10;
	}
	printf("%f\n",x);
	return 0;
}
