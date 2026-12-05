// Calls in the JS backend: each Scinc function is a JS function, and a call
// is a JS call when it can be (see js_calls.md). This prints checksums of
// calls that take the other ways: recursion deeper than the JS calls may
// nest, a callee that runs long enough to return to the runtime on the way,
// calls through pointers, mutual recursion, and a wait inside a callee. The
// VM, Node, the page and g++ print the same.
#include <stdio.h>

#ifndef __SCINC__
void Wait(double sec){} // a Scinc native: the page stops there for a while
#endif

int depth_sum(int n)
{
	if(n==0)
		return 0;
	return (n&7)+depth_sum(n-1);
}

int is_even(int n);

int is_odd(int n)
{
	if(n==0)
		return 0;
	return is_even(n-1);
}

int is_even(int n)
{
	if(n==0)
		return 1;
	return is_odd(n-1);
}

// a long loop in a callee: it uses up its jump budget inside the call
int long_loop(int n)
{
	int s=0;
	for(int i=0;i<n;i++)
		s=(s*31+i)&0xffffff;
	return s;
}

int middle(int n)
{
	int a=long_loop(n);
	int b=long_loop(n/2);
	return a^b;
}

int twice(int x)
{
	return x*2;
}

int plus3(int x)
{
	return x+3;
}

typedef int(*IntFunc)(int x);

int apply(IntFunc f, int x, int times)
{
	for(int i=0;i<times;i++)
		x=f(x)&0xffff;
	return x;
}

int fib(int n)
{
	if(n<2)
		return n;
	return fib(n-1)+fib(n-2);
}

// In the page, Wait stops the program and the page resumes it later: the
// JS calls on the way are left, and the callers' values must still be there.
int pause_sum(int n)
{
	int s=0;
	for(int i=0;i<n;i++)
	{
		s+=i*i;
		if(i==n/2)
			Wait(0.001);
	}
	return s;
}

int waits_in_callee(int n)
{
	int a=n*3;
	int b=n+7;
	int c=pause_sum(n);
	return a*1000+b*10+c;
}

int main()
{
	printf("depth 500: %d\n", depth_sum(500));
	printf("depth 3000: %d\n", depth_sum(3000));
	printf("depth 5000: %d\n", depth_sum(5000));
	printf("even 2001: %d, odd 2001: %d\n", is_even(2001), is_odd(2001));
	printf("long loop: %d\n", middle(3000000));
	int s=0;
	for(int i=0;i<1000;i++)
		s=(s+middle(i*37))&0xffffff;
	printf("many calls with loops: %d\n", s);
	printf("pointers: %d %d\n", apply(&twice, 1, 20), apply(&plus3, 5, 100000));
	printf("fib 25: %d\n", fib(25));
	int w=0;
	for(int i=1;i<=3;i++)
		w=w*7+waits_in_callee(i*10);
	printf("waits: %d\n", w);
	return 0;
}
