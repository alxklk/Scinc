// const_float.cpp - "const float H=0.5;" and "const double" as named
// constants, as const_int.cpp does for int
#include <stdio.h>
#include <math.h>

const double PI=3.14159265358979;
const double TWO_PI=PI*2;          // from another constant
const float H=0.5, Q=H/2;          // two in one declaration
const int N=4;
const float FN=N;                  // an int constant into a float one
const double THIRD=1/3.0;

float Half(const float& x)         // const reference parameter
{
	return x/2;
}

int Trunc(int x)                   // an int parameter: the float constant converts
{
	return x;
}

float Area(float r)
{
	return PI*r*r;
}

int main()
{
	printf("%.10f %.10f %g %g %g %.10f\n",PI,TWO_PI,H,Q,FN,THIRD);

	// in expressions, mixed with ints
	float a=N*H+Q;
	int k=H*10;
	int steps=TWO_PI/H;
	printf("%g %d %d\n",a,k,steps);

	// passed by value, by const reference, to an int parameter, to a native
	printf("%g %g %d %.6f\n",Area(2),Half(H),Trunc(PI),sin(PI/2));

	// a local constant shadows the global one
	const float H=0.25;
	printf("local H %g, H*N %g\n",H,H*N);

	// set at run time: an ordinary variable, as before
	float r=1.5;
	const float R2=r*r;
	printf("R2 %g\n",R2);

	float sum=0;
	for(int i=0;i<4;i++)
	{
		const float step=i*Q;      // not constant: a new value each time
		sum+=step;
	}
	printf("sum %g\n",sum);
	return 0;
}
