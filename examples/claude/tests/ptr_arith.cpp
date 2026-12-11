// Pointer comparison, subtraction and pointer + int (TODOFIX #22)
#include <stdio.h>

struct P{ int x; double y; };
struct Box{ int v[6]; int *cur; };

int Sum(int *from, int *to)
{
	int s=0;
	while(from<to) s+=*from++;
	return s;
}

int Len(char *s)
{
	char *e=s;
	while(*e) e++;
	return e-s;
}

int *Find(int *a, int n, int v)
{
	for(int *p=a; p<a+n; p++)
		if(*p==v) return p;
	return 0;
}

void Shift(int *&p, int n){ p+=n; }

int main()
{
	int arr[10];
	for(int i=0;i<10;i++) arr[i]=i*i;
	int *p=arr, *q=&arr[3];

	// comparison
	printf("cmp %d %d %d %d %d %d\n", p==q, p!=q, p<q, p>q, p<=q, p>=q);
	printf("cmp2 %d %d\n", q==arr+3, arr<q);

	// subtraction
	printf("sub %d %d %d\n", (int)(q-p), (int)(p-q), (int)(&arr[7]-arr));

	// pointer + int
	int *r=p+6;
	printf("add %d %d %d\n", *r, *(6+p), *(arr+2));
	r=r-2; printf("minus %d\n", *r);
	int k=3; char ck=2;
	printf("var %d %d %d\n", *(p+k), *(q-k), *(p+ck));
	printf("expr %d %d\n", *(p+k*2+1), (p+k)[1]);

	// += and -=
	r=p; r+=5; printf("pluseq %d\n", *r);
	r-=k; printf("minuseq %d\n", *r);
	int *w=(r+=2); printf("value %d %d\n", *w, w==r);
	*(p+1)=100; printf("store %d\n", arr[1]);

	// other element sizes
	char cs[8]="abcdefg";
	char *c=cs, *d=cs+5;
	printf("char %d %c %c\n", (int)(d-c), *(c+2), *(d-1));
	double ds[5]={0.5,1.5,2.5,3.5,4.5};
	double *dp=ds+4;
	printf("double %d %.1f\n", (int)(dp-ds), *(dp-3));
	P ps[4];
	for(int i=0;i<4;i++){ ps[i].x=i; ps[i].y=i*0.25; }
	P *s=ps, *t=ps+2;
	printf("struct %d %d %.2f %d\n", (int)(t-s), (s+3)->x, (t+1)->y, t>s);

	// a struct holding an array and a pointer into it
	Box b;
	for(int i=0;i<6;i++) b.v[i]=10+i;
	b.cur=b.v+1;
	b.cur+=2;
	printf("box %d %d %d\n", *b.cur, (int)(b.cur-b.v), *(b.v+5));

	// 2D array
	int m[3][4];
	for(int i=0;i<3;i++) for(int j=0;j<4;j++) m[i][j]=i*10+j;
	int *row=m[1]+2;
	printf("2d %d %d\n", *row, (int)(row-m[1]));

	// pointers through references, arrays of pointers
	int *ptrs[2]; ptrs[0]=arr; ptrs[1]=arr+9;
	printf("ptrs %d %d\n", (int)(ptrs[1]-ptrs[0]), *(ptrs[0]+4));
	int *sp=arr; Shift(sp,8); printf("ref %d\n", *sp);

	// void* and null
	void *v0=arr, *v1=arr;
	int *z=0;
	printf("void %d null %d %d\n", v0==v1, z==0, p!=0);

	// in functions and loops
	printf("sum %d len %d\n", Sum(arr,arr+4), Len(cs));
	int *f=Find(arr,10,49);
	printf("find %d %d\n", (int)(f-arr), Find(arr,10,50)==0);
	int n=0;
	for(int *i=arr+9;i>=arr;i-=3) n+=*i;
	printf("loop %d\n", n);
	return 0;
}
