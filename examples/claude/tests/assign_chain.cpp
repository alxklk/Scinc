// Assignments grouped from the right, and assignments inside ?: (see
// assign_chain.md). Scinc used to give compound assignments (+=, -=, ...) a
// higher priority than = and ?:, and most of them grouped from the left, so
// w+=u-=7 was (w+=u)-=7 and y+=x?10:20 was (y+=x)?10:20. An assignment in the
// middle of ?: was split wrongly too. The VM, Node and g++ print the
// same.
#include <stdio.h>

int f(int v)
{
	return v*10;
}

int main()
{
	// chains of assignments: from the right
	int w=0;
	int u=9;
	w+=u-=7;
	printf("1: %d %d\n", w, u);
	int a=1;
	int b=2;
	int c=3;
	a*=b+=c;
	printf("2: %d %d %d\n", a, b, c);
	a=1;
	b=2;
	b+=a=5;
	printf("3: %d %d\n", a, b);
	a=1;
	b=3;
	a<<=b+=1;
	printf("4: %d %d\n", a, b);
	a=10;
	b=2;
	c=0;
	a=b+=c=3;
	printf("5: %d %d %d\n", a, b, c);
	a=1;
	b=1;
	c=1;
	a+=b+=c+=1;
	printf("6: %d %d %d\n", a, b, c);
	a=7;
	b=3;
	c=2;
	a%=b|=c;
	printf("7: %d %d\n", a, b);
	float g=1.5;
	float h=2.0;
	g*=h+=1.0;
	printf("8: %.2f %.2f\n", g, h);

	// a compound assignment takes the whole ?: on its right
	int x=1;
	int y=5;
	y+=x ? 10 : 20;
	w=0;
	w+=!x ? 100 : 7;
	g=1.5;
	g*=x ? 2.0 : 3.0;
	printf("9: %d %d %.2f\n", y, w, g);

	// assignments in the middle and at the end of ?:
	y=0;
	x ? y=4 : y;
	printf("10: %d\n", y);
	y=0;
	x ? y+=4 : y;
	printf("11: %d\n", y);
	x=0;
	y=0;
	int z=0;
	x ? y=1 : z=2;
	printf("12: %d %d\n", y, z);
	x=1;
	y=0;
	z=x ? y+=3 : 7;
	printf("13: %d %d\n", y, z);
	y=0;
	z=x ? y=2, y+3 : 9;
	printf("14: %d %d\n", y, z);
	y=0;
	z=x ? (y=2, y+1) : 9;
	printf("15: %d %d\n", y, z);

	// nested ?:, and ?: inside [] and ()
	x=0;
	z=x ? 1 : x ? 2 : 3;
	printf("16: %d\n", z);
	x=1;
	y=1;
	z=x ? y ? 4 : 5 : 6;
	printf("17: %d\n", z);
	int arr[3]={1, 2, 3};
	z=arr[x ? 2 : 0]+(x ? 10 : 20);
	printf("18: %d\n", z);
	z=f(x ? 3 : 4)+(x>0 ? 1 : 2);
	printf("19: %d\n", z);
	// a comma after ?: ends it
	z=x ? 1 : 2, w=50;
	printf("20: %d %d\n", z, w);
	return 0;
}
