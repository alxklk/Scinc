#include <stdio.h>

int Twice(int x) { return x*2; }

int Classify(int v)
{
	switch(v)
	{
		case 5: return 100;
		case 0: return 200;
		case 7: return Twice(v);
	}
	return -1;
}

int main()
{
	// default in the middle, fall-through into and out of it
	for(int i=0;i<6;i++)
	{
		int r=0;
		switch(i)
		{
			case 1: r+=1;
			default: r+=10;
			case 3: r+=100; break;
			case 4: r+=1000;
		}
		printf("%i:%i ", i, r);
	}
	printf("\n");
	// no default, value not found
	int hit=0;
	int k42=42;
	switch(k42) { case 1: hit=1; break; case 2: hit=2; break; }
	printf("nohit %i\n", hit);
	// nested switch, continue and break in a loop
	int sum=0;
	for(int i=0;i<8;i++)
	{
		switch(i%3)
		{
			case 0:
				switch(i)
				{
					case 0: sum+=1; break;
					case 6: sum+=60; break;
					default: sum+=1000;
				}
				break;
			case 1:
				continue;
			default:
				sum+=i*10;
		}
		sum+=100000;
	}
	printf("sum %i\n", sum);
	printf("%i %i %i %i\n", Classify(5), Classify(0), Classify(7), Classify(3));
	return 0;
}
