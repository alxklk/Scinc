// An int literal next to a float: converted when compiling, not by I2F at
// run time. f*10, g-1, f+=2, f>10, 3*f, x/2 read a float constant (or
// become FMULC/FDIVC); `Scinc -norun -list-asm int_const_float.cpp` shows
// no I2F of a constant. Prints the same as g++ (float variables are double
// in Scinc: double here).
//
//   cd examples/claude/tests && Scinc int_const_float.cpp
//   g++ -o /tmp/icf int_const_float.cpp && /tmp/icf
#include <stdio.h>

int fails=0;
int checks=0;

void Check(int n, double got, double want)
{
	checks++;
	if(got!=want)
	{
		fails++;
		printf("%d: %.17g, want %.17g WRONG\n", n, got, want);
	}
}

double Half(double x){ return x/2; }
double Scale(double x){ return 3*x-1; }

const int K=12;

int main()
{
	double f=3;
	double g=f*10+7;
	Check(1, g, 37);
	g=g-1;
	Check(2, g, 36);
	f+=2;
	Check(3, f, 5);
	f-=7;
	Check(4, f, -2);
	f*=-4;
	Check(5, f, 8);
	f/=16;
	Check(6, f, 0.5);
	Check(7, 1-f, 0.5);
	Check(8, 10/f, 20);
	Check(9, 3*f+2*g, 73.5);
	// compares, both ways round
	int n=0;
	if(f>0) n++;
	if(f<1) n++;
	if(1>f) n++;
	if(0<f) n++;
	if(f>=0) n++;
	if(f<=0) n=100;
	if(f==0) n=100;
	if(f!=0) n++;
	Check(10, n, 6);
	// a loop on a float against an int limit
	double y=1;
	int steps=0;
	while(y<100)
	{
		y=y*2+1;
		steps++;
	}
	Check(11, y, 127);
	Check(12, steps, 6);
	// inlined functions
	Check(13, Half(9), 4.5);
	Check(14, Scale(f), 0.5);
	// ?: with an int branch, a named constant, large and negative values
	double c=f>1 ? 2 : g;
	Check(15, c, 36);
	Check(16, f*K, 6);
	Check(17, f+2147483647, 2147483647.5);
	Check(18, f-2147483647, -2147483646.5);
	Check(19, f*-1, -0.5);
	Check(20, -3+f, -2.5);
	// an int variable still converts at run time
	int i=7;
	Check(21, i*2.5, 17.5);
	Check(22, i/2+f, 3.5);
	if(fails==0)
		printf("all ok (%d checks)\n", checks);
	return fails;
}
