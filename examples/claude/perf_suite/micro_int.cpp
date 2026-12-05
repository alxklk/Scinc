// Micro-benchmark: integer arithmetic in a loop (9 VM instructions per iteration).
#include <stdio.h>

int main()
{
	int s=0;
	for(int i=0;i<100000000;i++)
	{
		s+=i^(i>>3);
	}
	printf("%d\n",s);
	return 0;
}
