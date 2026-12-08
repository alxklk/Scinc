// cond_types.cpp - if/while/for conditions that are a double or a char,
// not an int. The VM's conditional jump tests 4 bytes as an int, so until
// 2026-12-07 a double condition read the low half of the double (0.5 was
// false) and a char one read 3 bytes after the char too (a char array's
// '\0' didn't stop while(s[n])). The stack is filled with non-zero bytes
// first, so stale bytes show. See cond_types.md.
//
//   cd examples/claude/tests && Scinc cond_types.cpp
//   g++ -o /tmp/ct cond_types.cpp && /tmp/ct

#include <stdio.h>

int dirt=0;

// leaves non-zero words where the next functions keep their locals
void Dirty()
{
	int v[32];
	for(int i=0;i<32;i++)
		v[i]=0x01010101;
	dirt=dirt+(v[5]&1);
}

int CharArray()
{
	char s[6];
	s[0]='a';
	s[1]='b';
	s[2]=0;
	int n=0;
	while(s[n])
		n++;
	int m=0;
	for(;s[m];m++)
	{
	}
	int k=0;
	if(s[2])
		k=1;
	return n*100+m*10+k;
}

int CharVar()
{
	char pad[4];
	pad[0]=1;
	pad[1]=1;
	pad[2]=1;
	pad[3]=1;
	char c=0;
	int r=0;
	if(c)
		r=r+1;
	int loops=0;
	while(c)
	{
		loops++;
		c=0;
		if(loops>5)
			break;
	}
	c='x';
	if(c)
		r=r+10;
	return r+loops*100+pad[0]*1000;
}

int Doubles()
{
	int r=0;
	double d=0.5;
	if(d)
		r=r+1;
	double e=0.0;
	if(e)
		r=r+10;
	double tiny=1.0/1024.0/1024.0/1024.0/1024.0/1024.0;
	if(tiny)
		r=r+100;
	double negz=-0.0;
	if(negz)
		r=r+1000;
	// down to exactly 0 in quarters (not by halving: Scinc is built with
	// -ffast-math, which flushes subnormal numbers to 0, so halving takes
	// 1023 steps there and 1075 in g++)
	double h=1.0;
	int steps=0;
	while(h)
	{
		h=h-0.25;
		steps++;
	}
	double g=3.0;
	int down=0;
	for(;g;g=g-1.0)
		down++;
	return r+steps*10000+down*100000000;
}

int main()
{
	Dirty();
	printf("char array: %d\n", CharArray());
	Dirty();
	printf("char variable: %d\n", CharVar());
	Dirty();
	printf("double: %d\n", Doubles());
	return 0;
}
