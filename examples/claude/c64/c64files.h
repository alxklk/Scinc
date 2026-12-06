// c64files.h - programs, tapes, disks and cartridges.
//
// .prg (a program), .t64 (a tape archive) and .d64 (a 1541 disk) are
// "inserted": the KERNAL's LOAD ($FFD5) is trapped and reads them, so
// LOAD"NAME",8 and LOAD"$",8 (the directory) work, and so does any program
// that loads its next part through the KERNAL. SAVE ($FFD8) writes NAME.prg
// in the current folder, and LOAD finds those files too. Programs that talk
// to the drive themselves (fast loaders, drive code) reach the emulated
// 1541 (c1541.h), which reads the same .d64 as GCR tracks.
// .tap tapes are played into the datasette's input (c64mach.h) as the real
// one does, so turbo loaders work; LOAD from tape reads files saved in the
// KERNAL's own format at once, and plays the tape when it can't.
// .crt cartridges: normal 8K/16K/Ultimax, Ocean, C64GS/System 3, Magic Desk.

char* fbuf;
int fbLen=0;

int ReadWholeFile(char* name){
    FILE* f=fopen(name,"rb");
    if(f==0) return 0;
    fseek(f,0,SEEK_END);
    int size=ftell(f);
    fseek(f,0,SEEK_SET);
    if(fbLen>0) free((void*)fbuf);
    fbuf=(char*)malloc(size+16);
    fbLen=fread((void*)fbuf,1,size,f);
    fclose(f);
    return 1;
}

int FB(int i){ if(i<0) return 0; if(i>=fbLen) return 0; int v=fbuf[i]; return v&255; }
int FW(int i){ return FB(i)|(FB(i+1)<<8); }

// ---- the inserted medium ------------------------------------------------------------
int media=0;              // 0 none, 1 PRG, 2 T64, 3 D64, 6 TAP
char* img;
int imgLen=0;
char mediaName[64];

int IB(int i){ if(i<0) return 0; if(i>=imgLen) return 0; int v=img[i]; return v&255; }
int IW(int i){ return IB(i)|(IB(i+1)<<8); }

// ---- TAP ---------------------------------------------------------------------------
// "C64-TAPE-RAW", a version byte, 3 reserved, the data's length, then a
// byte a pulse: its length in units of 8 cycles. 0 is a long pulse: in
// version 0 longer than 255 units, in version 1 the next 3 bytes give it in
// cycles.
int tapVer=0;
int tapEnd=0;             // the end of the pulses in img
int tapDone=0;            // the last pulse has played
int tpAt=0;               // TapRead's position

// the pulse at tpAt in cycles, tpAt moved past it; 0 at the end
int TapRead(){
    if(tpAt>=tapEnd) return 0;
    int v=IB(tpAt); ++tpAt;
    if(v!=0) return v*8;
    if(tapVer==0) return 256*8;
    int c=IB(tpAt)|(IB(tpAt+1)<<8)|(IB(tpAt+2)<<16);
    tpAt=tpAt+3;
    if(c<8) c=8;
    return c;
}

// the tape at pulse offset p: the next edge is that pulse's length away
void TapeSeek(int p){
    tpAt=p;
    tapLeft=TapRead();
    tapPos=tpAt;
    tapDone=0;
    if(tapLeft==0) tapDone=1;
    if(tapMotor!=0) tapNext=cy+tapLeft;
}

void TapeRewind(){
    tapMotor=0;
    if(tapIn==0) return;
    TapeSeek(20);
}

int TapeOk(){
    if(imgLen<20) return 0;
    char* sig="C64-TAPE-RAW";
    for(int i=0;i<12;++i) if(IB(i)!=sig[i]) return 0;
    return 1;
}

void TapeInsert(){
    tapVer=IB(12);
    tapEnd=20+(IB(16)|(IB(17)<<8)|(IB(18)<<16)|(IB(19)<<24));
    if(tapEnd>imgLen || tapEnd<20) tapEnd=imgLen;
    tapIn=1;
    TapeRewind();
}

// play the tape up to cycle t: each pulse ends with an edge on FLAG
void TapeRun(int t){
    if(tapMotor==0) return;
    while(tapNext<=t){
        if(tapDone!=0){ tapNext=t+1000000; return; }
        CiaFlag(0,16,tapNext);
        tpAt=tapPos;
        int c=TapRead();
        tapPos=tpAt;
        if(c==0){ tapDone=1; tapNext=t+1000000; return; }
        tapNext=tapNext+c;
    }
}

// the tape is moving (the emulator runs in turbo meanwhile)
int TapeBusy(){
    if(tapMotor==0) return 0;
    if(tapDone!=0) return 0;
    return 1;
}

int TapePercent(){
    if(tapEnd<=20) return 0;
    return (tapPos-20)*100/(tapEnd-20);
}

void Insert(int kind, char* name){
    if(imgLen>0) free((void*)img);
    img=(char*)malloc(fbLen+16);
    for(int i=0;i<fbLen;i++) img[i]=fbuf[i];
    imgLen=fbLen;
    media=kind;
    int n=0;
    int s=0;
    while(name[n]!=0){ if(name[n]=='/') s=n+1; n++; }
    n=0;
    while(name[s+n]!=0){ if(n>=63) break; mediaName[n]=name[s+n]; n++; }
    mediaName[n]=0;
    tapIn=0;
    if(kind==6) TapeInsert();
    if(drvOn!=0){ if(kind==3) DiskInsert(D64Tracks()); else DiskInsert(0); }
}

// a file's bytes, load address first, go to lb/lbLen
int lb[65600];
int lbLen=0;

// ---- D64 ---------------------------------------------------------------------------
int SecPerTrack(int t){
    if(t<=17) return 21;
    if(t<=24) return 19;
    if(t<=30) return 18;
    return 17;
}

int SecOffset(int t, int s){
    int o=0;
    for(int i=1;i<t;i++) o=o+SecPerTrack(i);
    return (o+s)*256;
}

// the .d64 for the drive (c1541.h)
int D64Byte(int i){ if(media!=3) return 0; return IB(i); }
void D64Set(int i, int v){ if(media!=3) return; if(i<0) return; if(i>=imgLen) return; img[i]=v; }
int D64Tracks(){ if(media!=3) return 0; if(imgLen>=196608) return 40; return 35; }
int D64SecOffset(int t, int s){ return SecOffset(t,s); }
int D64Secs(int t){ return SecPerTrack(t); }

int D64Ok(){
    if(imgLen<174848) return 0;
    return 1;
}

// follows a file's sector chain into lb; 0 if it is broken
int D64Read(int t, int s){
    lbLen=0;
    int guard=0;
    while(t!=0){
        if(t>40) return 0;
        if(s>=SecPerTrack(t)) return 0;
        guard++;
        if(guard>800) return 0;
        int o=SecOffset(t,s);
        if(o+256>imgLen) return 0;
        int nt=IB(o);
        int ns=IB(o+1);
        int last=255;
        if(nt==0) last=ns;
        for(int i=2;i<=last;i++){ if(lbLen<65600){ lb[lbLen]=IB(o+i); lbLen++; } }
        t=nt; s=ns;
    }
    return 1;
}

// ---- names ---------------------------------------------------------------------------
int pname[17];            // the name LOAD asked for (PETSCII)
int pnameLen=0;

// pattern p (with * and ?) against a directory name n of nl bytes
int NameMatch(int* n, int nl){
    for(int i=0;i<pnameLen;i++){
        int c=pname[i];
        if(c=='*') return 1;
        if(i>=nl) return 0;
        if(c!='?') if(c!=n[i]) return 0;
    }
    if(pnameLen<nl) return 0;
    return 1;
}

int dn[16];               // a directory entry's name
int dnLen=0;

void DirName(int o, int len){
    dnLen=0;
    for(int i=0;i<len;i++){
        int c=IB(o+i);
        if(c==0xa0) break;
        dn[dnLen]=c; dnLen++;
    }
    // T64 names are padded with spaces
    if(media==2) while(dnLen>0){ if(dn[dnLen-1]!=0x20) break; dnLen--; }
}

// the D64 directory: calls back per entry through the globals below
int dirT=0;
int dirS=0;
int dirO=0;               // offset of the current entry, -1 at the end
int dirK=0;

void DirFirst(){ dirT=18; dirS=1; dirK=-1; dirO=0; }

int DirNext(){
    while(1){
        dirK++;
        if(dirK>=8){
            int o=SecOffset(dirT,dirS);
            int nt=IB(o); int ns=IB(o+1);
            if(nt==0) return 0;
            dirT=nt; dirS=ns; dirK=0;
            if(dirT>40) return 0;
        }
        int o=SecOffset(dirT,dirS)+dirK*32;
        if(o+32>imgLen) return 0;
        int type=IB(o+2);
        if((type&7)==0) continue;          // deleted or empty
        dirO=o;
        return 1;
    }
    return 0;
}

// finds the file LOAD asked for and reads it into lb; 1 if found
int FindFile(){
    if(media==1){ lbLen=0; for(int i=0;i<imgLen;i++) if(i<65600){ lb[lbLen]=IB(i); lbLen++; } return 1; }
    if(media==2){
        int max=IW(0x22);
        if(max>200) max=200;
        for(int e=0;e<max;e++){
            int o=0x40+e*32;
            if(IB(o)!=1) continue;
            DirName(o+16,16);
            if(NameMatch(dn,dnLen)==0) continue;
            int start=IW(o+2);
            int end=IW(o+4);
            int off=IB(o+8)|(IB(o+9)<<8)|(IB(o+10)<<16);
            int len=end-start;
            // many T64 files have a wrong end address
            if(len<=0 || off+len>imgLen) len=imgLen-off;
            if(len<0) return 0;
            lbLen=2; lb[0]=start&255; lb[1]=start>>8;
            for(int i=0;i<len;i++) if(lbLen<65600){ lb[lbLen]=IB(off+i); lbLen++; }
            return 1;
        }
        return 0;
    }
    if(media==3){
        if(D64Ok()==0) return 0;
        DirFirst();
        while(DirNext()!=0){
            int type=IB(dirO+2)&7;
            if(type!=2) continue;      // PRG files only
            DirName(dirO+5,16);
            if(NameMatch(dn,dnLen)==0) continue;
            return D64Read(IB(dirO+3),IB(dirO+4));
        }
    }
    return 0;
}

// LOAD"$": the directory as the BASIC program the 1541 sends
void DirLine(int num, int* text, int n){
    int a=0x0801+lbLen-2;
    int next=a+2+2+n+1;
    lb[lbLen]=next&255; lbLen++;
    lb[lbLen]=next>>8; lbLen++;
    lb[lbLen]=num&255; lbLen++;
    lb[lbLen]=num>>8; lbLen++;
    for(int i=0;i<n;i++){ lb[lbLen]=text[i]; lbLen++; }
    lb[lbLen]=0; lbLen++;
}

int dl[64];
int blocksFree[12]={66,76,79,67,75,83,32,70,82,69,69,46};   // BLOCKS FREE.

int MakeDirectory(){
    if(media!=3) return 0;
    if(D64Ok()==0) return 0;
    lbLen=2; lb[0]=1; lb[1]=8;
    int b=SecOffset(18,0);
    // the header: reverse on, "NAME", the ID
    int n=0;
    dl[n]=0x12; n++;
    dl[n]=0x22; n++;
    for(int i=0;i<16;i++){ dl[n]=IB(b+0x90+i); if(dl[n]==0xa0) dl[n]=0x20; n++; }
    dl[n]=0x22; n++;
    dl[n]=0x20; n++;
    dl[n]=IB(b+0xa2); n++;
    dl[n]=IB(b+0xa3); n++;
    dl[n]=0x20; n++;
    dl[n]=IB(b+0xa5); n++;
    dl[n]=IB(b+0xa6); n++;
    DirLine(0,dl,n);
    DirFirst();
    int count=0;
    while(DirNext()!=0){
        if(count>=144) break;
        count++;
        int blocks=IW(dirO+30);
        n=0;
        if(blocks<10){ dl[n]=0x20; n++; }
        if(blocks<100){ dl[n]=0x20; n++; }
        dl[n]=0x20; n++;
        dl[n]=0x22; n++;
        DirName(dirO+5,16);
        for(int i=0;i<dnLen;i++){ dl[n]=dn[i]; n++; }
        dl[n]=0x22; n++;
        for(int i=dnLen;i<16;i++){ dl[n]=0x20; n++; }
        int type=IB(dirO+2);
        if((type&0x80)==0){ dl[n-1]=0x2a; }     // a file not closed: *
        dl[n]=0x20; n++;
        int t=type&7;
        int c1=0x50; int c2=0x52; int c3=0x47;  // PRG
        if(t==1){ c1=0x53; c2=0x45; c3=0x51; }  // SEQ
        if(t==3){ c1=0x55; c2=0x53; c3=0x52; }  // USR
        if(t==4){ c1=0x52; c2=0x45; c3=0x4c; }  // REL
        dl[n]=c1; n++; dl[n]=c2; n++; dl[n]=c3; n++;
        DirLine(blocks,dl,n);
    }
    // the free blocks from the BAM (track 18 not counted)
    int fr=0;
    for(int t=1;t<=35;t++) if(t!=18) fr=fr+IB(b+4*t);
    n=0;
    for(int i=0;i<12;i++){ dl[n]=blocksFree[i]; n++; }
    DirLine(fr,dl,n);
    lb[lbLen]=0; lbLen++;
    lb[lbLen]=0; lbLen++;
    return 1;
}

// NAME.prg in the current folder: what SAVE wrote
char hostName[64];

void HostFileName(){
    int n=0;
    for(int i=0;i<pnameLen;i++){
        int c=pname[i];
        if(c>=0x41) if(c<=0x5a) c=c+32;           // letters in lower case
        int ok=0;
        if(c>='a') if(c<='z') ok=1;
        if(c>='0') if(c<='9') ok=1;
        if(c=='-' || c=='.') ok=1;
        if(ok==0) c='_';
        hostName[n]=c; n++;
    }
    hostName[n]='.'; hostName[n+1]='p'; hostName[n+2]='r'; hostName[n+3]='g'; hostName[n+4]=0;
}

int LoadHostFile(){
    for(int i=0;i<pnameLen;i++) if(pname[i]=='*' || pname[i]=='?') return 0;
    if(pnameLen==0) return 0;
    HostFileName();
    FILE* f=fopen(hostName,"rb");
    if(f==0) return 0;
    lbLen=0;
    int c=fgetc(f);
    while(c>=0){ if(lbLen<65600){ lb[lbLen]=c; lbLen++; } c=fgetc(f); }
    fclose(f);
    return 1;
}

void Osd(char* s);

// the end of a trapped KERNAL call: RTS
void TrapReturn(){
    rS=(rS+1)&255; int lo=mem[256+rS];
    rS=(rS+1)&255; int hi=mem[256+rS];
    rPC=((lo|(hi<<8))+1)&65535;
    cy=cy+6;
}

int lastLoadEnd=0;

// The KERNAL's own format, read at once for LOAD. A bit is a pair of
// pulses, short-medium 0 and medium-short 1; a byte starts with long-medium,
// then 8 bits (low first) and a check bit; long-short ends a block. A block
// is 9 countdown bytes ($89..$81, or $09..$01 in its repeat), the data
// and an XOR checksum. A file is a header block (type 1 or 3, start, end,
// the name, 192 bytes in all) and a data block, each written twice.
int PulseKind(int c){
    int v=c/8;
    if(v<0x24) return 0;
    if(v<0x36) return 1;      // short
    if(v<0x4a) return 2;      // medium
    if(v<0x64) return 3;      // long
    return 0;
}

int blk[65600];
int blkLen=0;             // bytes after the countdown, the checksum last
int blkRepeat=0;
int blkEnd=0;             // the offset after the block
int bb[65600];
int bbN=0;

// a block that ended: 1 if it has a countdown, with blk/blkLen set
int BlockDone(){
    if(bbN<10) return 0;
    int first=1;
    int rep=1;
    for(int i=0;i<9;++i){
        if(bb[i]!=0x89-i) first=0;
        if(bb[i]!=0x09-i) rep=0;
    }
    if(first==0) if(rep==0) return 0;
    blkRepeat=rep;
    blkLen=bbN-9;
    for(int i=0;i<blkLen;++i) blk[i]=bb[9+i];
    return 1;
}

// the next block from pulse offset p; 0 at the tape's end
int TapNextBlock(int p){
    tpAt=p;
    int prev=0;
    int state=0;
    int a=0;
    int bits=0;
    int nb=0;
    bbN=0;
    while(1){
        int c=TapRead();
        if(c==0){ blkEnd=tpAt; return BlockDone(); }
        int k=PulseKind(c);
        int end=0;
        if(state==0){
            if(prev==3) if(k==2){ state=1; bits=0; nb=0; }
        } else if(state==1){ a=k; state=2; }
        else if(state==2){
            int bit=-1;
            if(a==1) if(k==2) bit=0;
            if(a==2) if(k==1) bit=1;
            if(bit<0) end=1;
            else {
                if(nb<8) bits=bits|(bit<<nb);
                ++nb;
                if(nb==9){
                    if(bbN<65600){ bb[bbN]=bits; ++bbN; }
                    state=3;
                } else state=1;
            }
        } else if(state==3){
            if(k==3) state=4; else end=1;
        } else {
            if(k==2){ state=1; bits=0; nb=0; }
            else end=1;
        }
        if(end!=0){
            blkEnd=tpAt;
            if(BlockDone()!=0) return 1;
            bbN=0; state=0;
        }
        prev=k;
    }
    return 0;
}

int BlockSumOk(){
    if(blkLen<1) return 0;
    int x=0;
    for(int i=0;i<blkLen-1;++i) x=x^blk[i];
    if(x==blk[blkLen-1]) return 1;
    return 0;
}

// the next block with data from p (a first copy, or its repeat when the
// first is damaged), in blk; 0 if none
int TapNextGood(int p){
    int bad=0;
    while(TapNextBlock(p)!=0){
        p=blkEnd;
        if(BlockSumOk()!=0){
            if(blkRepeat==0) return 1;
            if(bad!=0) return 1;
        } else if(blkRepeat==0) bad=1;
    }
    return 0;
}

int tapName[16];
int tapSlow=0;            // -l: LOAD plays the tape (no instant loading)

// LOAD from tape: the next file of the name asked for, if it is in the
// KERNAL's format; 0 lets the KERNAL play the tape itself
int TapLoad(){
    int p=tapPos;
    int tries=0;
    while(tries<64){
        ++tries;
        if(TapNextGood(p)==0) return 0;
        p=blkEnd;
        int type=blk[0];
        if(type==5) return 0;                  // the end of the tape's files
        if(type!=1) if(type!=3) continue;
        if(blkLen<22) continue;
        int match=1;
        for(int i=0;i<pnameLen;++i){
            int c=pname[i];
            if(c=='*') break;
            if(i>=16){ match=0; break; }
            if(c!='?') if(c!=blk[5+i]) match=0;
        }
        if(match==0) continue;
        int start=blk[1]|(blk[2]<<8);
        int end=blk[3]|(blk[4]<<8);
        for(int i=0;i<16;++i) tapName[i]=blk[5+i];
        // the header goes to the tape buffer, as the KERNAL leaves it
        // (loaders often keep code in it)
        int buf=mem[0xb2]|(mem[0xb3]<<8);
        int hn=blkLen-1;
        if(hn>192) hn=192;
        for(int i=0;i<hn;++i) mem[(buf+i)&65535]=blk[i];
        if(TapNextGood(p)==0) return 0;
        int n=blkLen-1;
        if(blk[0]<=5) if(n==hn) return 0;      // another header: no data block
        if(n!=end-start) return 0;
        int q=blkEnd;
        // past the data block's repeat, if it follows
        if(TapNextBlock(q)!=0) if(blkRepeat!=0) q=blkEnd;
        int addr=start;
        if(type==1) if(mem[0xb9]==0) addr=rX|(rY<<8);
        if(rA==0){
            // the data block is in blk again
            TapNextGood(p);
            for(int i=0;i<n;++i) mem[(addr+i)&65535]=blk[i];
        }
        int e=(addr+n)&65535;
        TapeSeek(q);
        rX=e&255; rY=e>>8;
        mem[0xae]=e&255; mem[0xaf]=e>>8;
        mem[0x90]=0;
        fC=0;
        lastLoadEnd=e;
        char m[64];
        int k=0;
        for(int i=0;i<16;++i){
            int c=tapName[i];
            if(c<32 || c>=127) c=' ';
            m[k]=c; ++k;
        }
        while(k>0) if(m[k-1]==' ') --k; else break;
        m[k]=0;
        char msg[96]; snprintf(msg,96,"tape: loaded %s",m); Osd(msg);
        TrapReturn();
        return 1;
    }
    return 0;
}

int drvLoads=0;            // -D: LOAD and SAVE on device 8 go through the drive

int TrapLoad(){
    int dev=mem[0xba];
    if(dev!=1) if(dev!=8) return 0;
    if(dev==8) if(drvOn!=0){
        if(drvLoads!=0) return 0;
        DiskFlush();               // what the drive wrote, into the .d64
    }
    pnameLen=mem[0xb7];
    if(pnameLen>16) pnameLen=16;
    int np=mem[0xbb]|(mem[0xbc]<<8);
    for(int i=0;i<pnameLen;i++) pname[i]=mem[(np+i)&65535];
    if(dev==1) if(media==6){ if(tapSlow!=0) return 0; return TapLoad(); }
    int found=0;
    if(pnameLen==1) if(pname[0]==0x24) found=MakeDirectory();
    if(found==0) if(media!=0){
        // tape (device 1) loads the next file whatever the name
        if(pnameLen==0) { pname[0]='*'; pnameLen=1; }
        found=FindFile();
    }
    if(found==0) found=LoadHostFile();
    if(found==0){
        if(media==0) return 0;     // no disk: the KERNAL says DEVICE NOT PRESENT
        fC=1; rA=4;                // FILE NOT FOUND
        TrapReturn();
        return 1;
    }
    if(lbLen<2){ fC=1; rA=4; TrapReturn(); return 1; }
    int addr=lb[0]|(lb[1]<<8);
    if(mem[0xb9]==0) addr=rX|(rY<<8);
    if(rA==0){
        for(int i=2;i<lbLen;i++) mem[(addr+i-2)&65535]=lb[i];
    }
    int e=(addr+lbLen-2)&65535;
    rX=e&255; rY=e>>8;
    mem[0xae]=e&255; mem[0xaf]=e>>8;
    mem[0x90]=0;
    fC=0;
    lastLoadEnd=e;
    TrapReturn();
    return 1;
}

int TrapSave(){
    int dev=mem[0xba];
    if(dev!=1) if(dev!=8) return 0;
    if(dev==8) if(drvOn!=0) if(drvLoads!=0) return 0;
    pnameLen=mem[0xb7];
    if(pnameLen>16) pnameLen=16;
    int np=mem[0xbb]|(mem[0xbc]<<8);
    for(int i=0;i<pnameLen;i++) pname[i]=mem[(np+i)&65535];
    if(pnameLen==0){ fC=1; rA=8; TrapReturn(); return 1; }   // MISSING FILE NAME
    int zp=rA;
    int start=mem[zp]|(mem[(zp+1)&255]<<8);
    int end=rX|(rY<<8);
    HostFileName();
    FILE* f=fopen(hostName,"wb");
    if(f==0){ fC=1; rA=5; TrapReturn(); return 1; }
    int n=end-start;
    if(n<0) n=0;
    char* out=(char*)malloc(n+2);
    out[0]=start&255;
    out[1]=start>>8;
    for(int i=0;i<n;i++) out[2+i]=mem[(start+i)&65535];
    fwrite((void*)out,1,n+2,f);
    fclose(f);
    free((void*)out);
    char m[96]; snprintf(m,96,"saved %s",hostName); Osd(m);
    fC=0; mem[0x90]=0;
    TrapReturn();
    return 1;
}

// ---- autostart -------------------------------------------------------------------------
// After a reset, once BASIC says READY, the first program is put in memory
// and RUN is typed into the keyboard buffer.
int autoStart=0;          // frames since the reset while waiting, 0 = off

int ScreenHasReady(){
    // READY. in screen codes, at the start of a line
    for(int row=0;row<25;row++){
        int o=0x400+row*40;
        if(mem[o]==18) if(mem[o+1]==5) if(mem[o+2]==1) if(mem[o+3]==4) if(mem[o+4]==25) if(mem[o+5]==46) return 1;
    }
    return 0;
}

int AutoProgram(){
    if(media==3){
        if(D64Ok()==0) return 0;
        DirFirst();
        while(DirNext()!=0){
            if((IB(dirO+2)&7)!=2) continue;
            return D64Read(IB(dirO+3),IB(dirO+4));
        }
        return 0;
    }
    pname[0]='*'; pnameLen=1;
    return FindFile();
}

void KeyBuffer(char* s){
    int n=0;
    while(s[n]!=0){ if(n<10) mem[0x277+n]=s[n]; n++; }
    if(n>10) n=10;
    mem[0xc6]=n;
}

// once a frame while autoStart runs
void AutoStep(){
    if(autoStart==0) return;
    autoStart++;
    if(autoStart<20) return;
    if(ScreenHasReady()==0) if(autoStart<400) return;
    autoStart=0;
    if(media==6){ KeyBuffer("LOAD\rRUN\r"); return; }   // as Shift+RUN/STOP
    if(AutoProgram()==0){ Osd("no program to start"); return; }
    if(lbLen<3) return;
    int addr=lb[0]|(lb[1]<<8);
    for(int i=2;i<lbLen;i++) mem[(addr+i-2)&65535]=lb[i];
    int e=(addr+lbLen-2)&65535;
    // BASIC's pointers: the program ends here, variables start after it
    mem[0x2d]=e&255; mem[0x2e]=e>>8;
    mem[0x2f]=e&255; mem[0x30]=e>>8;
    mem[0x31]=e&255; mem[0x32]=e>>8;
    mem[0xae]=e&255; mem[0xaf]=e>>8;
    if(addr==0x0801) KeyBuffer("RUN\r");
    else {
        char sys[16];
        snprintf(sys,16,"SYS%d\r",addr);
        KeyBuffer(sys);
    }
}

// ---- cartridges ----------------------------------------------------------------------
int BE16(int i){ return (FB(i)<<8)|FB(i+1); }
int BE32(int i){ return (FB(i)<<24)|(FB(i+1)<<16)|(FB(i+2)<<8)|FB(i+3); }

int LoadCrt(){
    if(fbLen<0x40) return 0;
    if(FB(0)!='C' || FB(1)!='6' || FB(2)!='4') return 0;
    int hl=BE32(0x10);
    if(hl<0x40) hl=0x40;
    cartType=BE16(0x16);
    cartExrom=FB(0x18)&1;
    cartGame=FB(0x19)&1;
    for(int i=0;i<CARTBANKS;i++){ cartLo[i]=-1; cartHi[i]=-1; }
    cartBanks=0;
    int used=0;               // 8K slots used in mem
    int p=hl;
    while(p+16<=fbLen){
        if(FB(p)!='C' || FB(p+1)!='H') break;
        int plen=BE32(p+4);
        int bank=BE16(p+10)&63;
        int load=BE16(p+12);
        int size=BE16(p+14);
        int d=p+16;
        int k=0;
        while(k<size){
            if(used>=CARTBANKS) break;
            int o=O_CART+used*8192;
            for(int i=0;i<8192;i++) mem[o+i]=FB(d+k+i);
            int at=load+k;
            if(at==0x8000) cartLo[bank]=o;
            else cartHi[bank]=o;
            used++;
            k=k+8192;
        }
        if(bank+1>cartBanks) cartBanks=bank+1;
        if(plen<16) break;
        p=p+plen;
    }
    if(cartBanks==0) return 0;
    cartOn=1;
    if(cartType==19){ cartExrom=0; cartGame=1; }
    return 1;
}

void Eject(){
    cartOn=0;
    cartExrom=1; cartGame=1;
}
