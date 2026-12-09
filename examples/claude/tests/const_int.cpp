// const_int.cpp - "const int N=4;" as a named constant (TODOFIX #19), and
// "const" in the places where Scinc still ignores it
#include <stdio.h>

const int N=4;
const int M=N*2+1;                 // from another constant
const int P=2, Q=P+3;              // two in one declaration
const bool VERBOSE=true;           // bool is int
const int Neg=-N;

int glob[N];
int grid[N][M];

struct Box
{
	int v[N];                      // a member array sized by a constant
	int n;
	int Count() const { return n; }  // const member function: ignored
};

int Sum(const int* a, int n)       // const pointer parameter: ignored
{
	int s=0;
	for(int i=0;i<n;i++)s+=a[i];
	return s;
}

int Twice(const int& x)            // const reference parameter
{
	return x*2;
}

float Half(const float& x)
{
	return x/2;
}

int Size(const char* s)
{
	int n=0;
	while(s[n]!=0)n++;
	return n;
}

int Next(int k)
{
	return k+1;
}

int Kind(int k)
{
	switch(k)
	{
		case N: return 100;
		case Q: return 200;
		case -1: return 300;
		case 'a'+1: return 400;
		case (N+Q)*2: return 500;
	}
	return 0;
}

int main()
{
	for(int i=0;i<N;i++)glob[i]=i+1;
	printf("%d %d %d %d %d\n",N,M,P,Q,Neg);
	printf("glob %d, sizeof %d\n",Sum(glob,N),(int)(sizeof(glob)/sizeof(int)));

	grid[N-1][M-1]=7;
	printf("grid %d, rows %d\n",grid[3][8],(int)(sizeof(grid)/(M*sizeof(int))));

	// a local constant shadows the global one
	const int N=3;
	int loc[N*2];
	for(int i=0;i<N*2;i++)loc[i]=i;
	printf("local N %d, loc %d\n",N,Sum(loc,N*2));

	// set at run time: an ordinary variable, as before
	int k=5;
	const int R=Next(k);
	const int S=k*2;
	printf("R %d S %d\n",R,S);

	// constants passed by value and by const reference
	printf("Twice %d %d %d\n",Twice(M),Twice(4),Twice(k));
	printf("Half %g %g\n",Half(3),Half(5.0));

	Box b;
	b.n=sizeof(Box)/sizeof(int)-1;     // v[N] and n
	printf("Box %d\n",b.Count());

	const char* name="constant";
	const char text[4]={'a','b','c',0};
	const float pi=3.25;
	printf("%s %d %s %g\n",name,Size(name),text,pi);

	if(VERBOSE)printf("verbose\n");
	printf("Kind %d %d %d %d %d %d\n",Kind(4),Kind(5),Kind(6),Kind(-1),Kind('b'),Kind(18));

	int sum=0;
	for(int i=0;i<3;i++)
	{
		const int step=i*10;       // not constant: a new value each time
		sum+=step;
	}
	printf("sum %d\n",sum);
	return 0;
}
