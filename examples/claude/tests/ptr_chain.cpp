// ptr_chain.cpp - declarations with more than one level of indirection:
// int** pp, char** argv, int*& r, char* a[] parameters, int m[2][3],
// typedef int** T, typedef int row[3], sizeof(char**). Until 2026-12-07
// each needed an intermediate typedef (typedef char* pchar; pchar* argv).
// Also '->' through a reference (arr[i]->v, pp[0]->v, a->next->v), which
// read and wrote the wrong memory. See ptr_chain.md.
//
//   cd examples/claude/tests && Scinc ptr_chain.cpp
//   g++ -o /tmp/pc ptr_chain.cpp && /tmp/pc

#include <stdio.h>

struct Node
{
	int v;
	Node* next;
	int Twice() { return v*2; }
};

struct Holder
{
	int** pp;
	char* names[2];
	int grid[2][3];
};

typedef int** IntPP;
typedef int Row[3];

int gx=3;
int* gp=&gx;
int** gpp;
int gm[3][4];

int Count(char** v)
{
	int n=0;
	while(v[n])
		n++;
	return n;
}

int SumFirst(int* a[], int n)
{
	int s=0;
	for(int i=0;i<n;i++)
		s+=a[i][0];
	return s;
}

void Point(int*& r, int* to)
{
	r=to;
}

int** Self(int** p)
{
	return p;
}

int main(int argc, char** argv)
{
	// main's argv as char**
	printf("argv: %d %d\n", argc, Count(argv)==argc ? 1 : 0);

	// pointer to pointer, and three levels
	int x=5;
	int* p=&x;
	int** pp=&p;
	int*** ppp=&pp;
	printf("pp: %d %d %d %d\n", pp[0][0], **pp, ppp[0][0][0], ***ppp);
	**pp=6;
	printf("store through pp: %d\n", x);
	printf("returned: %d\n", Self(pp)[0][0]);

	// char** parameter, char* a[] parameter
	char* words[4];
	words[0]="one";
	words[1]="two";
	words[2]="three";
	words[3]=0;
	printf("char**: %d %s %c\n", Count(words), words[2], words[1][1]);
	int y=7;
	int* ptrs[2];
	ptrs[0]=&x;
	ptrs[1]=&y;
	printf("int* a[]: %d\n", SumFirst(ptrs, 2));

	// reference to a pointer
	int* r=0;
	Point(r, &y);
	printf("int*&: %d\n", *r);

	// global
	gpp=&gp;
	printf("global int**: %d\n", gpp[0][0]);

	// struct fields
	Holder h;
	h.pp=&p;
	h.names[0]="ab";
	h.names[1]="cd";
	h.grid[1][2]=8;
	printf("fields: %d %s %s %d\n", h.pp[0][0], h.names[0], h.names[1], h.grid[1][2]);

	// typedefs: both '*'s are kept, and array types
	IntPP tpp=&p;
	Row row;
	row[2]=9;
	Row* prow=&row;
	printf("typedef: %d %d %d\n", tpp[0][0], row[2], prow[0][2]);

	// two-dimensional arrays, local and global
	int m[2][3];
	for(int i=0;i<2;i++)
		for(int j=0;j<3;j++)
			m[i][j]=i*10+j;
	for(int i=0;i<3;i++)
		for(int j=0;j<4;j++)
			gm[i][j]=i*100+j;
	int i1=1;
	int j2=2;
	printf("2D: %d %d %d %d\n", m[1][2], m[i1][j2], gm[2][3], gm[i1][j2]);
	printf("2D sizes: %d %d %d\n", (int)sizeof(m), (int)sizeof(gm), (int)sizeof(Row));

	// a cast and sizeof with '**'
	void* vp=&p;
	int** cp=(int**)vp;
	printf("cast: %d\n", cp[0][0]);
	printf("sizeof: %d\n", sizeof(char**)==sizeof(char*) ? 1 : 0);

	// '->' through a reference
	Node a;
	a.v=3;
	a.next=0;
	Node b;
	b.v=4;
	b.next=&a;
	Node* nodes[2];
	nodes[0]=&a;
	nodes[1]=&b;
	Node* np=&b;
	Node** npp=&np;
	int k=1;
	printf("->: %d %d %d %d\n", nodes[k]->v, nodes[1]->next->v, npp[0]->v, (*npp)->next->v);
	nodes[k]->v=40;
	npp[0]->next->v=30;
	printf("-> store: %d %d\n", b.v, a.v);
	printf("-> call: %d %d\n", nodes[k]->Twice(), npp[0]->next->Twice());
	return 0;
}
