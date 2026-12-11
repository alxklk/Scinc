#include <stdio.h>

float vF[4]; int vT[4], vLen[4];
struct P { int x; double y; };
P ps[3];

double Pick(double a, double b, int first){ return first ? a : b; }
int Max(int& a, int& b){ return a>b ? a : b; }

int main(){
	for(int k=0;k<4;k++){ vF[k]=k*1.5-2; vT[k]=k*3; vLen[k]=k+1; }
	for(int k=0;k<3;k++){ ps[k].x=k*10; ps[k].y=k+0.25; }

	// TODOFIX #69: a float expression before ?: with an array element
	for(int i=0;i<4;i++)
	{
		float u=vT[i]/(vLen[i]*1.0);
		float f=vF[i]>0 ? vF[i] : 310.0;
		printf("%d %g %g\n",i,u,f);
	}

	int a[5]={5,1,4,2,3};
	char s[]="hello";
	int i=2, j=3;
	int* p=&a[1];

	int m=a[i]>a[j] ? a[i] : a[j];
	char c=s[0]=='h' ? s[1] : s[2];
	int q=*p>0 ? *p : -1;
	int r=i>j ? a[i] : *p;
	printf("%d %c %d %d\n",m,c,q,r);

	// struct fields and elements
	int x=ps[1].x>5 ? ps[1].x : ps[2].x;
	double y=ps[0].y>1 ? ps[0].y : ps[2].y;
	P pp=ps[2].x>ps[1].x ? ps[2] : ps[1];
	printf("%d %g %d %g\n",x,y,pp.x,pp.y);

	// nested, as an argument, as an index, in a loop condition
	int n=a[0]>4 ? (a[1]>4 ? a[1] : a[2]) : a[3];
	printf("%d %g %d\n",n,Pick(vF[3]>0 ? vF[3] : 0, vF[0], 1),a[a[0]>4 ? 4 : 0]);
	int sum=0;
	for(int k=0;k<5;k++) sum+=k%2 ? a[k] : -a[k];
	printf("%d %d %d\n",sum,Max(a[0],a[2]),Max(i,j));

	// mixed types meet in double or int, as in C++
	double d1=i<j ? 1 : 2.5;
	double d2=i>j ? 1 : 2.5;
	int k1=i>j ? 7 : vF[3];
	int k2=s[0]=='h' ? s[4] : 1000;
	unsigned char uc=200;
	int k3=i<j ? uc : s[0];
	printf("%g %g %d %d %d %g\n",d1,d2,k1,k2,k3,i<j ? a[0] : 0.5);
	int* np=i>j ? p : 0;
	int* pq=i<j ? p : 0;
	printf("%d %d\n",np==0,*pq);

	// conditions that are a double or a char, and && / || in a condition
	double h=0.5, big=4294967296.0, nz=0.0;
	nz=-nz;
	char zs[8]={0,1,1,1,0,0,0,0};
	printf("%d %d %d %d\n",h ? 1 : 2,big ? 1 : 2,nz ? 1 : 2,zs[0] ? 1 : 2);
	printf("%d %d\n",a[0]>4 && a[1]>4 ? 1 : 2,a[0]>4 || a[1]>4 ? 1 : 2);
	if((i<j ? a[i] : a[j])>3) printf("in if\n");

	// the result is a copy: changing it doesn't change the element
	int z=a[0]>0 ? a[0] : a[1];
	z=99;
	printf("%d %d\n",z,a[0]);
	return 0;
}
