// comma_args.cpp - a comma expression in parentheses as a function argument:
// printf("%d", (3,4)) passes one argument, 4. Until 2026-12-08 the
// argument list was split at that ',' too: in the last place the compiler
// hung, elsewhere the call had too many arguments ("Function arguments don't
// match any overload"). See comma_args.md.
//
//   cd examples/claude/tests && Scinc comma_args.cpp
//   g++ -o /tmp/ca comma_args.cpp && /tmp/ca

#include <stdio.h>

int Add(int a, int b){ return a+b; }
int Three(int a, int b, int c){ return a*100+b*10+c; }

struct V
{
	int x;
	int Get(int a, int b){ return x+a+b; }
	static int Twice(int a, int b){ return (a+b)*2; }
	static int Zero(){ return 0; }
};

int main()
{
	int i=0, j=0;
	printf("last: %d\n", (3,4));
	printf("first: %d\n", Add((1,2),3));
	printf("both: %d\n", Add((i=5,i+1),(j=7,j*2)));
	printf("middle: %d\n", Three(1,(2,3),4));
	printf("nested: %d\n", Add(((1,2),3),(4,(5,6))));
	int r=Add((i++,i),(j--,j));
	printf("side effects: %d %d %d\n", r, i, j);
	V v;
	v.x=100;
	printf("method: %d\n", v.Get((1,2),(3,4)));
	printf("static: %d %d %d\n", V::Twice((1,2),3), V::Twice(1,2), V::Zero());
	printf("plain: %d %d\n", Add(1,2), Three(1,2,3));
	int k=(1,2), m=((i=3),i*2);
	printf("init: %d %d\n", k, m);
	return 0;
}
