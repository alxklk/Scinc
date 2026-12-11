// Default argument values (TODOFIX #71)
#include <stdio.h>

const int N=4;
enum Mode { SLOW, FAST=7 };

int Sum(int a, int b=2, int c=N*10){ return a*100+b*10+c; }
double Scale(double x, double k=0.5){ return x*k; }
int Neg(int a=-3){ return a; }
int Code(char c='x', unsigned char u=200){ return c*1000+u; }
const char* Name(const char* s="none"){ return s; }
int IsNull(int* p=0){ return p==0; }
int Speed(int m=FAST){ return m; }
int Trunc(int a=2.7){ return a; }
int Ref(const int& r=11){ return r*2; }
void Show(const char* what, int n=1){ printf("show %s %d\n",what,n); }

// declared with defaults, defined after main
int Later(int a, int b=5, int c=6);

// with an overload: G(3) is G(int,int) with b=1, G(2.5) is G(double)
int G(double x){ return 100; }
int G(int a, int b=1){ return a+b; }

// recursion using a default
int Count(int n, int acc=0){ return n==0 ? acc : Count(n-1, acc+n); }

struct Acc
{
	int total;
	void Add(int v=1, int times=1){ total+=v*times; }
	int Get(int bias=0){ return total+bias; }
};

int main()
{
	printf("Sum: %d %d %d\n", Sum(1), Sum(1,3), Sum(1,3,5));
	printf("Scale: %.2f %.2f\n", Scale(3.0), Scale(3.0,2.0));
	printf("Neg: %d %d\n", Neg(), Neg(9));
	printf("Code: %d %d %d\n", Code(), Code('a'), Code('a',7));
	printf("Name: %s %s\n", Name(), Name("given"));
	int v=1;
	printf("IsNull: %d %d\n", IsNull(), IsNull(&v));
	printf("Speed: %d %d\n", Speed(), Speed(SLOW));
	printf("Trunc: %d\n", Trunc());
	printf("Ref: %d %d\n", Ref(), Ref(v));
	Show("a");
	Show("b",4);
	printf("Later: %d %d %d\n", Later(1), Later(1,2), Later(1,2,3));
	printf("G: %d %d %d\n", G(3), G(2.5), G(3,4));
	printf("Count: %d %d\n", Count(4), Count(4,100));
	Acc a;
	a.total=0;
	a.Add();
	a.Add(5);
	a.Add(2,3);
	printf("Acc: %d %d\n", a.Get(), a.Get(1000));
	return 0;
}

int Later(int a, int b, int c){ return a*100+b*10+c; }
