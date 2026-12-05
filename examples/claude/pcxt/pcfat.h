// pcfat.h - the emulator's own disk work (pcxt.cpp): new empty floppies,
// formatted for DOS (FAT12, as FORMAT leaves them), and files copied into a
// floppy's root folder (a file dropped on the window or page that is not a
// disk image). The disks the emulator saves are listed in disks/disks.lst
// (a page's storage can't be listed), for the menu's O.

// ---------------------------------------------------------------- the formats
// 360K 720K 1.2M 1.44M: size, sectors a cluster, root entries, media byte,
// FAT sectors, sectors a track
int fmtSize[4]={368640,737280,1228800,1474560};
int fmtSpc[4]={2,2,1,1};
int fmtRoot[4]={112,112,224,224};
int fmtMedia[4]={0xFD,0xF9,0xF9,0xF0};
int fmtFat[4]={2,3,7,9};
int fmtSpt[4]={9,9,15,18};
int newKind=3;              // the size N makes, and a drop into an empty drive

// the boot sector's code when the PC starts from the disk: a message, a
// key, INT 19h (the boot again)
char* fatBootMsg="This disk has no system. Press a key to try again.";
// at 3Eh: cli; xor ax,ax; mov ds,ax; mov ss,ax; mov sp,7C00h; sti;
// mov si,7C60h (the message); lodsb; or al,al; jz key; mov ah,0Eh;
// mov bx,7; int 10h; jmp lodsb; key: xor ah,ah; int 16h; int 19h
int fatBootCode[34]={0xFA,0x31,0xC0,0x8E,0xD8,0x8E,0xD0,0xBC,0x00,0x7C,0xFB,
    0xBE,0x60,0x7C,0xAC,0x08,0xC0,0x74,0x09,0xB4,0x0E,0xBB,0x07,0x00,
    0xCD,0x10,0xEB,0xF2,0x30,0xE4,0xCD,0x16,0xCD,0x19};

int DB(int d, int o)
{
    return dsk[d*DISK_MAX+o]&255;
}

void DSet(int d, int o, int v)
{
    dsk[d*DISK_MAX+o]=v&255;
}

void DSetW(int d, int o, int v)
{
    DSet(d,o,v);
    DSet(d,o+1,v>>8);
}

int DW(int d, int o)
{
    return DB(d,o)|(DB(d,o+1)<<8);
}

// drive d gets an empty formatted disk of format k
void FatFormat(int d, int k)
{
    int size=fmtSize[k];
    for(int i=0;i<size;i++)dsk[d*DISK_MAX+i]=0;
    // the jump, the name, the BIOS parameter block
    DSet(d,0,0xEB);
    DSet(d,1,0x3C);
    DSet(d,2,0x90);
    char* oem="MSDOS5.0";
    for(int i=0;i<8;i++)DSet(d,3+i,oem[i]);
    DSetW(d,11,512);
    DSet(d,13,fmtSpc[k]);
    DSetW(d,14,1);
    DSet(d,16,2);
    DSetW(d,17,fmtRoot[k]);
    DSetW(d,19,size/512);
    DSet(d,21,fmtMedia[k]);
    DSetW(d,22,fmtFat[k]);
    DSetW(d,24,fmtSpt[k]);
    DSetW(d,26,2);
    DSet(d,36,0);
    DSet(d,38,0x29);
    int serial=(frameNo*2654435+size)&0x7FFFFFFF;
    DSetW(d,39,serial&65535);
    DSetW(d,41,(serial>>16)&65535);
    char* label="NO NAME    FAT12   ";
    for(int i=0;i<19;i++)DSet(d,43+i,label[i]);
    for(int i=0;i<34;i++)DSet(d,62+i,fatBootCode[i]);
    int m=0;
    while(fatBootMsg[m]!=0)
    {
        DSet(d,0x60+m,fatBootMsg[m]);
        m++;
    }
    DSet(d,0x60+m,13);
    DSet(d,0x61+m,10);
    DSet(d,510,0x55);
    DSet(d,511,0xAA);
    // the two FATs: the media byte, FFh FFh
    for(int f=0;f<2;f++)
    {
        int o=(1+f*fmtFat[k])*512;
        DSet(d,o,fmtMedia[k]);
        DSet(d,o+1,0xFF);
        DSet(d,o+2,0xFF);
    }
    DiskGeometry(d,size);
}

// ---------------------------------------------------------------- the layout of a disk
int fatSpc=0;
int fatRes=0;
int fatN=0;
int fatRootN=0;
int fatSz=0;
int fatRoot=0;              // byte offsets: the root directory, the clusters
int fatData=0;
int fatClusters=0;

// reads drive d's boot sector (or, for a DOS 1 disk without one, the
// standard layout of its size); 0: not a FAT12 floppy
int FatOpen(int d)
{
    int size=dskSize[d];
    fatSpc=DB(d,13);
    fatRes=DW(d,14);
    fatN=DB(d,16);
    fatRootN=DW(d,17);
    fatSz=DW(d,22);
    int tot=DW(d,19);
    int ok=1;
    if(DW(d,11)!=512)ok=0;
    if((fatSpc==0)|(fatN==0)|(fatSz==0)|(fatRootN==0)|(fatRes==0))ok=0;
    if(tot*512!=size)ok=0;
    if(ok==0)
    {
        // DOS 1: 160K and 320K had 1 FAT sector, 180K and 360K 2
        fatRes=1;
        fatN=2;
        fatSpc=2;
        fatRootN=112;
        fatSz=2;
        tot=size/512;
        if((size==163840)|(size==184320))
        {
            fatSpc=1;
            fatRootN=64;
        }
        if((size==163840)|(size==327680))fatSz=1;
        int found=0;
        for(int k=0;k<4;k++)
        {
            if(size==fmtSize[k])
            {
                fatSpc=fmtSpc[k];
                fatRootN=fmtRoot[k];
                fatSz=fmtFat[k];
                found=1;
            }
        }
        if((size==163840)|(size==184320)|(size==327680))found=1;
        if(found==0)return 0;
        // the FAT's first byte is the media byte
        if(DB(d,512)<0xF0)return 0;
    }
    fatRoot=(fatRes+fatN*fatSz)*512;
    fatData=fatRoot+fatRootN*32;
    fatClusters=(tot*512-fatData)/(fatSpc*512);
    if(fatClusters>=4085)return 0;
    return 1;
}

int FatGet(int d, int c)
{
    int o=fatRes*512+(c*3)/2;
    int v=DW(d,o);
    if((c&1)!=0)return v>>4;
    return v&0xFFF;
}

void FatSet(int d, int c, int v)
{
    for(int f=0;f<fatN;f++)
    {
        int o=(fatRes+f*fatSz)*512+(c*3)/2;
        int w=DW(d,o);
        if((c&1)!=0)w=(w&0x000F)|(v<<4);
        else w=(w&0xF000)|(v&0xFFF);
        DSetW(d,o,w);
    }
}

int FatFree(int d)
{
    int n=0;
    for(int c=2;c<fatClusters+2;c++)
    {
        if(FatGet(d,c)==0)n++;
    }
    return n;
}

// ---------------------------------------------------------------- copying a file in
// the 8.3 name of a file name: upper case, the characters DOS takes
char fatName[12];

int FatNameChar(int c)
{
    if((c>='a')&&(c<='z'))return c-32;
    if((c>='A')&&(c<='Z'))return c;
    if((c>='0')&&(c<='9'))return c;
    if((c=='!')|(c=='#')|(c=='$')|(c=='%')|(c=='&')|(c==39)|(c=='(')|(c==')'))return c;
    if((c=='-')|(c=='@')|(c=='^')|(c=='_')|(c=='`')|(c=='{')|(c=='}')|(c=='~'))return c;
    if(c==' ')return 0;
    return '_';
}

void FatMakeName(char* path)
{
    char base[256];
    BaseName(path,base);
    int dot=-1;
    int n=0;
    while(base[n]!=0)
    {
        if(base[n]=='.')dot=n;
        n++;
    }
    if(dot==0)dot=-1;
    for(int i=0;i<11;i++)fatName[i]=' ';
    fatName[11]=0;
    int k=0;
    int end=n;
    if(dot>0)end=dot;
    for(int i=0;i<end;i++)
    {
        if(k>=8)break;
        int c=FatNameChar(base[i]);
        if(c!=0)
        {
            fatName[k]=c;
            k++;
        }
    }
    if(k==0)
    {
        fatName[0]='F';
        fatName[1]='I';
        fatName[2]='L';
        fatName[3]='E';
    }
    if(dot>0)
    {
        k=8;
        for(int i=dot+1;i<n;i++)
        {
            if(k>=11)break;
            int c=FatNameChar(base[i]);
            if(c!=0)
            {
                fatName[k]=c;
                k++;
            }
        }
    }
    // a name can't start with E5h (deleted)
    if((fatName[0]&255)==0xE5)fatName[0]='_';
}

// the 8.3 name as DOS shows it (NAME.EXT)
void FatShowName(char* out)
{
    int n=0;
    for(int i=0;i<8;i++)
    {
        if(fatName[i]!=' ')
        {
            out[n]=fatName[i];
            n++;
        }
    }
    if(fatName[8]!=' ')
    {
        out[n]='.';
        n++;
        for(int i=8;i<11;i++)
        {
            if(fatName[i]!=' ')
            {
                out[n]=fatName[i];
                n++;
            }
        }
    }
    out[n]=0;
}

// the date and time for the directory: the host's clock (Linux's RTC;
// in a page there is none: 1 Jan 2000)
int fatDate=0;
int fatTime=0;

void FatNow()
{
    fatDate=(20<<9)|(1<<5)|1;
    fatTime=0;
    FILE* f=fopen("/proc/driver/rtc","rb");
    if(f==0)return;
    int num[8];
    int n=0;
    int v=0;
    int digits=0;
    int line=0;
    int c=fgetc(f);
    while((c>=0)&&(line<2)&&(n<8))
    {
        if((c>='0')&&(c<='9'))
        {
            v=v*10+c-'0';
            digits=1;
        }
        else
        {
            if(digits!=0)
            {
                num[n]=v;
                n++;
            }
            v=0;
            digits=0;
            if(c==10)line++;
        }
        c=fgetc(f);
    }
    fclose(f);
    if(n<6)return;
    if(num[3]<1980)return;
    fatTime=(num[0]<<11)|(num[1]<<5)|(num[2]/2);
    fatDate=((num[3]-1980)<<9)|(num[4]<<5)|num[5];
}

// copies fbuf (fbLen bytes) into drive d's root folder as name (a file
// of that name is replaced); 1 done, else it says why
int FatAddFile(int d, char* name)
{
    char m[160];
    char shown[16];
    if(FatOpen(d)==0)
    {
        snprintf(m,160,"%c: is not a DOS disk",'A'+d);
        Osd(m);
        return 0;
    }
    FatMakeName(name);
    FatShowName(shown);
    // the entry: one of the same name (its clusters freed), else a free one
    int ent=-1;
    int same=-1;
    for(int i=0;i<fatRootN;i++)
    {
        int o=fatRoot+i*32;
        int b=DB(d,o);
        if(b==0)
        {
            if(ent<0)ent=i;
            break;
        }
        if(b==0xE5)
        {
            if(ent<0)ent=i;
            continue;
        }
        if((DB(d,o+11)&0x18)!=0)continue;
        int eq=1;
        for(int j=0;j<11;j++)
        {
            if(DB(d,o+j)!=(fatName[j]&255))eq=0;
        }
        if(eq!=0)same=i;
    }
    int csize=fatSpc*512;
    int need=(fbLen+csize-1)/csize;
    int have=FatFree(d);
    if(same>=0)
    {
        int c=DW(d,fatRoot+same*32+26);
        int guard=0;
        while((c>=2)&&(c<0xFF0)&&(guard<4096))
        {
            have++;
            c=FatGet(d,c);
            guard++;
        }
    }
    if(need>have)
    {
        snprintf(m,160,"%c: has no room for %s (%dK free)",'A'+d,shown,(have*csize)/1024);
        Osd(m);
        return 0;
    }
    if((same<0)&(ent<0))
    {
        snprintf(m,160,"%c:'s root folder is full",'A'+d);
        Osd(m);
        return 0;
    }
    if(same>=0)
    {
        int c=DW(d,fatRoot+same*32+26);
        int guard=0;
        while((c>=2)&&(c<0xFF0)&&(guard<4096))
        {
            int nx=FatGet(d,c);
            FatSet(d,c,0);
            c=nx;
            guard++;
        }
        ent=same;
    }
    // the clusters, in order, the data in them
    int first=0;
    int prev=0;
    int c=2;
    for(int k=0;k<need;k++)
    {
        while(FatGet(d,c)!=0)c++;
        if(prev==0)first=c; else FatSet(d,prev,c);
        FatSet(d,c,0xFFF);
        int o=fatData+(c-2)*csize;
        for(int i=0;i<csize;i++)
        {
            int p=k*csize+i;
            if(p<fbLen)DSet(d,o+i,FB(p)); else DSet(d,o+i,0);
        }
        prev=c;
        c++;
    }
    FatNow();
    int o=fatRoot+ent*32;
    for(int i=0;i<32;i++)DSet(d,o+i,0);
    for(int i=0;i<11;i++)DSet(d,o+i,fatName[i]);
    DSet(d,o+11,0x20);
    DSetW(d,o+22,fatTime);
    DSetW(d,o+24,fatDate);
    DSetW(d,o+26,first);
    DSetW(d,o+28,fbLen&65535);
    DSetW(d,o+30,(fbLen>>16)&65535);
    dskDirty[d]=1;
    // DOS reads the disk again (the AT's change line; an XT's DOS does
    // after 2 seconds)
    dskChanged[d]=1;
    snprintf(m,160,"copied %s (%d bytes) to %c:\\",shown,fbLen,'A'+d);
    Osd(m);
    return 1;
}

// ---------------------------------------------------------------- the list of saved disks
#define LIST_MAX 9
char listPath[2304];        // LIST_MAX names of 256
int listSize[LIST_MAX];
int listN=0;

void ListRead()
{
    listN=0;
    FILE* f=fopen("disks/disks.lst","rb");
    if(f==0)return;
    char line[256];
    int n=0;
    int c=fgetc(f);
    while(c>=0)
    {
        if((c==10)|(c==13))
        {
            if(n>0)
            {
                line[n]=0;
                // the newest last: a full list drops the oldest
                if(listN==LIST_MAX)
                {
                    for(int i=0;i<(LIST_MAX-1)*256;i++)listPath[i]=listPath[i+256];
                    listN--;
                }
                for(int i=0;i<=n;i++)listPath[listN*256+i]=line[i];
                listN++;
            }
            n=0;
        }
        else if(n<255)
        {
            line[n]=c;
            n++;
        }
        c=fgetc(f);
    }
    fclose(f);
}

// the list's files that are there, with their sizes
void ListCheck()
{
    int k=0;
    for(int i=0;i<listN;i++)
    {
        FILE* f=fopen(&listPath[i*256],"rb");
        if(f==0)continue;
        fseek(f,0,SEEK_END);
        int size=ftell(f);
        fclose(f);
        if(k!=i)
        {
            for(int j=0;j<256;j++)listPath[k*256+j]=listPath[i*256+j];
        }
        listSize[k]=size;
        k++;
    }
    listN=k;
}

void ListWrite()
{
    FILE* f=fopen("disks/disks.lst","wb");
    if(f==0)return;
    for(int i=0;i<listN;i++)fprintf(f,"%s\n",&listPath[i*256]);
    fclose(f);
}

int listing=0;              // 0 while the command line's disks go in

// a saved disk to the list's end (the newest)
void ListAdd(char* path)
{
    if(listing==0)return;
    ListRead();
    int at=-1;
    for(int i=0;i<listN;i++)
    {
        int eq=1;
        int j=0;
        while((j<255)&&(eq!=0))
        {
            if(listPath[i*256+j]!=path[j])eq=0;
            if(path[j]==0)break;
            j++;
        }
        if(eq!=0)at=i;
    }
    if(at>=0)
    {
        for(int i=at*256;i<(listN-1)*256;i++)listPath[i]=listPath[i+256];
        listN--;
    }
    if(listN==LIST_MAX)
    {
        for(int i=0;i<(LIST_MAX-1)*256;i++)listPath[i]=listPath[i+256];
        listN--;
    }
    int n=0;
    while((path[n]!=0)&&(n<255))
    {
        listPath[listN*256+n]=path[n];
        n++;
    }
    listPath[listN*256+n]=0;
    listN++;
    ListWrite();
}
