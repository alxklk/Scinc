// ptr_member_store.cpp - storing an address (&x, &array[i], a function's
// address) into a struct field or array element reached through an index
// or a pointer. Until 2026-12-07, with optimization, the address was written
// over the temporary holding the field's address instead of into the field,
// so v[j].p=&pool[j*16] in a loop left every v[j].p unchanged, and writes
// through them went to stray memory. See ptr_member_store.md.
//
//   cd examples/claude/tests && Scinc ptr_member_store.cpp
//   g++ -o /tmp/pms ptr_member_store.cpp && /tmp/pms

#include <stdio.h>

float pool[64];
int ints[8];

struct V
{
	float* p;
	int k;
};

int Twice(int x)
{
	return x*2;
}

int Square(int x)
{
	return x*x;
}

typedef int(*IntFunc)(int v);

struct Op
{
	IntFunc f;
	int* target;
};

V v[4];
Op ops[2];

void Clear()
{
	for(int i=0;i<64;i++)
		pool[i]=0;
	for(int i=0;i<8;i++)
		ints[i]=0;
}

void Show(const char* title)
{
	printf("%s:", title);
	for(int i=0;i<64;i++)
		if(pool[i]!=0)
			printf(" [%d]=%g", i, pool[i]);
	for(int i=0;i<8;i++)
		if(ints[i]!=0)
			printf(" i[%d]=%d", i, ints[i]);
	printf("\n");
	Clear();
}

int main()
{
	Clear();
	// the reported case
	for(int j=0;j<4;j++)
		v[j].p=&pool[j*16];
	for(int j=0;j<4;j++)
		v[j].p[3]=j+1;
	Show("loop store, loop write");
	for(int k=0;k<4;k++)
		v[k].p[k]=10+k;
	Show("index k");
	// variable and constant indexes, a local array of structs
	int j=2;
	v[j].p=&pool[5];
	v[j].p[1]=7;
	V lv[3];
	for(int i=0;i<3;i++)
		lv[i].p=&pool[40+i*2];
	for(int i=0;i<3;i++)
		*lv[i].p=20+i;
	Show("local array");
	// through a pointer to the struct
	V* pv=&v[1];
	pv->p=&pool[60];
	pv->p[1]=30;
	Show("through ->");
	// address of a plain variable, and of a pointer's target
	float x=0;
	v[3].p=&x;
	*v[3].p=4.5;
	printf("x: %g\n", x);
	float* q=&pool[10];
	v[0].p=&q[2];
	v[0].p[0]=8;
	Show("&q[2]");
	// a plain local pointer still gets the address directly
	float* r;
	r=&pool[22];
	*r=9;
	Show("local pointer");
	// function addresses and int pointers in struct-array elements
	for(int i=0;i<2;i++)
	{
		ops[i].f=i==0 ? &Twice : &Square;
		ops[i].target=&ints[i*3];
	}
	ops[1].f=&Square;
	for(int i=0;i<2;i++)
		*ops[i].target=ops[i].f(5+i);
	Show("function pointers");
	return 0;
}
