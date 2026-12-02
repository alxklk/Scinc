// term_dl_js.cpp - the functions of ../tui/term.h that work without a terminal
// (the clock, saving, loading and listing files, the environment), with the
// VM (term_dl.so), under Node and in a page (term_dl.js). All three print the
// same lines. See term_dl_js.md.
#define TERM_DL "../tui/term_dl"
#include "../tui/term.h"
#include <stdio.h>

#define OUT "term_dl_js_out.txt"

int StartsWith(char* s, char* p)
{
	int i=0;
	while(p[i]!=0)
	{
		if(s[i]!=p[i])return 0;
		i++;
	}
	return 1;
}

int Len(char* s)
{
	int n=0;
	while(s[n]!=0)n++;
	return n;
}

int Save(char* path, char* text, int n)
{
	if(!fs_save_begin(path))return 0;
	int ok=fs_save_write(text,n);
	return fs_save_end(ok);
}

int main()
{
	// the clock
	int h=term_time(0);
	int mi=term_time(1);
	int s=term_time(2);
	int y=term_time(3);
	int mo=term_time(4);
	int d=term_time(5);
	printf("time in range: %d\n",(h>=0)&&(h<24)&&(mi>=0)&&(mi<60)&&(s>=0)&&(s<61)&&(y>=2024)&&(mo>=1)&&(mo<=12)&&(d>=1)&&(d<=31));
	int t0=term_ms();
	int t1=term_ms();
	printf("term_ms goes on: %d\n",(t0>=0)&&(t1>=t0));

	// saving and loading
	char text[64];
	snprintf(&text[0],64,"first line\nsecond\n");
	printf("save: %d\n",Save(OUT,&text[0],18));
	printf("size: %d\n",fs_size(OUT));
	char buf[64];
	int n=fs_load(OUT,&buf[0],63);
	buf[n]=0;
	printf("load: %d [%s]\n",n,&buf[0]);
	n=fs_load(OUT,&buf[0],5);
	buf[n]=0;
	printf("load 5: %d [%s]\n",n,&buf[0]);
	int st1=fs_stamp(OUT);
	printf("save again: %d\n",Save(OUT,"changed",7));
	int st2=fs_stamp(OUT);
	printf("stamp: %d, changed: %d\n",st1>=0,st1!=st2);
	printf("missing: size %d, load %d, stamp %d\n",fs_size("no_such_file.txt"),fs_load("no_such_file.txt",&buf[0],63),fs_stamp("no_such_file.txt"));
	char err[200];
	fs_error(&err[0],200);
	printf("an error is told: %d\n",err[0]!=0);
	// a save thrown away keeps the old file
	if(fs_save_begin(OUT))
	{
		fs_save_write("lost",4);
		fs_save_end(0);
	}
	n=fs_load(OUT,&buf[0],63);
	buf[n]=0;
	printf("after a cancelled save: [%s]\n",&buf[0]);
	// fopen sees the same file
	FILE* f=fopen(OUT,"rb");
	char line[64];
	line[0]=0;
	if(f)
	{
		fgets(&line[0],64,f);
		fclose(f);
	}
	printf("fopen reads: [%s]\n",&line[0]);

	// directories
	printf("isdir: . %d, file %d, missing %d\n",fs_isdir("."),fs_isdir(OUT),fs_isdir("no_such_dir"));
	printf("size of a directory: %d\n",fs_size("."));
	char full[400];
	int r=fs_abspath(OUT,&full[0],400);
	printf("abspath of the file: %d, absolute %d, ends right %d\n",r,full[0]=='/',StartsWith(&full[Len(&full[0])-18],OUT));
	printf("abspath of a new file: %d\n",fs_abspath("new_file.txt",&full[0],400));
	printf("abspath in a missing folder: %d\n",fs_abspath("no_such_dir/x.txt",&full[0],400));
	char dir[400];
	n=fs_list(".",&dir[0],400,0);
	printf("list: %d, absolute %d\n",n>0,dir[0]=='/');
	char name[256];
	char info[100];
	for(int i=0;i<n;i++)
	{
		int isDir=fs_name(i,&name[0],256);
		if(StartsWith(&name[0],"term_dl_js_"))
		{
			fs_info(i,&info[0],100);
			// the page knows no file times: up to "bytes"
			int k=0;
			while((info[k]!=0)&&!StartsWith(&info[k],"bytes"))k++;
			if(info[k]!=0)info[k+5]=0;
			printf("  %s dir %d: %s\n",&name[0],isDir,&info[0]);
		}
	}
	int k=fs_index(OUT);
	printf("index found: %d, name matches: %d\n",k>=0,(fs_name(k,&name[0],256)==0)&&StartsWith(&name[0],OUT));
	fs_name(0,&name[0],256);
	printf("first entry: %s\n",&name[0]);
	int fk=fs_find('t',-1);
	fs_name(fk,&name[0],256);
	printf("find t: %d\n",(fk>=0)&&((name[0]=='t')||(name[0]=='T')));
	printf("list a missing folder: %d\n",fs_list("no_such_dir",&dir[0],400,0));

	// the environment
	char v[64];
	printf("run_env of an unset name: %d\n",run_env("TERM_DL_JS_UNSET",&v[0],64));
	return 0;
}
