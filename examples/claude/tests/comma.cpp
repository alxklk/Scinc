// The comma operator: "a, b" does a, then b, and its value is b's. Scinc
// used to give a comma no value (v=(u++, u) left v at 0) and stopped with an
// internal error on three parts (a, b, c). See comma.md. The VM,
// Node and g++ print the same.
#include <stdio.h>

int f(int x)
{
	return x*3;
}

int main()
{
	// the value is the right side's
	int u=3;
	int v=(u++, u);
	// three parts: (x++, y++), x+y
	int x=1;
	int y=2;
	int z=(x++, y++, x+y);
	// as a statement, three parts
	u++, u++, x++;
	// assignments inside, each sees the one before
	int a=0;
	int b=0;
	int c=(a=5, b=a*2, a+b);
	// a float value
	float g=(a++, 2.5);
	// in an argument through a variable, and in an index
	int t=(a++, a);
	int h=f(t);
	int arr[3]={10, 20, 30};
	int k=arr[(a=1, a+1)];
	// the steps of "for"
	int s=0;
	int i;
	int j;
	for(i=0, j=5; i<j; i++, j--)
		s+=i+j;
	printf("%d %d %d %d %d %d %d %d %.2f %d %d %d %d\n", u, v, x, y, z, a, b, c, g, t, h, k, s);
	return 0;
}
