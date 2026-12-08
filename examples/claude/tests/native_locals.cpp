// native_locals.cpp - stack words that Scinc -native keeps in C locals, and
// the ones it must not: each case changes a local through a pointer, a
// call or a copy, and prints the result. The VM, -native, -native-gcc and
// g++ print the same. See native_locals.md.
//
//   cd examples/claude/tests && Scinc native_locals.cpp
//   Scinc -native native_locals.cpp
//   g++ -o /tmp/nl native_locals.cpp && /tmp/nl

#include <stdio.h>

struct Pt
{
	int x;
	int y;
	double w;
};

void Bump(int* p)
{
	*p=*p+10;
}

void Scale(double* p, double k)
{
	*p=*p*k;
}

int Sum3(int a, int b, int c)
{
	return a+b+c;
}

double Mix(double a, int b, double c)
{
	return a*b+c;
}

int Fact(int n)
{
	if(n<2)
		return 1;
	return n*Fact(n-1);
}

int Fib(int n)
{
	int a=0;
	int b=1;
	for(int i=0;i<n;i++)
	{
		int t=a+b;
		a=b;
		b=t;
	}
	return a;
}

Pt MakePt(int x, int y)
{
	Pt p;
	p.x=x;
	p.y=y;
	p.w=x*0.5+y;
	return p;
}

int Twice(int v)
{
	return v*2;
}

int Plus7(int v)
{
	return v+7;
}

typedef int(*IntFunc)(int v);

int Apply(IntFunc f, int v)
{
	return f(v);
}

// a local whose address goes to a function, then used again
int AddressTaken()
{
	int a=5;
	int b=6;
	Bump(&a);
	int c=a+b;
	Bump(&c);
	return a*100+c;
}

// a double whose address is taken, next to plain doubles
double DoubleAddress()
{
	double s=1.5;
	double t=2.0;
	Scale(&s, t);
	t=t+s;
	return s*10+t;
}

// an array on the stack, written by index and through a pointer
int StackArray()
{
	int v[8];
	for(int i=0;i<8;i++)
		v[i]=i*i;
	int* p=&v[3];
	*p=-1;
	p[2]=100;
	int s=0;
	for(int i=0;i<8;i++)
		s=s+v[i];
	return s;
}

// structs: copied whole, fields read and written
double Structs()
{
	Pt a=MakePt(3, 4);
	Pt b=a;
	b.x=b.x+1;
	a.w=a.w*2;
	Pt c;
	c=b;
	c.y=a.x+b.y;
	return a.w+b.w+c.x*1000+c.y*100;
}

// chars and ints next to each other
int Chars()
{
	char s[6];
	s[0]='a';
	s[1]='b';
	s[2]=0;
	int n=0;
	int k=7;
	while(s[n])
		n++;
	return n*10+k+s[1];
}

// a long loop mixing ints and doubles, with calls in it
double Loop()
{
	double acc=0;
	int s=0;
	for(int i=0;i<1000;i++)
	{
		s=Sum3(s, i, 1)&1023;
		acc=acc*0.5+Mix(0.25, i, s);
		if(acc>1000)
			acc=acc-1000;
	}
	return acc+s;
}

// nested scopes reusing the same stack words
int Scopes()
{
	int r=0;
	{
		int a=3;
		double d=1.5;
		r=r+a+(int)(d*2);
	}
	{
		double e=2.25;
		int b=4;
		r=r+b*(int)(e*4);
	}
	return r;
}

int main()
{
	printf("address taken: %d\n", AddressTaken());
	printf("double address: %.4f\n", DoubleAddress());
	printf("stack array: %d\n", StackArray());
	printf("structs: %.4f\n", Structs());
	printf("chars: %d\n", Chars());
	printf("loop: %.6f\n", Loop());
	printf("scopes: %d\n", Scopes());
	printf("recursion: %d %d\n", Fact(10), Fib(30));
	IntFunc f=&Twice;
	int x=Apply(f, 20);
	f=&Plus7;
	x=x+Apply(f, x);
	printf("function pointers: %d\n", x);
	return 0;
}
