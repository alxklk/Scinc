#include <stdio.h>

int g[]={4,5,6,7};
char gs[]="hello";
double gd[]={1.5,2.5,};
const char* names[]={"zero","one","two"};

struct P { int x; int y; };
P pts[]={{1,2},{3,4},{5,6}};

int Len(const char* s){ int n=0; while(s[n]) n++; return n; }
int Sum(int* a, int n){ int s=0; for(int i=0;i<n;i++) s+=a[i]; return s; }

int main(){
	char t[]="ab";
	char esc[]="a\tb\n";
	char br[]={"xyz"};
	char ch[]={'q','r',0};
	int a[]={1,2,3};
	int m[][2]={{1,2},{3,4},{5,6}};
	char words[][6]={"red","green","blue"};
	int e[]={(1+2)*3,Sum(a,3),a[2]};
	printf("%d %d %s\n",(int)sizeof(g),g[3],gs);
	printf("%d %d\n",(int)sizeof(gs),Len(gs));
	printf("%d %g\n",(int)sizeof(gd),gd[1]);
	printf("%d %s\n",(int)(sizeof(names)/sizeof(char*)),names[2]);
	printf("%d %d %d\n",(int)sizeof(pts),pts[2].x,pts[2].y);
	printf("%d %s\n",(int)sizeof(t),t);
	printf("%d %d\n",(int)sizeof(esc),esc[1]);
	printf("%d %s\n",(int)sizeof(br),br);
	printf("%d %s\n",(int)sizeof(ch),ch);
	printf("%d %d\n",(int)sizeof(a),Sum(a,3));
	printf("%d %d\n",(int)sizeof(m),m[2][1]);
	printf("%d %s %s\n",(int)sizeof(words),words[1],words[2]);
	printf("%d %d %d %d\n",(int)sizeof(e),e[0],e[1],e[2]);
	// the same string in two arrays: each gets its own copy
	char s1[6]="hello";
	char s2[]="hello";
	s1[0]='j';
	printf("%s %s %s %d\n",s1,s2,gs,Len(s2));
	return 0;
}
