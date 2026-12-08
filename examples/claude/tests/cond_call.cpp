// cond_call.cpp - function calls inside ?: branches and inside initializer
// lists. Both are compiled into a separate code buffer first; until
// 2026-12-07 only its instructions were copied, not its call links, so every
// call in it jumped to address 0 and the program ended silently with exit
// status 0. See cond_call.md.
//
//   cd examples/claude/tests && Scinc cond_call.cpp
//   g++ -o /tmp/cc cond_call.cpp && /tmp/cc

#include <stdio.h>

int calls=0;

int Twice(int x)
{
	calls++;
	return x*2;
}

int Inc(int x)
{
	calls++;
	return x+1;
}

double Half(double x)
{
	calls++;
	return x/2;
}

struct Pt
{
	int x;
	int y;
};

Pt MakePt(int x, int y)
{
	calls++;
	Pt p;
	p.x=x;
	p.y=y;
	return p;
}

int Fact(int n)
{
	return n<2 ? 1 : n*Fact(n-1);
}

typedef int(*IntFunc)(int v);

int g1=Twice(5);
int ga[3]={Twice(1), 7, Inc(9)};
Pt gp={Inc(1), Twice(3)};

int main()
{
	printf("globals: %d %d %d %d %d %d\n", g1, ga[0], ga[1], ga[2], gp.x, gp.y);
	int c=1;
	int h=c ? Twice(3) : 0;
	int k=c ? 0 : Twice(3);
	printf("one branch: %d %d calls %d\n", h, k, calls);
	c=0;
	int m=c ? Twice(3) : Inc(5);
	int q=(c ? Twice(1) : Twice(2))+Inc(1);
	printf("both branches: %d %d calls %d\n", m, q, calls);
	printf("as argument: %d %d\n", c ? Inc(1) : Twice(7), !c ? Inc(1) : Twice(7));
	int n=0;
	int r=n>0 ? (n>5 ? Twice(n) : Inc(n)) : (n<0 ? Twice(-n) : Inc(Inc(n)));
	printf("nested: %d\n", r);
	int cnt=0;
	for(int i=0;i<10;i++)
		cnt=cnt+(i%3==0 ? Twice(i) : Inc(i));
	printf("in a loop: %d\n", cnt);
	double d=c ? Half(3.0) : Half(5.0);
	printf("double: %.2f\n", d);
	Pt p=c ? MakePt(1, 2) : MakePt(3, 4);
	printf("struct: %d %d\n", p.x, p.y);
	printf("recursion: %d %d\n", Fact(6), Fact(1));
	IntFunc f=c ? &Twice : &Inc;
	printf("function pointer: %d\n", f(10));
	int v[4]={Twice(1), Inc(1), 5, Twice(Inc(2))};
	printf("init list: %d %d %d %d\n", v[0], v[1], v[2], v[3]);
	Pt lp={Inc(10), c ? 0 : Twice(10)};
	printf("init struct: %d %d\n", lp.x, lp.y);
	printf("calls: %d\n", calls);
	return 0;
}
