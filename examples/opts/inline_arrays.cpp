#include <stdio.h>

void swap(int& x, int&y)
{
    int tmp=x;
    x=y;
    y=tmp;
}

int main()
{
    int a[5];
    int b[5];
    for(int i=0;i<5;i++)
    {
	a[i]=i;b[i]=a[i]*2+5;
    }
    for(int i=0;i<5;i++)printf("a[%i]=%i, b[%i]=%i\n",i,a[i],i,b[i]);
    for(int i=0;i<5;i++)swap(a[i],b[i]);
    for(int i=0;i<5;i++)printf("a[%i]=%i, b[%i]=%i\n",i,a[i],i,b[i]);
    return 0;
}
