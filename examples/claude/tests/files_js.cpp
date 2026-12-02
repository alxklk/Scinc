// files_js.cpp - stdio files (fopen, fgets, fgetc, fread, fwrite, fputs,
// fprintf, fseek, ftell, fclose) with the VM, under Node and in a page.
// The output is the same in all three, run after run. See files_js.md.
//
//   cd examples/claude/tests
//   Scinc files_js.cpp              # the VM, the reference
//   Scinc -js files_js.cpp          # files_js.cpp.html (and .js for Node)
//
// It reads files_js.txt, which the page gets embedded, counts its runs in
// files_js.sav (kept in the browser by the page, never embedded) and writes
// files_js_out.txt.

#include <stdio.h>

char line[256];

int main()
{
	// a data file the program only reads
	FILE* f=fopen("files_js.txt", "rb");
	if(!f)
	{
		printf("files_js.txt not found\n");
		return 1;
	}
	int n=0;
	while(fgets(line, 256, f))
	{
		n++;
		printf("line %i: [%s]\n", n, line);
	}
	fseek(f, 0, SEEK_END);
	int size=ftell(f);
	fseek(f, 6, SEEK_SET);
	int c=fgetc(f);
	char buf[8];
	fseek(f, -7, SEEK_END);
	int got=fread((void*)buf, 1, 7, f);
	buf[got]=0;
	int end=fgetc(f);
	printf("size %i, byte 6 '%c', last %i bytes [%s], then %i\n", size, c, got, buf, end);
	fseek(f, 0, SEEK_SET);
	fgets(line, 6, f);
	printf("fgets with size 6: [%s]\n", line);
	fclose(f);

	FILE* none=fopen("no_such_file.txt", "rb");
	printf("missing file gives NULL: %i\n", none==0);

	// a save file: the number of runs so far
	int runs=0;
	f=fopen("files_js.sav", "rb");
	if(f)
	{
		fread((void*)&runs, 4, 1, f);
		fclose(f);
	}
	runs++;
	f=fopen("files_js.sav", "wb");
	int wrote=fwrite((void*)&runs, 4, 1, f);
	fclose(f);
	printf("run %i (fwrite gave %i)\n", runs, wrote);

	// write, append, overwrite in place, read back
	f=fopen("files_js_out.txt", "w");
	fprintf(f, "%s=%i\n", "pi", 314);
	fputs("second\n", f);
	fclose(f);
	f=fopen("files_js_out.txt", "a");
	fprintf(f, "%5.2f|run %i\n", 2.5, runs);
	fclose(f);
	f=fopen("files_js_out.txt", "r+");
	fputs("PI", f);
	fclose(f);
	f=fopen("files_js_out.txt", "r");
	while(fgets(line, 256, f))
		printf("out: %s", line);
	fclose(f);

	// the standard files as FILE*
	fprintf(stdout, "fprintf to stdout %i\n", 42);
	fputs("fputs to stdout\n", stdout);
	return 0;
}
