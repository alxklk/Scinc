// Values the compiler doesn't copy out: postfix ++/-- and compound
// assignments used as statements, in the step of "for", or on the left of a
// comma (see unused_values.md). Each line prints values from forms where the
// value is not used next to forms where it is, which must keep the old value
// (postfix) or the new one (compound). The VM, Node and g++ print the
// same. Chained compound assignments (a+=b-=c) are left out: Scinc gets
// them wrong with and without this change (see unused_values.md). Commas
// with a value or of three parts have their own test, comma.cpp.
#include <stdio.h>

struct Acc
{
	int n;
	float sum;
};

int twice(int x)
{
	return x*2;
}

int main()
{
	// statements: value not used
	int a=5;
	a++;
	a--;
	a++;
	a+=10;
	a-=3;
	a*=2;
	a/=3;
	a%=7;
	a<<=4;
	a>>=1;
	a&=0xff;
	a|=0x100;
	a^=0x55;
	printf("int statements: %d\n", a);

	float f=1.5;
	f++;
	f--;
	f++;
	f+=2.25;
	f-=0.5;
	f*=4.0;
	f/=2.0;
	printf("float statements: %.4f\n", f);

	// values used: postfix gives the old value, compound the new one
	int b=10;
	int c=b++;
	int d=b--;
	int e=(b+=5);
	int g=(b*=2)+1;
	printf("used: %d %d %d %d %d\n", b, c, d, e, g);
	float h=2.0;
	float h1=h++;
	float h2=(h*=3.0);
	printf("used float: %.2f %.2f %.2f\n", h, h1, h2);

	// in arguments, conditions and indexes the value is used
	int arr[6]={1, 2, 3, 4, 5, 6};
	int i=0;
	arr[i++]=100;
	arr[i++]+=20;
	int t=twice(i++);
	int n=3;
	int loops=0;
	while(n--)
		loops++;
	int k=0;
	if((k+=4)>3)
		k++;
	printf("used inside: %d %d %d %d %d %d %d %d\n", arr[0], arr[1], arr[2], i, t, n, loops, k);

	// pointers
	int* p=arr;
	p++;
	p++, p++;
	*p++=7;
	p--;
	int* q=p++;
	printf("pointers: %d %d %d\n", arr[3], *p, *q);

	// struct members, through . and ->
	Acc acc;
	acc.n=0;
	acc.sum=0;
	Acc* pa=&acc;
	for(int j=0;j<10;j++)
	{
		acc.n++;
		pa->n+=2;
		acc.sum+=0.5;
		pa->sum*=1.5;
	}
	printf("struct: %d %.4f\n", acc.n, acc.sum);

	// for steps and commas
	int s=0;
	int x;
	int y;
	for(x=0, y=10; x<y; x++, y--)
		s+=x*y;
	int u=100;
	u++, u-=7;
	x--, y+=3;
	printf("for and commas: %d %d %d %d\n", s, x, y, u);

	// a long loop: the case this is for
	int sum=0;
	for(int m=0;m<100000;m++)
		sum+=m^(m>>3);
	printf("loop: %d\n", sum);
	return 0;
}
