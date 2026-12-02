#include <stdio.h>

// Short-circuit evaluation of && and ||:
// the right operand is evaluated only when the left one
// does not decide the result.
//   A && B : B is evaluated only if A is true
//   A || B : B is evaluated only if A is false
// The result is always 0 or 1.

int calls=0;

// Prints its name, so the output shows which operands were evaluated
int T(const char* name, int value)
{
	calls++;
	printf("%s ", name);
	return value;
}

int check_order()
{
	printf("-- evaluation order\n");
	int r=0;
	r=T("a",0)&&T("b",1); printf("=> %i\n", r);   // a
	r=T("a",1)&&T("b",0); printf("=> %i\n", r);   // a b
	r=T("a",1)||T("b",0); printf("=> %i\n", r);   // a
	r=T("a",0)||T("b",1); printf("=> %i\n", r);   // a b
	// && binds tighter than ||: (a&&b)||(c&&d)
	r=T("a",0)&&T("b",1)||T("c",1)&&T("d",1); printf("=> %i\n", r);   // a c d
	r=T("a",1)||T("b",1)&&T("c",1); printf("=> %i\n", r);   // a
	return 0;
}

int check_values()
{
	printf("-- results are 0 or 1\n");
	int x=42;
	int z=0;
	printf("%i %i %i %i\n", x&&x, x||z, z||z, z&&x);
	float f=0.25;
	float g=0;
	printf("%i %i %i\n", f&&x, g||z, f&&g);
	// constant operands are folded at compile time
	printf("%i %i %i %i\n", 5&&7, 0||-3, 1&&0, 0||0);
	return 0;
}

int arr[4];

int check_guards()
{
	printf("-- guards\n");
	for(int i=0;i<4;i++)
		arr[i]=i*10;

	// bounds guard: arr[i] is not read when i is out of range
	int i=100000;
	if((i<4)&&(arr[i]==0))
		printf("found\n");
	else
		printf("index %i is out of range, arr[i] not read\n", i);

	// null pointer guard
	char* p=0;
	if(p&&p[0]=='x')
		printf("p starts with x\n");
	else
		printf("p is null, p[0] not read\n");

	// string scan: stops at the terminator or at a stop character
	char s[16];
	s[0]='h'; s[1]='e'; s[2]='l'; s[3]='l'; s[4]='o'; s[5]=0;
	int len=0;
	while(s[len]&&s[len]!='l')
		len++;
	printf("chars before 'l': %i\n", len);

	// loop condition with two limits
	int n=0;
	for(int k=0;(k<100)&&(arr[k%4]<30);k++)
		n++;
	printf("loop steps: %i\n", n);
	return 0;
}

int counter=0;
int Next()
{
	counter++;
	return counter;
}

int check_side_effects()
{
	printf("-- side effects\n");
	counter=0;
	int ok=0;
	// Next() runs only while ok is 0
	for(int i=0;i<5;i++)
		ok=ok||(Next()>=3);
	printf("ok=%i, Next() called %i times\n", ok, counter);

	// the left operand may be the assignment target
	int x=3;
	x=x&&(Next()>0);
	printf("x=%i\n", x);
	return 0;
}

int main()
{
	check_order();
	check_values();
	check_guards();
	check_side_effects();
	printf("T() called %i times\n", calls);
	return 0;
}
