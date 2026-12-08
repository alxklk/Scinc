// Conditions of if, while and for that end in a comparison compile to one
// compare-and-jump instruction (see cond_jump.md). Each line prints values
// that depend on which way each comparison went. The VM, Node and g++
// print the same.
#include <stdio.h>

struct P
{
	int x;
	float f;
};

int Count(int n)
{
	return n;
}

int main()
{
	// every int comparison, true and false, in if and if-else
	int a=3;
	int b=5;
	int s=0;
	for(int k=0;k<3;k++)
	{
		if(a<b) s+=1;
		if(a>b) s+=2;
		if(a<=b) s+=4; else s+=8;
		if(a>=b) s+=16; else s+=32;
		if(a==b) s+=64; else s+=128;
		if(a!=b) s+=256;
		a++;
		b--;
	}
	printf("int if: %d\n", s);

	// every float comparison
	float f=0.5;
	float g=1.5;
	s=0;
	for(int k=0;k<3;k++)
	{
		if(f<g) s+=1;
		if(f>g) s+=2;
		if(f<=g) s+=4; else s+=8;
		if(f>=g) s+=16; else s+=32;
		if(f==g) s+=64; else s+=128;
		if(f!=g) s+=256;
		f+=0.5;
		g-=0.5;
	}
	printf("float if: %d\n", s);

	// loops ending on each comparison
	int n=0;
	int i;
	for(i=0;i<10;i++) n++;
	for(i=10;i>0;i--) n++;
	for(i=0;i<=10;i+=2) n++;
	for(i=10;i>=0;i-=3) n++;
	i=0;
	while(i!=7) i++;
	n+=i;
	i=0;
	while(i==0) i=4;
	n+=i;
	float t=0.0;
	while(t<1.0) t+=0.25;
	float u=2.0;
	while(u>=0.5) u-=0.5;
	printf("loops: %d %.2f %.2f\n", n, t, u);

	// && and || : the last comparison is jumped to, so no fusing there
	s=0;
	for(int k=0;k<6;k++)
	{
		if(k>1 && k<4) s+=1;
		if(k<1 || k>4) s+=10;
		if(k==2 || k==3 && k!=5) s+=100;
		while(k>10 && k<20) k++;
	}
	printf("and or: %d\n", s);

	// ?: in a condition, and a comparison that is assigned
	s=0;
	int c=0;
	for(int k=0;k<5;k++)
	{
		if((k>2 ? k : 0)<4) s+=1;
		if(k>2 ? k<4 : k>0) s+=10;
		if(c=k<3) s+=100;
		s+=c*1000;
	}
	printf("ternary, assigned: %d\n", s);

	// operands through arrays, pointers, struct members and calls
	int arr[5]={4, 1, 3, 5, 2};
	int* p=arr;
	P pt;
	pt.x=3;
	pt.f=2.5;
	P* pp=&pt;
	s=0;
	for(int k=0;k<5;k++)
	{
		if(arr[k]<pt.x) s+=1;
		if(*p>=pp->x) s+=10;
		if(arr[k]==Count(k)) s+=100;
		if(pp->f<arr[k]) s+=1000;
		p++;
	}
	printf("operands: %d\n", s);

	// break and continue
	s=0;
	for(i=0;i<100;i++)
	{
		if(i%3==0) continue;
		if(i>20) break;
		s+=i;
	}
	printf("break continue: %d %d\n", s, i);

	// nested loops
	s=0;
	for(int y=0;y<4;y++)
		for(int x=0;x<y;x++)
			if(x!=1)
				s+=x*10+y;
	printf("nested: %d\n", s);

	// the conditions without a comparison stay as they were
	s=0;
	int z=3;
	while(z) { s+=z; z--; }
	if(!s) s=-1;
	printf("no comparison: %d\n", s);
	return 0;
}
