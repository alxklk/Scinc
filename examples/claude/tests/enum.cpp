// enum.cpp - enum in the C way (TODOFIX #21): the enumerators are int
// constants, the enum's name is an int type
#include <stdio.h>

enum Color { RED, GREEN=5, BLUE, LAST_COLOR };
enum { NORTH, EAST, SOUTH, WEST, NDIRS };    // anonymous
enum Size { SMALL=1, MEDIUM=SMALL*4, LARGE=MEDIUM*4, HUGE=-1, };  // trailing comma
enum Mode { OFF, ON } mode=ON, other;        // declarators after the body
enum Bits : char { B0=1, B1=2, B2=4 };       // underlying type: ignored

int counts[NDIRS];                           // an enumerator as an array size

struct Pixel
{
	Color c;
	int dir;
};

Color Next(Color c)                          // parameter and return value
{
	if(c==RED)return GREEN;
	if(c==GREEN)return BLUE;
	return RED;
}

const char* Name(enum Color c)               // "enum Color" as in C
{
	switch(c)
	{
		case RED: return "red";
		case GREEN: return "green";
		case BLUE: return "blue";
		case LAST_COLOR: return "last";
	}
	return "?";
}

int main()
{
	printf("%d %d %d %d\n",RED,GREEN,BLUE,LAST_COLOR);
	printf("%d %d %d %d %d\n",NORTH,EAST,SOUTH,WEST,NDIRS);
	printf("%d %d %d %d\n",SMALL,MEDIUM,LARGE,HUGE);
	printf("%d %d %d %d %d\n",mode,other,B0,B1,B2|B1);

	enum Color c=RED;
	for(int i=0;i<4;i++)
	{
		printf("%s ",Name(c));
		c=Next(c);
	}
	printf("\n");

	for(int d=NORTH;d<NDIRS;d++)counts[d]=d*10;
	printf("counts %d %d, size %d\n",counts[EAST],counts[WEST],(int)(sizeof(counts)/sizeof(int)));

	Pixel p;
	p.c=BLUE;
	p.dir=SOUTH;
	printf("pixel %s %d\n",Name(p.c),p.dir);

	// a local enum
	enum Step { FIRST=10, SECOND, THIRD };
	Step s=SECOND;
	int arr[THIRD-FIRST+1];
	arr[THIRD-FIRST]=s;
	printf("local %d %d %d\n",s,THIRD,arr[2]);

	Color all[3]={RED,GREEN,BLUE};
	int sum=0;
	for(int i=0;i<3;i++)sum+=all[i];
	printf("sum %d, sizeof %d\n",sum,(int)sizeof(Color));
	return 0;
}
