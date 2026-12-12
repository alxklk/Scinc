// `this` used as a value (TODOFIX #86): it read the object's first field
// instead of its address. `this->x` and `*this` were right and must stay
// so. Each line prints what it got and "ok" or "WRONG"; the VM, Node and
// g++ print the same.
#include <stdio.h>

int fails=0;
void Check(int n, int got, int want)
{
	int ok=(got==want);
	if(!ok)
		fails++;
	printf("%d: %d %s\n", n, got, ok ? "ok" : "WRONG");
}

struct Node;
int Depth(Node* n);
int Plus(Node* x, Node* y);

struct Node
{
	int v;                                  // the first field: what `this` used to read
	Node* next;
	int Is(Node* p){ return this==p; }
	int IsNot(Node* p){ return this!=p; }
	Node* Me(){ return this; }
	Node* Self2(){ Node* q=this; return q; }
	void LinkTo(Node* n){ n->next=this; }   // this stored in another object
	int Len(){ return Depth(this); }         // this as an argument
	int ViaArrow(){ return this->v*10; }
	int ViaStar(){ return (*this).v*100; }
	int ViaMe(){ return this->Me()->v; }     // a method through this->
	void Set(int k){ Node* p=this; p->v=k; } // write through a copy of this
	int Sum2(Node* o){ return Plus(this,o); }      // this among other arguments
	Node* Pick(int c, Node* o){ return c ? this : o; }
};

int Depth(Node* n)
{
	int d=0;
	while(n){ d++; n=n->next; }
	return d;
}

int Plus(Node* x, Node* y){ return x->v+y->v; }

Node g;

int main()
{
	Node a, b, c;
	a.v=7; b.v=8; c.v=9;
	a.next=0; b.next=0; c.next=0;
	Check(1, a.Is(&a), 1);
	Check(2, a.Is(&b), 0);
	Check(3, a.IsNot(&b), 1);
	Check(4, a.Me()==&a, 1);
	Check(5, b.Self2()==&b, 1);
	Check(6, a.Me()->v, 7);
	b.LinkTo(&a);                           // a.next=&b
	c.LinkTo(&b);                           // b.next=&c
	Check(7, a.next==&b, 1);
	Check(8, a.Len(), 3);
	Check(9, a.ViaArrow(), 70);
	Check(10, a.ViaStar(), 700);
	Check(11, a.ViaMe(), 7);
	c.Set(42);
	Check(12, c.v, 42);
	Check(13, a.Sum2(&b), 15);
	Check(14, a.Pick(1,&b)==&a, 1);
	Check(15, a.Pick(0,&b)==&b, 1);
	g.v=5; g.next=0;
	Check(16, g.Is(&g), 1);
	Check(17, g.Me()==&g, 1);
	Node* p=&c;
	Check(18, p->Is(&c), 1);
	Check(19, p->Me()->v, 42);
	Node arr[3];
	arr[2].v=3;
	Check(20, arr[2].Me()==&arr[2], 1);
	Check(21, arr[2].Me()->v, 3);
	printf("%s\n", fails ? "WRONG" : "all ok");
	return fails;
}
