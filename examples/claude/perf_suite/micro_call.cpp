// Micro-benchmark: calls of a small Scinc function.
#include <stdio.h>

int f(int a, int b)
{
	return a+b;
}

int main()
{
	int s=0;
	for(int i=0;i<20000000;i++)
	{
		s=f(s,i)&65535;
	}
	printf("%d\n",s);
	return 0;
}
