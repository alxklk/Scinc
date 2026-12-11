// Constructors and destructors (TODOFIX #62)
#include <stdio.h>

int live=0; // objects alive

struct Tag
{
	int id;
	Tag(){ id=0; live++; printf(" +Tag()\n"); }
	Tag(int i){ id=i; live++; printf(" +Tag %d\n",id); }
	~Tag(){ live--; printf(" -Tag %d\n",id); }
};

// overloads and default arguments
struct Vec
{
	int x; int y;
	Vec(int a=0, int b=0){ x=a; y=b; }
	Vec(double s){ x=(int)(s*10); y=-1; }
	int Sum(){ return x+y; }
};

// member initializer list: in declaration order, not list order
struct Box
{
	int w;
	Tag first;
	Tag second;
	int h;
	Box(int a): second(20), w(a), first(10), h(a*2) { printf(" Box %d %d\n",w,h); }
	~Box(){ printf(" ~Box %d\n",w); }
};

// no constructor of its own: its members are still constructed and destroyed
struct Pair
{
	Tag a;
	int n;
	Tag b;
};

// a member array of objects; a constructor calling a method
struct Team
{
	Tag t[2];
	int size;
	Team(){ size=Count(); printf(" Team %d\n",size); }
	int Count(){ return 2; }
};

Tag g1(1);
Tag g2(2);

void ByValue(Tag t){ printf(" ByValue %d\n",t.id); }

int FindFirst(int limit)
{
	Tag f(500);
	for(int i=0;i<limit;i++)
	{
		Tag loop(600+i);
		if(i==1)
			return i; // destroys loop, then f
	}
	return -1;
}

int main()
{
	printf("main %d\n",live);
	{
		Tag a(3);
		Tag b;
		printf("block %d\n",live);
	}
	printf("after block %d\n",live);

	Vec v0;
	Vec v1(4);
	Vec v2(4,5);
	Vec v3(0.5);
	Vec v4={7,8};
	printf("Vec %d %d %d %d %d\n",v0.Sum(),v1.Sum(),v2.Sum(),v3.Sum(),v4.Sum());

	{
		Box bx(3);
		printf("box %d %d %d %d\n",bx.w,bx.first.id,bx.second.id,bx.h);
	}
	{
		Pair p;
		p.a.id=31; p.b.id=32;
		printf("pair %d\n",live);
	}
	{
		Tag arr[3];
		for(int i=0;i<3;i++) arr[i].id=40+i;
		printf("array %d\n",live);
	}
	{
		Team tm;
		tm.t[0].id=50; tm.t[1].id=51;
	}

	printf("loops\n");
	for(int i=0;i<4;i++)
	{
		Tag it(70+i);
		if(i==1) continue;
		if(i==3) break;
		printf(" body %d\n",i);
	}
	int k=0;
	while(1)
	{
		Tag w(80+k);
		k++;
		if(k==2) break;
	}
	for(Tag ft(90); ft.id<92; ft.id++)
		printf(" for %d\n",ft.id);
	switch(k)
	{
		case 2:
		{
			Tag s(95);
			printf(" case 2\n");
			break;
		}
		default: printf(" default\n");
	}

	printf("FindFirst %d\n",FindFirst(3));
	Tag pass(99);
	ByValue(pass);
	Tag* ptr=&pass; // a pointer: nothing constructed or destroyed
	printf("ptr %d live %d\n",ptr->id,live);
	return 0;
}
