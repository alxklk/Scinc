// zxzip.h - reads one file out of a .zip archive (stored or deflated), for
// tapes and snapshots downloaded or dropped as zips. Pure Scinc, so the page
// version works the same. The inflater follows Mark Adler's puff.c (the
// zlib reference decoder): canonical Huffman codes decoded bit by bit.
//
// The archive is in fbuf/fbLen (zxsnap.h); UnzipBest replaces it with the
// first entry whose name ends in one of the emulator's file types.

int zIn=0;                // input position in fbuf
int zEnd=0;
int zBits=0;              // bit buffer, LSB first
int zCnt=0;
int zErr=0;
char* zOut;
int zOutLen=0;
int zOutMax=0;

int lenCnt[16];
int lenSym[288];
int distCnt[16];
int distSym[32];
int zLens[320];
int zOffs[16];

int lBase[29]={3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
int lExtra[29]={0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
int dBase[30]={1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
int dExtra[30]={0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
int clOrder[19]={16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};

int ZBits(int n){
    while(zCnt<n){
        if(zIn>=zEnd){ zErr=1; return 0; }
        zBits=zBits|(FB(zIn)<<zCnt);
        zIn++;
        zCnt+=8;
    }
    int v=zBits&((1<<n)-1);
    zBits=zBits>>n;
    zCnt-=n;
    return v;
}

// builds the counts and symbols of a canonical code from zLens[0..n-1]
void ZBuild(int* cnt, int* sym, int n){
    for(int i=0;i<16;i++) cnt[i]=0;
    for(int i=0;i<n;i++) cnt[zLens[i]]++;
    zOffs[1]=0;
    for(int i=1;i<15;i++) zOffs[i+1]=zOffs[i]+cnt[i];
    for(int i=0;i<n;i++){
        int l=zLens[i];
        if(l!=0){ sym[zOffs[l]]=i; zOffs[l]++; }
    }
}

int ZDecode(int* cnt, int* sym){
    int code=0;
    int first=0;
    int index=0;
    for(int len=1;len<16;len++){
        code=code|ZBits(1);
        int count=cnt[len];
        if(code-count<first) return sym[index+(code-first)];
        index+=count;
        first+=count;
        first=first<<1;
        code=code<<1;
    }
    zErr=1;
    return 0;
}

void ZPut(int v){
    if(zOutLen<zOutMax){ zOut[zOutLen]=v; zOutLen++; } else zErr=1;
}

// the compressed data of one block, with the current codes
void ZCodes(){
    while(zErr==0){
        int s=ZDecode(lenCnt,lenSym);
        if(s<256) ZPut(s);
        else if(s==256) return;
        else {
            s-=257;
            if(s>=29){ zErr=1; return; }
            int len=lBase[s]+ZBits(lExtra[s]);
            int ds=ZDecode(distCnt,distSym);
            if(ds>=30){ zErr=1; return; }
            int dist=dBase[ds]+ZBits(dExtra[ds]);
            if(dist>zOutLen){ zErr=1; return; }
            int from=zOutLen-dist;
            for(int i=0;i<len;i++){
                if(zOutLen>=zOutMax){ zErr=1; return; }
                zOut[zOutLen]=zOut[from+i];
                zOutLen++;
            }
        }
    }
}

void ZFixed(){
    for(int i=0;i<144;i++) zLens[i]=8;
    for(int i=144;i<256;i++) zLens[i]=9;
    for(int i=256;i<280;i++) zLens[i]=7;
    for(int i=280;i<288;i++) zLens[i]=8;
    ZBuild(lenCnt,lenSym,288);
    for(int i=0;i<30;i++) zLens[i]=5;
    ZBuild(distCnt,distSym,30);
    ZCodes();
}

void ZDynamic(){
    int nlen=ZBits(5)+257;
    int ndist=ZBits(5)+1;
    int ncode=ZBits(4)+4;
    if(nlen>286){ zErr=1; return; }
    if(ndist>30){ zErr=1; return; }
    for(int i=0;i<19;i++) zLens[i]=0;
    for(int i=0;i<ncode;i++) zLens[clOrder[i]]=ZBits(3);
    ZBuild(lenCnt,lenSym,19);       // the code-length code, for now
    int idx=0;
    while(idx<nlen+ndist){
        if(zErr!=0) return;
        int s=ZDecode(lenCnt,lenSym);
        if(s<16){ zLens[idx]=s; idx++; }
        else {
            int v=0;
            int rep=0;
            if(s==16){
                if(idx==0){ zErr=1; return; }
                v=zLens[idx-1];
                rep=3+ZBits(2);
            } else if(s==17) rep=3+ZBits(3);
            else rep=11+ZBits(7);
            if(idx+rep>nlen+ndist){ zErr=1; return; }
            for(int i=0;i<rep;i++){ zLens[idx]=v; idx++; }
        }
    }
    // distances first: zLens is shared, and the lengths are copied below
    int dl[32];
    for(int i=0;i<ndist;i++) dl[i]=zLens[nlen+i];
    ZBuild(lenCnt,lenSym,nlen);
    for(int i=0;i<ndist;i++) zLens[i]=dl[i];
    ZBuild(distCnt,distSym,ndist);
    ZCodes();
}

// inflates fbuf[from..from+n) into zOut (outMax bytes); 1 if it worked
int Inflate(int from, int n, int outMax){
    zIn=from; zEnd=from+n; zBits=0; zCnt=0; zErr=0;
    zOut=(char*)malloc(outMax+16); zOutLen=0; zOutMax=outMax;
    int last=0;
    while(last==0){
        if(zErr!=0) break;
        last=ZBits(1);
        int type=ZBits(2);
        if(type==0){
            zBits=0; zCnt=0;          // stored: whole bytes from here
            int len=FW(zIn);
            zIn+=4;
            for(int i=0;i<len;i++){ ZPut(FB(zIn)); zIn++; }
        } else if(type==1) ZFixed();
        else if(type==2) ZDynamic();
        else zErr=1;
    }
    if(zErr!=0){ free((void*)zOut); return 0; }
    return 1;
}

int ZD(int i){ return FW(i)|(FW(i+2)<<16); }

int IsZip(){
    if(FB(0)!='P') return 0;
    if(FB(1)!='K') return 0;
    if(FB(2)!=3) return 0;
    if(FB(3)!=4) return 0;
    return 1;
}

int KnownName(char* s);   // zx.cpp: 1 for the file types the emulator opens

char zipName[256];
int zipSkip=0;            // entries the emulator can open to pass over first
int zipAt=0;              // which of them UnzipBest took (0 = the first)

// Replaces the zip in fbuf with its first entry the emulator can open (after
// zipSkip of them); its name goes to zipName. 0 if there is none or it
// cannot be read.
int UnzipBest(){
    int known=0;
    // the end of central directory record, searched for from the end
    int e=fbLen-22;
    int stop=fbLen-22-65535; if(stop<0) stop=0;
    while(e>=stop){
        if(FB(e)==0x50) if(FB(e+1)==0x4b) if(FB(e+2)==5) if(FB(e+3)==6) break;
        e--;
    }
    if(e<stop) return 0;
    int count=FW(e+10);
    int p=ZD(e+16);
    for(int k=0;k<count;k++){
        if(p+46>fbLen) return 0;
        if(ZD(p)!=0x02014b50) return 0;
        int method=FW(p+10);
        int csize=ZD(p+20);
        int usize=ZD(p+24);
        int nlen=FW(p+28);
        int xlen=FW(p+30);
        int clen=FW(p+32);
        int lho=ZD(p+42);
        int n=nlen; if(n>255) n=255;
        for(int i=0;i<n;i++) zipName[i]=FB(p+46+i);
        zipName[n]=0;
        p=p+46+nlen+xlen+clen;
        if(KnownName(zipName)==0) continue;
        ++known;
        if(known<=zipSkip) continue;
        zipAt=known-1;
        if(ZD(lho)!=0x04034b50) return 0;
        int data=lho+30+FW(lho+26)+FW(lho+28);
        if(data+csize>fbLen) return 0;
        if(usize<0) return 0;
        if(usize>16*1024*1024) return 0;
        int ok=0;
        if(method==0){
            zOut=(char*)malloc(usize+16);
            for(int i=0;i<usize;i++) zOut[i]=FB(data+i);
            zOutLen=usize; ok=1;
        } else if(method==8) ok=Inflate(data,csize,usize);
        if(ok==0) return 0;
        free((void*)fbuf);
        fbuf=zOut; fbLen=zOutLen;
        // a path inside the zip: keep the file's own name
        int s=0;
        int i=0;
        while(zipName[i]!=0){ if(zipName[i]=='/') s=i+1; i++; }
        if(s>0){ int j=0; while(zipName[s+j]!=0){ zipName[j]=zipName[s+j]; j++; } zipName[j]=0; }
        return 1;
    }
    return 0;
}
