// Micro-benchmark: global array reads and writes.
#include <stdio.h>

#define N 4096
int a[N];

int main()
{
	int s=0;
	for(int r=0;r<10000;r++)
	{
		for(int i=1;i<N;i++)
		{
			a[i]=a[i-1]+i;
		}
		s+=a[N-1]&255;
	}
	printf("%d\n",s);
	return 0;
}
