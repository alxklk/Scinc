// Overloads that differ only in parameter types (TODOFIX #51)
#include <stdio.h>

int F(int a){ return 1; }
int F(double a){ return 2; }
int F(char a){ return 3; }
int F(unsigned char a){ return 4; }

// declared first, defined later
int H(int a);
int H(char a);

int K(int a, double b){ return 10; }
int K(double a, int b){ return 20; }

// only int and double: a char goes to int (promotion beats conversion)
int P(int a){ return 1; }
int P(double a){ return 2; }

// pointers
int Q(int* p){ return 1; }
int Q(char* p){ return 2; }
int Q(double* p){ return 3; }

// by reference
void Twice(int& a){ a*=2; }
void Twice(double& a){ a*=2.5; }

struct V
{
	int x;
	int Set(int v){ x=v; return 1; }
	int Set(double v){ x=(int)(v*10); return 2; }
	int Set(char v){ x=v+1000; return 3; }
};

// overload chosen inside an overload
double Mag(double v){ return v<0?-v:v; }
int Mag(int v){ return v<0?-v:v; }

// recursion inside an overload: R(n-1) is R(int), not R(double)
double R(double x){ return x*0.5; }
int R(int n){ return n<=0 ? 0 : n + R(n-1); }

int main()
{
	char c='x';
	unsigned char u=200;
	int i=5;
	double d=1.5;
	printf("F: %d %d %d %d %d %d\n",F(i),F(d),F(c),F(u),F(7),F(2.5));
	printf("F expr: %d %d %d\n",F(c+1),F(i*d),F((char)i));
	printf("H: %d %d\n",H(i),H(c));
	printf("K: %d %d\n",K(1,2.0),K(1.0,2));
	printf("P: %d %d %d\n",P(c),P(u),P(3.0));
	int ia[3]; char ca[3]; double da[3];
	printf("Q: %d %d %d %d\n",Q(ia),Q(ca),Q(da),Q(&ia[1]));
	int ti=3; double td=2.0;
	Twice(ti); Twice(td);
	printf("Twice: %d %.2f\n",ti,td);
	V v;
	int r1=v.Set(4);   int x1=v.x;
	int r2=v.Set(0.7); int x2=v.x;
	int r3=v.Set('a'); int x3=v.x;
	printf("V: %d %d  %d %d  %d %d\n",r1,x1,r2,x2,r3,x3);
	printf("Mag: %d %.2f\n",Mag(-4),Mag(-2.25));
	printf("R: %d %.2f\n",R(4),R(3.0));
	return 0;
}

int H(int a){ return 100; }
int H(char a){ return 200; }
