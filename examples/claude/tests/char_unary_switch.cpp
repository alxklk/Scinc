// Unary - and ~ on a char, switch on a char (TODOFIX #50, #48)
#include <stdio.h>

int Kind(char c)
{
	switch(c)
	{
		case 'a': case 'e': case 'i': case 'o': case 'u': return 1;
		case ' ': return 2;
		case '0': case '1': case '2': return 3;
		case -1: return 4;
		default: return 0;
	}
}

int Byte(unsigned char b)
{
	switch(b)
	{
		case 0: return 0;
		case 128: return 1;
		case 255: return 2;
	}
	return 9;
}

int main()
{
	char c=5, n=-7, big=127;
	signed char s=-3;
	unsigned char u=200;

	// unary minus
	int a=-c, b=-n, d=-u;
	printf("neg %d %d %d %d %d\n", a, b, d, -s, -big);
	printf("expr %d %d %d\n", -c*2, 10-(-c), -(c+1));
	char m=-c;
	printf("to char %d\n", m);

	// bitwise not
	printf("not %d %d %d\n", ~c, ~n, ~u);

	// switch on chars
	char buf[8]="hi a0 1";
	int counts[5]={0,0,0,0,0};
	for(int i=0;buf[i];i++)
		counts[Kind(buf[i])]++;
	counts[Kind(-1)]++;
	printf("kinds %d %d %d %d %d\n", counts[0], counts[1], counts[2], counts[3], counts[4]);
	printf("bytes %d %d %d %d\n", Byte(0), Byte(128), Byte(255), Byte(7));

	// fall-through and default
	int hits=0;
	for(char ch='a'; ch<='f'; ch++)
	{
		switch(ch)
		{
			case 'b': hits+=1;
			case 'c': hits+=10; break;
			case 'e': hits+=100; break;
			default: hits+=1000;
		}
	}
	printf("hits %d\n", hits);

	// a char array element and a constant as the key
	switch(buf[1]){ case 'i': printf("elem i\n"); break; default: printf("elem ?\n"); }
	switch(3){ case 3: printf("const 3\n"); break; default: printf("const ?\n"); }
	switch(-c){ case -5: printf("neg key\n"); break; default: printf("neg ?\n"); }
	return 0;
}
