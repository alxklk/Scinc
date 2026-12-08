#include <stdio.h>

struct Px { unsigned char r, g, b; };

unsigned char gu=250;
signed char gs=-6;

int Widen(unsigned char x){ return x; }
int WidenS(signed char x){ return x; }
unsigned char Ret(int i){ return i; }
void Inc(unsigned char& r){ r++; }

int Decode(const char* s, int& i)
{
	int c=(unsigned char)s[i];
	i++;
	if(c<0x80)return c;
	if(c<0xE0){ int c1=(unsigned char)s[i]; i++; return ((c&0x1F)<<6)|(c1&0x3F); }
	int c1=(unsigned char)s[i]; int c2=(unsigned char)s[i+1]; i+=2;
	return ((c&0x0F)<<12)|((c1&0x3F)<<6)|(c2&0x3F);
}

int main()
{
	unsigned char u=200;
	char c=200;
	signed char sc=200;
	printf("%d %d %d\n", u, c, sc);
	int i=u;
	float f=u;
	printf("%d %f\n", i, f);
	printf("%d %d %d\n", u+1, u>c, u/3);
	printf("%d %d\n", gu, gs);

	// conversions between char kinds
	unsigned char v=c;
	char w=u;
	printf("%d %d\n", v, w);
	printf("%d %d %d\n", (unsigned char)c, (char)u, (unsigned char)-1);
	printf("%d %d %d\n", Widen(c), Widen(300), WidenS(u));
	printf("%d %d\n", Ret(511), Ret(-2));
	unsigned char m=255; m++;
	printf("%d\n", m);
	m=0; m--;
	printf("%d\n", m);
	Inc(u);
	printf("%d\n", u);
	u+=100;
	printf("%d\n", u);
	u=3.9;
	printf("%d\n", u);

	// arrays, pointers, structs
	unsigned char buf[4]={1, 128, 255, 0};
	printf("%d %d %d\n", buf[0], buf[1], buf[2]);
	unsigned char* p=buf;
	p[3]=p[1]+p[2];
	printf("%d\n", p[3]);
	int sum=0;
	for(int k=0;k<4;k++)sum+=buf[k];
	printf("%d\n", sum);
	Px px; px.r=255; px.g=128; px.b=7;
	printf("%d %d %d\n", px.r, px.g, px.b);
	unsigned char txt[3]="ab";
	printf("%d %d %d\n", txt[0], txt[1], txt[2]);
	if(buf[2])printf("nonzero\n");
	if(!buf[3]+1)printf("not\n");
	if(buf[1]>127)printf("high\n");
	printf("%d\n", (int)sizeof(unsigned char));

	// UTF-8 through unsigned char
	const char* s="A\xD0\x96\xE2\x82\xAC";
	int at=0;
	while(s[at]){ printf("%X ", Decode(s, at)); }
	printf("\n");

	// signed alone is int
	signed n=-5;
	signed int n2=7;
	printf("%d %d\n", n, n2);
	return 0;
}
