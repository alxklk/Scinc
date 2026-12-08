#include <stdio.h>
int F(char x){ return x; }
char G(){ return -5; }
char g=-3;
int main()
{
	char c=-1;
	char d='a';
	int i=c;
	float f=c;
	if(c<d)printf("lt\n");
	if(c<0)printf("neg\n");
	printf("%d %d %d %f\n", c, i, c+1, f);
	printf("%d %d %d\n", F(c), G(), g);
	printf("%d\n", c/2);
	char e='\xe9';
	printf("%d %d\n", e, e=='\xe9');
	char b=200;
	printf("%d\n", b);
	char m=127; m++;
	printf("%d\n", m);
	char s[4]={-1, -128, 127, 0};
	printf("%d %d %d\n", s[0], s[1], s[2]);
	int x=300; char t=x;
	printf("%d\n", t);
	char n=-7;
	printf("%d %d\n", n>>1, 0-n);
	return 0;
}
