// Instructions with the constant inside: ADDC, SUBC, MULC, DIVC, MODC,
// ANDC, SHRC, FMULC, FDIVC and the compare-and-jumps JLSC ... JNEC.
// The VM uses them when the second operand is a number literal; ADD, MUL,
// AND and FMUL with the literal first have their operands swapped. Prints the
// same as g++ (float variables are double in Scinc: use double there).
#include <stdio.h>

int sum;

void Ints(int x)
{
	int a=x+7;
	int b=x-7;
	int c=x*7;
	int d=x/7;
	int e=x%7;
	int f=x&7;
	int g=x>>3;
	printf("%d %d %d %d %d %d %d\n", a, b, c, d, e, f, g);
	// the literal first: swapped for + * &, kept for - / % >>
	a=7+x; b=7-x; c=7*x; f=7&x;
	printf("%d %d %d %d\n", a, b, c, f);
	// negative literals
	a=x+-5; b=x- -5; c=x*-3; d=x/-4; e=x%-4; f=x&-4;
	printf("%d %d %d %d %d %d\n", a, b, c, d, e, f);
	// the largest literals
	a=x+2147483647; b=x&0x7fffffff; c=x-2147483647;
	printf("%d %d %d\n", a, b, c);
	// compound assignments
	a=x; a+=100; a-=3; a*=5; a/=2; a%=1000; a&=255; a>>=1;
	printf("%d\n", a);
}

void Floats(double y)
{
	double a=y*0.5;
	double b=y*0.999;
	double c=y/4.0;
	double d=y/0.1;
	double e=y*-2.5;
	double f=1e10*y;
	double g=y*3;
	printf("%.17g %.17g %.17g %.17g %.17g %.17g %.17g\n", a, b, c, d, e, f, g);
}

void Jumps(int x)
{
	int n=0;
	if(x<3) n+=1;
	if(x>3) n+=2;
	if(x<=3) n+=4;
	if(x>=3) n+=8;
	if(x==3) n+=16;
	if(x!=3) n+=32;
	if(x<-1) n+=64;
	if(x>=-1) n+=128;
	printf("%d:%d ", x, n);
}

int main()
{
	int xs[6]={0, 1, -1, 22, -22, 1000003};
	for(int i=0;i<6;i++)
		Ints(xs[i]);
	double ys[4]={0.0, 1.0, -3.25, 1234.5678};
	for(int i=0;i<4;i++)
		Floats(ys[i]);
	for(int x=-3;x<=6;x++)
		Jumps(x);
	printf("\n");
	// loops with constant limits
	int k=0;
	int s=0;
	while(k<10){ s+=k; k++; }
	for(int i=100;i>0;i-=7) s+=i;
	for(int i=0;i!=12;i+=3) s+=i;
	while(k>=5){ s+=k; k--; }
	for(int i=0;i<=1000;i++) if(i==500) s+=i;
	printf("loops: %d\n", s);
	// a variable compared with a variable, and two literals
	int lim=5;
	for(int i=0;i<lim;i++) s+=i;
	printf("%d %d\n", s, 3+4);
	return 0;
}
