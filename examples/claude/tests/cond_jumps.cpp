#include <stdio.h>
int n=0;
int T(int v){ n++; return v; }
double D(double v){ n++; return v; }
char C(char v){ n++; return v; }
int main(){
	int *p=0; int q=5;
	if(p && *p==3) printf("bad\n");
	if(!p || *p==3) printf("null ok\n");
	p=&q;
	if(p && *p==5) printf("ptr ok\n");
	int a,b,c,cnt=0;
	for(a=-1;a<=1;a++) for(b=-1;b<=1;b++) for(c=-1;c<=1;c++)
	{
		n=0;
		if(T(a)>0 && T(b)>0) cnt+=1;
		if(T(a)>0 || T(b)>0) cnt+=10;
		if((T(a)>0 && T(b)>0) || T(c)>0) cnt+=100;
		if(T(a)>0 && (T(b)>0 || T(c)>0)) cnt+=1000;
		if((T(a)||T(b)) && (T(b)<0||T(c)==0)) cnt+=10000;
		if(T(a)!=0 && T(b) && !T(c)) cnt+=100000; else cnt+=3;
		if(D(a*0.5)>0.1 && D(b)!=0) cnt+=7;
		if(D(a) || D(c)) cnt+=11;
		if(C(a) && C(b)) cnt+=13;
		if(a<b || b<c || a==c) cnt+=17;
		printf("%d %d %d: calls %d cnt %d\n",a,b,c,n,cnt);
	}
	int i=0,s=0;
	while(i<10 && s<20){ s+=i; i++; }
	printf("while %d %d\n",i,s);
	for(i=0,s=0; i<100 && (s<50 || i%2); i++) s+=i;
	printf("for %d %d\n",i,s);
	i=0; while(i<5 || 0) i++;
	printf("w2 %d\n",i);
	if(0 && T(1)) printf("x\n"); else printf("lit else\n");
	if(1 || T(1)) printf("lit or\n");
	int k=0;
	if(k++ > 0 && k++ > 0) printf("no\n");
	printf("k %d\n",k);
	if(q>3 && q<6) printf("in\n"); else printf("out\n");
	if(q>3 && q<5) printf("in\n"); else printf("out\n");
	return 0;
}
