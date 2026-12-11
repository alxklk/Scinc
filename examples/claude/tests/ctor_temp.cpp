// Constructors defined outside the class, and temporaries P(...) (TODOFIX #62)
#include <stdio.h>

struct Vec
{
	int x; int y;
	Vec();
	Vec(int a, int b);
	~Vec();
	int Sum();
};

int alive=0;

Vec::Vec(){ x=0; y=0; alive++; }
Vec::Vec(int a, int b): x(a), y(b) { alive++; }
Vec::~Vec(){ alive--; }
int Vec::Sum(){ return x+y; }

Vec Add(Vec a, Vec b){ return Vec(a.x+b.x, a.y+b.y); }
int Dot(Vec& a, Vec& b){ return a.x*b.x+a.y*b.y; }

struct Rect
{
	Vec lo; Vec hi;
	Rect(int w, int h): lo(0,0), hi(w,h) {}
	int Area(){ return (hi.x-lo.x)*(hi.y-lo.y); }
};

Vec gv=Vec(5,6);
Rect gr(2,3);

int main()
{
	printf("globals %d %d %d\n", gv.Sum(), gr.Area(), alive);
	Vec p=Vec(1,2);
	Vec q;
	q=Vec(3,4);
	Vec r=Add(p,q);
	printf("vec %d %d %d %d\n", p.Sum(), q.Sum(), r.x, r.y);
	printf("dot %d\n", Dot(p,q));
	printf("sum %d\n", Add(Vec(1,1),Vec(2,2)).Sum());
	Rect box(4,5);
	printf("area %d %d\n", box.Area(), Rect(6,7).Area());
	return 0;
}
