// c64vic.h - the VIC-II (6569, PAL): 312 lines of 63 cycles. Each line the
// CPU runs to the line's end and the line is then drawn from the registers.
// What the VIC does to the CPU is timed by the cycle: bad lines and sprite
// DMA hold the CPU's reads (c64mach.h Stall), raster interrupts come at
// the line's start, and border and background colour changes are drawn at
// the pixel of the cycle they happened in. The row counters, bad lines,
// the vertical border flip-flop and the sprites' counters follow the
// VIC-II article by Christian Bauer, a line at a time, so FLD, FLI,
// opened top and bottom borders, sprite multiplexing and stretching work.

#define SW 384
#define SH 272
#define FIRSTLINE 16          // the first raster line shown

int* scr;
int pal[17];
int vic[64];
int irqFlags=0;           // $D019 bits 0-3
int irqMask=0;
int rasterCmp=0;
int cmpDone=-1;           // the line whose raster interrupt was raised
int curLine=0;
int lineCy=0;             // the line's first cycle in the frame

int vcBase=0;
int vc=0;
int rc=0;
int display=0;            // 1: display state, 0: idle
int badline=0;
int denLatch=0;           // DEN was set in line $30
int vborder=1;
int vmLine[40];           // the video matrix row fetched on the bad line
int clLine[40];           // and its colour RAM

int sDma[8];              // sprite DMA on
int sMcb[8];              // MCBASE
int sExp[8];              // the Y expansion flip-flop
int sscoll=0;             // $D01E, $D01F
int sbcoll=0;

// border ($D020) and background ($D021) colour changes of this line: cycle
// in the line, register (0 or 1), value
int evC[512];
int evR[512];
int evV[512];
int evN=0;
int brdLine=0;            // the colours at the start of the line
int bgLine=0;

int fgl[400];             // foreground pixels of the line (sprite priority)
int sprm[400];            // sprites on each pixel (collisions)

void InitPalette(){
    // "Pepto" PAL colours
    pal[0]=0xff000000; pal[1]=0xffffffff; pal[2]=0xff68372b; pal[3]=0xff70a4b2;
    pal[4]=0xff6f3d86; pal[5]=0xff588d43; pal[6]=0xff352879; pal[7]=0xffb8c76f;
    pal[8]=0xff6f4f25; pal[9]=0xff433900; pal[10]=0xff9a6759; pal[11]=0xff444444;
    pal[12]=0xff6c6c6c; pal[13]=0xff9ad284; pal[14]=0xff6c5eb5; pal[15]=0xff959595;
    pal[16]=0x01020304;   // marks background pixels to colour later
}

void InitLineCache();

void InitScreen(){
    InitPalette();
    scr=(int*)malloc(SW*SH*4);
    for(int i=0;i<SW*SH;i++) scr[i]=0xff000000;
    for(int i=0;i<400;i++){ fgl[i]=0; sprm[i]=0; }
    InitLineCache();
}

int vicIrqAt=-1;          // the cycle of a raster match (else: now)

void VicIrqOut(){
    int on=0;
    if((irqFlags&irqMask&15)!=0) on=1;
    if(vicIrqAt>=0) SetIrqAt(1,on,vicIrqAt); else SetIrq(1,on);
}

int dbgIrq=0;
int dbgBrd=0;
void VicIrq(int bit){
    if(bit==1) dbgIrq++;
    irqFlags=irqFlags|bit;
    VicIrqOut();
}

void VicReset(){
    for(int i=0;i<64;i++) vic[i]=0;
    irqFlags=0; irqMask=0; rasterCmp=0; cmpDone=-1;
    vcBase=0; vc=0; rc=0; display=0; badline=0; denLatch=0; vborder=1;
    for(int i=0;i<40;i++){ vmLine[i]=0; clLine[i]=0; }
    for(int i=0;i<8;i++){ sDma[i]=0; sMcb[i]=0; sExp[i]=1; }
    sscoll=0; sbcoll=0; evN=0; brdLine=0; bgLine=0;
}

// the byte at a in the VIC's 16K: RAM, or the character ROM at $1000-$1FFF
// of banks 0 and 2
int VicMem(int a){
    a=a&0x3fff;
    if((vicBank&1)==0) if((a&0x3000)==0x1000) return mem[O_CHAR+(a&0xfff)];
    return mem[vicBank*16384+a];
}

int RasterNow(){
    int l=cy/LINECY;
    if(l>=LINES) l=l-LINES;
    return l;
}

int VicRead(int r){
    if(r<0x10) return vic[r];
    if(r==0x11){ int l=RasterNow(); return (vic[0x11]&0x7f)|((l>>1)&0x80); }
    if(r==0x12) return RasterNow()&255;
    if(r==0x13 || r==0x14) return 0;
    if(r==0x16) return vic[0x16]|0xc0;
    if(r==0x18) return vic[0x18]|1;
    if(r==0x19){
        int v=irqFlags|0x70;
        if((irqFlags&irqMask&15)!=0) v=v|0x80;
        return v;
    }
    if(r==0x1a) return irqMask|0xf0;
    if(r==0x1e){ int v=sscoll; sscoll=0; return v; }
    if(r==0x1f){ int v=sbcoll; sbcoll=0; return v; }
    if(r>=0x20) if(r<=0x2e) return vic[r]|0xf0;
    if(r>0x2e) return 0xff;
    return vic[r];
}

void AddStall(int a, int b);
void SortStalls();

void VicWrite(int r, int v){
    if(r>0x2e) return;
    if(r==0x20 || r==0x21){
        dbgBrd++;
        int c=cy-lineCy;
        if(evN<512){ evC[evN]=c; evR[evN]=r-0x20; evV[evN]=v&15; evN++; }
        vic[r]=v;
        return;
    }
    if(r==0x19){ irqFlags=irqFlags&(~v)&15; VicIrqOut(); return; }
    if(r==0x1a){ irqMask=v&15; VicIrqOut(); return; }
    if(r==0x1e || r==0x1f) return;
    vic[r]=v;
    if(r==0x11 || r==0x12){
        rasterCmp=vic[0x12]|((vic[0x11]&0x80)<<1);
        int l=RasterNow();
        if(rasterCmp==l) if(cmpDone!=l){ cmpDone=l; VicIrq(1); }
    }
    if(r==0x11){
        int l=RasterNow();
        int c=cy-l*LINECY;
        if(l==0x30) if((v&16)!=0) denLatch=1;
        // a bad line started in the middle of the line (FLI, line crunch)
        if(badline==0) if(l==curLine) if(l>=0x30) if(l<=0xf7) if(denLatch!=0) if((l&7)==(v&7)) if(c<55){
            badline=1;
            display=1;
            if(c<14) rc=0;
            int from=lineCy+12;
            if(cy>from) from=cy;
            AddStall(from,lineCy+55);
            SortStalls();
        }
    }
}

// ---- the stall intervals of a line --------------------------------------------------
void AddStall(int a, int b){
    if(b<=a) return;
    if(stN>=16) return;
    stA[stN]=a; stB[stN]=b; stN++;
}

// sorts and merges the intervals from stI on
void SortStalls(){
    for(int i=stI+1;i<stN;i++){
        int a=stA[i]; int b=stB[i];
        int j=i-1;
        while(j>=stI){
            if(stA[j]<=a) break;
            stA[j+1]=stA[j]; stB[j+1]=stB[j]; j--;
        }
        stA[j+1]=a; stB[j+1]=b;
    }
    int n=stI;
    for(int i=stI;i<stN;i++){
        if(n>stI) if(stA[i]<=stB[n-1]){ if(stB[i]>stB[n-1]) stB[n-1]=stB[i]; continue; }
        stA[n]=stA[i]; stB[n]=stB[i]; n++;
    }
    stN=n;
    stallFrom=1000000;
    if(stI<stN) stallFrom=stA[stI];
    if(cy>=stallFrom) Stall();
}

// ---- the start of a line: interrupts, bad line, who holds the bus --------------------
void VicLineStart(int l){
    curLine=l;
    lineCy=l*LINECY;
    if(l==0){ vcBase=0; denLatch=0; }
    if(l==0x30) if((vic[0x11]&16)!=0) denLatch=1;
    cmpDone=-1;               // a new line: its compare can match once
    if(l==rasterCmp){
        // the match is in the line's first cycle (line 0: its second)
        cmpDone=l;
        vicIrqAt=lineCy; if(l==0) vicIrqAt=1;
        VicIrq(1);
        vicIrqAt=-1;
    }
    badline=0;
    if(l>=0x30) if(l<=0xf7) if(denLatch!=0) if((l&7)==(vic[0x11]&7)) badline=1;
    if(badline!=0){ display=1; rc=0; }
    vc=vcBase;
    // the vertical border
    int rsel=vic[0x11]&8;
    int top=55; int bot=247;
    if(rsel!=0){ top=51; bot=251; }
    if(l==bot) vborder=1;
    if(l==top) if((vic[0x11]&16)!=0) vborder=0;
    // the bus: the bad line's 40 character fetches, and each sprite's 2
    // cycles (with 3 before, when BA goes low)
    stN=0; stI=0;
    if(badline!=0) AddStall(lineCy+12,lineCy+55);
    for(int n=0;n<8;n++){
        if(sDma[n]==0) continue;
        int p=58+2*n;
        if(n>=3) p=2*n-5;
        int a=lineCy+p-3;
        int b=lineCy+p+2;
        if(a<lineCy) a=lineCy;
        if(b>lineCy+LINECY) b=lineCy+LINECY;
        AddStall(a,b);
    }
    SortStalls();
}

// ---- drawing -------------------------------------------------------------------------
// screen x of a cycle in the line (cycle 17 starts the 40-column window,
// sprite x 24, screen x 32)
int CycleX(int c){ return (c-13)*8; }

// border colour across [x0,x1) of row o, from the events of the line
void FillBorder(int o, int x0, int x1){
    if(x1<=x0) return;
    int col=brdLine;
    int x=x0;
    for(int i=0;i<evN;i++){
        if(evR[i]!=0) continue;
        if(evC[i]>=LINECY) break;
        int ex=CycleX(evC[i]);
        if(ex<=x){ col=evV[i]; continue; }
        if(ex>=x1) break;
        int c=pal[col];
        while(x<ex){ scr[o+x]=c; x++; }
        col=evV[i];
    }
    int c=pal[col];
    while(x<x1){ scr[o+x]=c; x++; }
}

// background pixels drawn as pal[16] get the colour $D021 had at their x
void FillBackground(int o){
    int col=bgLine;
    int x=0;
    for(int i=0;i<=evN;i++){
        int ex=SW;
        int nc=col;
        if(i<evN){
            if(evC[i]>=LINECY) ex=SW;
            else if(evR[i]==1){ ex=CycleX(evC[i]); nc=evV[i]; }
            else continue;
        }
        if(ex>SW) ex=SW;
        int c=pal[col];
        while(x<ex){ if(scr[o+x]==0x01020304) scr[o+x]=c; x++; }
        col=nc;
        if(x>=SW) break;
    }
}

int bgEvents=0;           // $D021 changes inside this line

// ---- the line cache ---------------------------------------------------------------
// What each column of a shown line was drawn from: its graphics byte and
// its colours. A column whose inputs are the same as last frame is not
// drawn again. Lines with sprites, background colour changes inside the
// line, or the idle state are drawn whole and not kept.
int lcValid[SH];
int lcKey[SH];
int lcB[10880];           // SH*40
int lcC[10880];
int lbKey[SH];            // the side borders: colour and width, -1 = draw

void InitLineCache(){
    for(int i=0;i<SH;i++){ lcValid[i]=0; lcKey[i]=0; lbKey[i]=-1; }
    for(int i=0;i<10880;i++){ lcB[i]=0; lcC[i]=0; }
}

// 8 hires pixels at p, and the foreground flags when sprites need them
void Draw8(int p, int x, int b, int fg, int bg, int spr){
    if((b&128)!=0) scr[p]=fg; else scr[p]=bg;
    if((b&64)!=0) scr[p+1]=fg; else scr[p+1]=bg;
    if((b&32)!=0) scr[p+2]=fg; else scr[p+2]=bg;
    if((b&16)!=0) scr[p+3]=fg; else scr[p+3]=bg;
    if((b&8)!=0) scr[p+4]=fg; else scr[p+4]=bg;
    if((b&4)!=0) scr[p+5]=fg; else scr[p+5]=bg;
    if((b&2)!=0) scr[p+6]=fg; else scr[p+6]=bg;
    if((b&1)!=0) scr[p+7]=fg; else scr[p+7]=bg;
    if(spr!=0) for(int k=0;k<8;k++) fgl[x+k]=(b>>(7-k))&1;
}

// 4 multicolour pixels (each 2 wide): 00 c0, 01 c1, 10 c2, 11 c3
void Draw4(int p, int x, int b, int c0, int c1, int c2, int c3, int spr){
    for(int k=6;k>=0;k=k-2){
        int v=(b>>k)&3;
        int c=c0;
        if(v==1) c=c1; else if(v==2) c=c2; else if(v==3) c=c3;
        scr[p]=c; scr[p+1]=c;
        if(spr!=0){ int f=v>>1; fgl[x]=f; fgl[x+1]=f; }
        p=p+2; x=x+2;
    }
}

int drawnEdge=0;          // DrawGraphics drew the first or last column

// standard and multicolour text from column col on, columns that changed
void DrawText(int o, int x, int col, int ci, int cbase, int mode, int b0, int b1, int b2, int b3, int sprites){
    while(col<40){
        int k=ci+col;
        int cr=clLine[col];
        int b=mem[cbase+vmLine[col]*8];
        if(lcB[k]!=b || lcC[k]!=cr){
            lcB[k]=b; lcC[k]=cr;
            if(col==0 || col==39) drawnEdge=1;
            if(mode==1 && (cr&8)!=0) Draw4(o+x,x,b,b0,b1,b2,pal[cr&7],sprites);
            else if(mode==1) Draw8(o+x,x,b,pal[cr&7],b0,sprites);
            else Draw8(o+x,x,b,pal[cr],b0,sprites);
        }
        x=x+8;
        col++;
    }
}

void DrawGraphics(int o, int y, int sprites){
    int ecm=(vic[0x11]>>6)&1;
    int bmm=(vic[0x11]>>5)&1;
    int mcm=(vic[0x16]>>4)&1;
    int xs=vic[0x16]&7;
    int mode=ecm*4+bmm*2+mcm;
    int bank=vicBank*16384;
    int i0=bgLine&15;
    int i1=vic[0x22]&15;
    int i2=vic[0x23]&15;
    int i3=vic[0x24]&15;
    int b0=pal[i0];
    if(bgEvents!=0) b0=pal[16];
    int b1=pal[i1];
    int b2=pal[i2];
    int b3=pal[i3];
    int key=mode|(xs<<3)|(i0<<6)|(i1<<10)|(i2<<14)|(i3<<18);
    int full=0;
    if(lcValid[y]==0) full=1;
    if(lcKey[y]!=key) full=1;
    if(sprites!=0) full=1;
    if(bgEvents!=0) full=1;
    if(display==0) full=1;
    if(mode>=5) full=1;
    lcKey[y]=key;
    lcValid[y]=1;
    if(sprites!=0 || bgEvents!=0 || display==0 || mode>=5) lcValid[y]=0;
    drawnEdge=full;
    int x=32;
    if(full!=0) for(int i=0;i<xs;i++){ scr[o+x]=b0; if(sprites!=0) fgl[x]=0; x++; }
    else x=32+xs;
    int ci=y*40;
    if(display==0){
        // idle: the last byte of the bank, as foreground in black
        int a=0x3fff; if(ecm!=0) a=0x39ff;
        int b=VicMem(a);
        if(mode>=5) b=0;
        for(int col=0;col<40;col++){ Draw8(o+x,x,b,pal[0],b0,sprites); x=x+8; }
        return;
    }
    if(mode>=5){
        // the invalid modes (ECM with BMM or MCM): black, but still
        // foreground for the sprites
        for(int col=0;col<40;col++){ Draw8(o+x,x,0,pal[0],pal[0],sprites); x=x+8; }
        return;
    }
    if(mode==0 || mode==1 || mode==4){
        // text: the character base, in RAM or the character ROM
        int cb=(vic[0x18]&14)<<10;
        int cbase=bank+cb;
        if((vicBank&1)==0) if((cb&0x3000)==0x1000) cbase=O_CHAR+(cb&0xfff);
        cbase=cbase+rc;
        if(full==0) if(mode!=4){
            // the usual case: find the first column that changed
            int col=0;
            while(col<40){
                int k=ci+col;
                if(lcB[k]!=mem[cbase+vmLine[col]*8]) break;
                if(lcC[k]!=clLine[col]) break;
                col++;
            }
            if(col==40) return;
            x=32+xs+col*8;
            DrawText(o,x,col,ci,cbase,mode,b0,b1,b2,b3,sprites);
            return;
        }
        for(int col=0;col<40;col++){
            int ch=vmLine[col];
            int cr=clLine[col];
            int e=0;
            if(mode==4){ e=ch>>6; ch=ch&63; }
            int b=mem[cbase+ch*8];
            int cc=cr|(e<<4);
            if(full==0) if(lcB[ci+col]==b) if(lcC[ci+col]==cc){ x=x+8; continue; }
            lcB[ci+col]=b; lcC[ci+col]=cc;
            if(col==0 || col==39) drawnEdge=1;
            if(mode==1) if((cr&8)!=0){ Draw4(o+x,x,b,b0,b1,b2,pal[cr&7],sprites); x=x+8; continue; }
            int bg=b0;
            if(e==1) bg=b1; else if(e==2) bg=b2; else if(e==3) bg=b3;
            int fg=pal[cr&15];
            if(mode==1) fg=pal[cr&7];
            Draw8(o+x,x,b,fg,bg,sprites);
            x=x+8;
        }
        return;
    }
    // bitmaps
    int bb=(vic[0x18]&8)<<10;
    for(int col=0;col<40;col++){
        int a=bb+((vc+col)&1023)*8+rc;
        int b=0;
        if((vicBank&1)==0) if((a&0x3000)==0x1000) b=mem[O_CHAR+(a&0xfff)]; else b=mem[bank+a];
        else b=mem[bank+a];
        int ch=vmLine[col];
        int cc=ch|(clLine[col]<<8);
        if(full==0) if(lcB[ci+col]==b) if(lcC[ci+col]==cc){ x=x+8; continue; }
        lcB[ci+col]=b; lcC[ci+col]=cc;
        if(col==0 || col==39) drawnEdge=1;
        if(mode==2) Draw8(o+x,x,b,pal[ch>>4],pal[ch&15],sprites);
        else Draw4(o+x,x,b,b0,pal[ch>>4],pal[ch&15],pal[clLine[col]&15],sprites);
        x=x+8;
    }
}

void DrawSprites(int o){
    int vm=(vic[0x18]&0xf0)<<6;
    int lo=SW; int hi=0;
    int n=7;
    while(n>=0){
        if(sDma[n]!=0){
            int ptr=VicMem(vm+0x3f8+n);
            int da=ptr*64+sMcb[n];
            int bits=(VicMem(da)<<16)|(VicMem(da+1)<<8)|VicMem(da+2);
            int sx=vic[n*2]|(((vic[0x10]>>n)&1)<<8);
            if(sx>=0x1f8) sx=sx-504;
            int x=sx+8;
            int xe=(vic[0x1d]>>n)&1;
            int mc=(vic[0x1c]>>n)&1;
            int behind=(vic[0x1b]>>n)&1;
            int col=pal[vic[0x27+n]&15];
            int m0=pal[vic[0x25]&15];
            int m1=pal[vic[0x26]&15];
            int w=1; if(xe!=0) w=2;
            int bit=1<<n;
            if(x<lo) lo=x;
            for(int p=0;p<24;p++){
                int c=0;
                int on=0;
                if(mc!=0){
                    int v=(bits>>(22-(p&0xfe)))&3;
                    if(v!=0){ on=1; if(v==1) c=m0; else if(v==2) c=col; else c=m1; }
                } else if(((bits>>(23-p))&1)!=0){ on=1; c=col; }
                for(int k=0;k<w;k++){
                    int px=x+p*w+k;
                    if(on!=0) if(px>=0) if(px<SW){
                        sprm[px]=sprm[px]|bit;
                        if(fgl[px]!=0) sbcoll=sbcoll|bit;
                        if(behind==0 || fgl[px]==0) scr[o+px]=c;
                        if(px>=hi) hi=px+1;
                    }
                }
            }
        }
        n--;
    }
    // sprite to sprite collisions
    int was=sscoll;
    if(lo<0) lo=0;
    for(int x=lo;x<hi;x++){
        int m=sprm[x];
        if(m!=0){ if((m&(m-1))!=0) sscoll=sscoll|m; sprm[x]=0; }
    }
    if(was==0) if(sscoll!=0) VicIrq(4);
}

// ---- the end of a line: fetch, draw, the counters ------------------------------------
void VicLineEnd(int l){
    if(badline!=0){
        int vm=(vic[0x18]&0xf0)<<6;
        for(int i=0;i<40;i++){
            int a=(vc+i)&1023;
            vmLine[i]=VicMem(vm+a);
            clLine[i]=colram[a];
        }
    }
    int vis=0;
    if(l>=FIRSTLINE) if(l<FIRSTLINE+SH) vis=1;
    if(vis!=0){
        int y=l-FIRSTLINE;
        int o=y*SW;
        bgEvents=0;
        int brdEvents=0;
        for(int i=0;i<evN;i++) if(evC[i]<LINECY){ if(evR[i]==1) bgEvents=1; else brdEvents=1; }
        int csel=(vic[0x16]>>3)&1;
        int bkey=brdLine|(csel<<4)|(vborder<<5);
        if(brdEvents!=0) bkey=-1;
        if(vborder!=0){
            if(bkey<0 || bkey!=lbKey[y]) FillBorder(o,0,SW);
            lbKey[y]=bkey;
            lcValid[y]=0;
        } else {
            int spr=0;
            for(int n=0;n<8;n++) if(sDma[n]!=0) spr=1;
            int wasb=sbcoll;
            DrawGraphics(o,y,spr);
            if(bgEvents!=0) FillBackground(o);
            if(spr!=0){
                DrawSprites(o);
                if(wasb==0) if(sbcoll!=0) VicIrq(2);
            }
            // the side borders: 40 columns 24-343, 38 columns 31-334
            if(bkey<0 || bkey!=lbKey[y] || drawnEdge!=0 || spr!=0){
                if(csel!=0){ FillBorder(o,0,32); FillBorder(o,352,SW); }
                else { FillBorder(o,0,39); FillBorder(o,343,SW); }
            }
            lbKey[y]=bkey;
        }
    }
    // the colours the next line starts with; events past the line's end
    // (the CPU ran a few cycles over) move to it
    int k=0;
    for(int i=0;i<evN;i++){
        if(evC[i]<LINECY){
            if(evR[i]==0) brdLine=evV[i]; else bgLine=evV[i];
        } else { evC[k]=evC[i]-LINECY; evR[k]=evR[i]; evV[k]=evV[i]; k++; }
    }
    evN=k;
    // the row counters
    int vcEnd=vc;
    if(display!=0) vcEnd=vc+40;
    if(rc==7){ vcBase=vcEnd&1023; if(badline==0) display=0; }
    if(display!=0) rc=(rc+1)&7;
    // the sprites: the ones shown move to their next row, then DMA starts
    // for those whose Y is this line
    if(vic[0x15]==0){
        int any=0;
        for(int n=0;n<8;n++) any=any|sDma[n];
        if(any==0) return;
    }
    for(int n=0;n<8;n++){
        int ye=(vic[0x17]>>n)&1;
        if(sDma[n]!=0){
            if(ye==0 || sExp[n]!=0) sMcb[n]=sMcb[n]+3;
            if(ye!=0) sExp[n]=1-sExp[n]; else sExp[n]=1;
            if(sMcb[n]>=63) sDma[n]=0;
        }
        if(sDma[n]==0) if(((vic[0x15]>>n)&1)!=0) if(vic[1+n*2]==(l&255)){
            sDma[n]=1; sMcb[n]=0; sExp[n]=0;
            if(ye==0) sExp[n]=1;
        }
    }
}
