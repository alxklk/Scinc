// argv_js.cpp - main's argc and argv with the VM, under Node and in a page.
// argv[0] is the program's name, then the arguments. See argv_js.md.
#include <stdio.h>

typedef char* pchar;

int main(int argc, pchar* argv)
{
	printf("argc: %d\n",argc);
	for(int i=0;i<argc;i++)
		printf("argv[%d]: [%s]\n",i,argv[i]);
	pchar last=argv[argc];
	printf("argv[argc] is 0: %d\n",!last);
	return argc;
}
