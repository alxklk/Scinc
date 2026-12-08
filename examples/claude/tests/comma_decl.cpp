// comma_decl.cpp - several names in one declaration: int a=1, b, *p=&a;
// As in C, the '*'s, '&' and array sizes belong to each name, the type to
// all of them: in "int* q, n;" n is an int. Locals, globals, struct fields
// and for-loop initializers. Until 2026-12-08 each name needed its own
// declaration. See comma_decl.md.
//
//   cd examples/claude/tests && Scinc comma_decl.cpp
//   g++ -o /tmp/cd comma_decl.cpp && /tmp/cd

#include <stdio.h>
struct P { int x, y; float w, *pw; };
struct Q { int a; char* s, c; int m[2], n; };
int ga, gb=2, *gp=&gb, gm[2][2]={{1,2},{3,4}};
int Add(int a, int b){ return a+b; }
int main()
{
	int a=1, b, c=a+2;
	b=2;
	printf("locals: %d %d %d\n", a, b, c);
	printf("globals: %d %d %d %d\n", ga, gb, *gp, gm[1][0]);
	int x=5, *p=&x, **pp=&p, arr[3]={7,8,9}, &r=x;
	r=6;
	printf("mixed: %d %d %d %d\n", **pp, *p, arr[2], x);
	int* q, n=3;
	q=&n;
	printf("star per name: %d %d\n", *q, (int)sizeof(n));
	int s=Add(1,2), t=Add(s,4);
	printf("calls: %d %d\n", s, t);
	int u=10, v=u*2, w=v+u;
	printf("chain: %d %d %d\n", u, v, w);
	P pt; pt.x=1; pt.y=2; pt.w=1.5; pt.pw=&pt.w;
	printf("fields: %d %d %g %g %d\n", pt.x, pt.y, pt.w, *pt.pw, (int)sizeof(P)>=16?1:0);
	Q qq; qq.a=1; qq.s="hi"; qq.c='z'; qq.m[1]=4; qq.n=5;
	printf("fields2: %d %s %c %d %d\n", qq.a, qq.s, qq.c, qq.m[1], qq.n);
	int sum=0;
	for(int i=0, j=10; i<j; i++, j--)
		sum+=j-i;
	printf("for: %d\n", sum);
	float f=1.5, g=f*2;
	char ch='a', str[4]="xyz";
	printf("other types: %g %g %c %s\n", f, g, ch, str);
	return 0;
}
