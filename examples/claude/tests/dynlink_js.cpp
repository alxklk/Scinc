// dynlink_js.cpp - [[scinc::dynlink]] functions in the JS backend, taken
// from dynlink_js.js: every argument and result kind, a struct by value and
// as a result, a library's own state and init(), and a function that
// suspends the page. Each line prints ok or FAIL. See dynlink_js.md.
//
//   cd examples/claude/tests
//   Scinc -js dynlink_js.cpp && node dynlink_js.cpp.js
//   then open dynlink_js.cpp.html
//
// There is no dynlink_js.so: with the VM the program only says so.

#include <stdio.h>

#ifdef __JS__

#define JSLIB(name) [[scinc::dynlink("dynlink_js", #name)]]

struct Vec
{
	int tag;
	float x;
	float y;
};

typedef __native__<8> Handle;

JSLIB(Add)      int Add(int a, int b);
JSLIB(Mix)      float Mix(float a, float b, float t);
JSLIB(Upper)    char Upper(char c);
JSLIB(Greet)    int Greet(const char* name, char* out, int size);
JSLIB(Fill)     void Fill(int* a, int n, int v);
JSLIB(Scale)    Vec Scale(Vec v, float k);
JSLIB(Open)     Handle Open(int value);
JSLIB(Get)      int Get(Handle h);
JSLIB(Counter)  int Counter();
JSLIB(InitDone) int InitDone();
JSLIB(Sleep)    int Sleep(int ms);

int failed=0;

int Same(const char* a, const char* b)
{
	int i=0;
	while(a[i]&&(a[i]==b[i]))i++;
	return a[i]==b[i];
}

void Check(int ok, const char* what)
{
	if(ok)
		printf("ok   %s\n", what);
	else
	{
		printf("FAIL %s\n", what);
		failed++;
	}
}

int main()
{
	Check(InitDone()==1, "init() ran before main");
	Check(Add(40, 2)==42, "int arguments and result");
	Check(Add(-7, 3)==-4, "negative int");
	float m=Mix(1, 3, .25);
	Check((m>1.4999)&&(m<1.5001), "float arguments and result");
	char q='q';   // a variable: char literals as arguments don't compile yet
	char Q='Q';
	Check(Upper(q)==Q, "char argument and result");

	char buf[32];
	int n=Greet("Scinc", buf, 32);
	int same=Same(buf, "Hello, Scinc!");
	Check((n==13)&&same, "string in, string out");
	n=Greet("Scinc", buf, 6);
	same=Same(buf, "Hello");
	Check((n==13)&&same, "string out cut to the buffer");

	int a[5];
	for(int i=0;i<5;i++)a[i]=0;
	Fill(&a[1], 3, 7);
	Check((a[0]==0)&&(a[1]==7)&&(a[2]==7)&&(a[3]==7)&&(a[4]==0), "int* into an array");

	Vec v;
	v.tag=5;v.x=1.5;v.y=-2;
	Vec r=Scale(v, 2);
	Check((r.tag==6)&&(r.x==3)&&(r.y==-4), "struct by value and as result");
	Check((v.tag==5)&&(v.x==1.5), "struct argument is a copy");

	Handle h1=Open(11);
	Handle h2=Open(22);
	Check((Get(h1)==11)&&(Get(h2)==22), "__native__<8> handles");

	int c1=Counter();
	int c2=Counter();
	Check(c2==c1+1, "library keeps its own state");

	// in a page Sleep suspends the program and is called again on resume:
	// the calls around it must run once each
	int before=Counter();
	int slept=Sleep(100);
	int after=Counter();
	Check(after==before+1, "nothing runs twice around a suspending call");
	printf("     Sleep returned %i (1 in a page, 0 under Node)\n", slept);

	if(failed)
		printf("%i FAILED\n", failed);
	else
		printf("all passed\n");
	return failed;
}

#else

int main()
{
	printf("dynlink_js.cpp tests the JS backend: Scinc -js dynlink_js.cpp\n");
	return 0;
}

#endif
