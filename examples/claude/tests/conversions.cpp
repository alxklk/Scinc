// conversions.cpp - implicit conversions between int, char, float and
// function pointers (TODOFIX #24): float+=int and int+=float, a char
// returned from an int function (return s[i]), an int literal for a char
// parameter (F('d'), F(65)), 0 for a pointer parameter, char <-> float, a
// function name for a function pointer (Fn f=Sq;). Each was refused until
// 2026-12-08. Also "c+=1" on a char, which compiled but left c unchanged.
// See conversions.md.
//
//   cd examples/claude/tests && Scinc conversions.cpp
//   g++ -o /tmp/cv conversions.cpp && /tmp/cv

#include <stdio.h>

int G(char* s, int i){ return s[i]; }
int GC(char c){ return c; }
char Next(int x){ return 65+x; }
char Lit(){ return 66; }
float H(int x){ return x; }
int HF(float x){ return x; }
char CF(float x){ return x; }
float FC(char c){ return c; }
int IsNull(char* s){ return s ? 0 : 1; }
int Pick(int x){ return 1; }
int Pick(char* s){ return 2; }
char Echo(char c){ return c; }
float Half(float x){ return x/2; }
int Sq(int x){ return x*x; }
int Tw(int x){ return 2*x; }
typedef int(*Fn)(int);
int Ap(Fn f, int v){ return f(v); }
Fn gf=Sq;

struct B
{
	int n;
	int Count(int* p){ return p ? n : -1; }
};

int main()
{
	// compound assignment, float and int
	float f=1.5;
	int i=2;
	f+=i; f-=1; f*=i; f/=4;
	printf("float op= int: %g\n", f);
	int j=7;
	j+=f; j-=0.5; j*=1.5; j/=2.0;
	printf("int op= float: %d\n", j);
	int k=1;
	k+=-0.5;
	printf("int += -0.5: %d\n", k);
	float g=(f+=1);
	printf("value: %g %g\n", g, f);

	// compound assignment to a char (was silently skipped)
	char c=1;
	c+=1;
	char d=10;
	d-=3; d*=2;
	char s[3];
	s[0]=5;
	s[0]+=1;
	char e=100;
	e+=1.5;
	printf("char op=: %d %d %d %d\n", c, d, s[0], e);

	// return values
	printf("return char& as int: %d\n", G("AB", 1));
	printf("return char as int: %d\n", GC('x'));
	printf("return int as char: %c %c\n", Next(2), Lit());
	printf("return int/float: %g %d\n", H(3), HF(3.7));
	printf("return float/char: %c %g\n", CF(67.9), FC('a'));

	// arguments
	int x=68;
	float y=69.5;
	char z=4;
	printf("char params: %c %c %c %c\n", Echo(100), Echo(0x41), Echo(x), Echo(y));
	printf("float params: %g %g %g\n", Half(x), Half(z), Half('d'));
	printf("0 as pointer: %d %d\n", IsNull(0), IsNull("a"));
	printf("overload: %d %d\n", Pick(0), Pick("s"));
	B b;
	b.n=5;
	printf("method: %d\n", b.Count(0));

	// assignment char <-> float
	char ch=65;
	float fc=ch;
	float fv=66.7;
	char cv=fv;
	cv=fv+1;
	fc=fc+ch;
	printf("char/float assign: %g %c\n", fc, cv);

	// a function name for a function pointer
	Fn f1=Sq;
	Fn f2;
	f2=Tw;
	printf("function pointers: %d %d %d %d %d\n", f1(3), f2(3), gf(4), Ap(Sq,5), Ap(&Tw,5));
	return 0;
}
