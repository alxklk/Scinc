// globals_zero.cpp - globals without an initializer start as 0, as in C.
// Until 2026-12-07 Scinc filled them with 0x12 bytes, so an int read
// 303174162 (0x12121212), a pointer 0x12121212 and a double a tiny number.
// See globals_zero.md.
//
//   cd examples/claude/tests && Scinc globals_zero.cpp
//   g++ -o /tmp/gz globals_zero.cpp && /tmp/gz

#include <stdio.h>

struct Node
{
	int id;
	Node* next;
	double weight;
	char name[8];
};

int counter;
double total;
char flag;
char text[16];
int big[100000];
double grid[64*64];
Node nodes[10];
int initialised=7;
int after;

int CountNonZero()
{
	int n=0;
	for(int i=0;i<100000;i++)
		if(big[i]!=0)
			n++;
	for(int i=0;i<64*64;i++)
		if(grid[i]!=0)
			n++;
	for(int i=0;i<16;i++)
		if(text[i]!=0)
			n++;
	return n;
}

int main()
{
	printf("scalars: %d %g %d\n", counter, total, flag);
	printf("text: [%s]\n", text);
	printf("arrays: big[0]=%d big[99999]=%d grid[4095]=%g\n", big[0], big[99999], grid[4095]);
	printf("non-zero elements: %d\n", CountNonZero());
	int zeroed=0;
	for(int i=0;i<10;i++)
		if(nodes[i].id==0&&nodes[i].weight==0&&nodes[i].name[0]==0)
			zeroed++;
	printf("zeroed structs: %d of 10\n", zeroed);
	printf("initialised: %d, after it: %d\n", initialised, after);
	// a counter used without setting it first
	for(int i=0;i<5;i++)
		counter=counter+i;
	printf("counter: %d\n", counter);
	return 0;
}
