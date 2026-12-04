// zxtape.h - tapes: .TAP and .TZX files turned into a list of pulses that
// play into the EAR bit in real time, plus the ROM traps that load standard
// blocks instantly and save to a .TAP file.

// A pulse is an int: duration in T-states * 4 + kind,
// kind 0 = flip the level and hold, 1 = go low and hold, 2 = go high and hold,
// 3 = stop the tape here.
#define MAXBLK 2048

int* tpul;                // pulses
int tpN=0;
int tpCap=0;              // 0 while counting in the first pass
char* tdat;               // the file
int tdatLen=0;
int blkPul[MAXBLK];       // first pulse of each data block
int blkDat[MAXBLK];       // its bytes in tdat (flag byte first)
int blkLen[MAXBLK];
int blkStd[MAXBLK];       // 1 = standard ROM timing, can be loaded by the trap
int nBlk=0;
int tapeLoaded=0;
int tapeBlk=0;            // the block being played
int tpIdx=0;              // the pulse being played
int tpRem=0;              // T-states left of it
int tapeLastT=0;
int flashLoad=1;
int tapeAutoStop=0;       // frames since the tape last reached a stop
char tapeName[256];

void AddPulse(int kind, int t){
    if(t<0) t=0;
    if(tpCap!=0) if(tpN<tpCap) tpul[tpN]=t*4+kind;
    tpN++;
}

void AddBlock(int dat, int len, int std){
    if(nBlk<MAXBLK){
        blkPul[nBlk]=tpN; blkDat[nBlk]=dat; blkLen[nBlk]=len; blkStd[nBlk]=std;
        nBlk++;
    }
}

int TB(int i){ int v=tdat[i]; return v&255; }
int TW(int i){ return TB(i)|(TB(i+1)<<8); }

// data bytes as pulse pairs
void AddData(int dat, int len, int zero, int one, int lastBits){
    for(int i=0;i<len;i++){
        int b=TB(dat+i);
        int nb=8;
        if(i==len-1) nb=lastBits;
        for(int k=0;k<nb;k++){
            int t=zero;
            if(((b<<k)&128)!=0) t=one;
            AddPulse(0,t); AddPulse(0,t);
        }
    }
}

void AddPause(int ms){
    if(ms<=0) return;
    AddPulse(0,3500);           // the last edge, then 1 ms of the old level
    AddPulse(1,ms*3500-3500);
}

void AddRomBlock(int dat, int len, int pause, int pilotT, int sync1, int sync2,
                 int zero, int one, int pilotN, int lastBits, int std){
    AddBlock(dat,len,std);
    for(int i=0;i<pilotN;i++) AddPulse(0,pilotT);
    if(sync1>0) AddPulse(0,sync1);
    if(sync2>0) AddPulse(0,sync2);
    AddData(dat,len,zero,one,lastBits);
    AddPause(pause);
}

void AddStdBlock(int dat, int len, int pause){
    int pilots=3223;
    if(len>0) if(TB(dat)<128) pilots=8063;
    AddRomBlock(dat,len,pause,2168,667,735,855,1710,pilots,8,1);
}

void ParseTap(){
    int p=0;
    while(p+2<=tdatLen){
        int len=TW(p);
        if(p+2+len>tdatLen) len=tdatLen-p-2;
        AddStdBlock(p+2,len,1000);
        p=p+2+len;
    }
}

int T3(int i){ return TW(i)|(TB(i+2)<<16); }
int T4(int i){ return TW(i)|(TW(i+2)<<16); }

// returns 0 if the file is not a TZX
int ParseTzx(){
    if(tdatLen<10) return 0;
    if(tdat[0]!='Z') return 0;
    if(tdat[1]!='X') return 0;
    int p=10;
    int loopStart=0;
    int loopCount=0;
    while(p<tdatLen){
        int id=TB(p); p++;
        if(id==0x10){
            int pause=TW(p); int len=TW(p+2);
            AddStdBlock(p+4,len,pause);
            p=p+4+len;
        } else if(id==0x11){
            int len=T3(p+15);
            int lb=TB(p+12); if(lb==0) lb=8;
            AddRomBlock(p+18,len,TW(p+13),TW(p),TW(p+2),TW(p+4),TW(p+6),TW(p+8),TW(p+10),lb,0);
            p=p+18+len;
        } else if(id==0x12){
            AddBlock(p,0,0);
            int t=TW(p); int n=TW(p+2);
            for(int i=0;i<n;i++) AddPulse(0,t);
            p=p+4;
        } else if(id==0x13){
            AddBlock(p,0,0);
            int n=TB(p);
            for(int i=0;i<n;i++) AddPulse(0,TW(p+1+i*2));
            p=p+1+n*2;
        } else if(id==0x14){
            int len=T3(p+7);
            int lb=TB(p+4); if(lb==0) lb=8;
            AddBlock(p+10,len,0);
            AddData(p+10,len,TW(p),TW(p+2),lb);
            AddPause(TW(p+5));
            p=p+10+len;
        } else if(id==0x15){
            int tps=TW(p); int pause=TW(p+2); int lb=TB(p+4); int len=T3(p+5);
            AddBlock(p+8,len,0);
            for(int i=0;i<len;i++){
                int b=TB(p+8+i);
                int nb=8; if(i==len-1) if(lb>0) nb=lb;
                for(int k=0;k<nb;k++){
                    if(((b<<k)&128)!=0) AddPulse(2,tps); else AddPulse(1,tps);
                }
            }
            AddPause(pause);
            p=p+8+len;
        } else if(id==0x18) p=p+4+T4(p);
        else if(id==0x19) p=p+4+T4(p);
        else if(id==0x20){
            int ms=TW(p);
            if(ms==0) AddPulse(3,0); else AddPulse(1,ms*3500);
            p=p+2;
        } else if(id==0x21) p=p+1+TB(p);
        else if(id==0x22){ }
        else if(id==0x23) p=p+2;
        else if(id==0x24){ loopCount=TW(p); p=p+2; loopStart=p; }
        else if(id==0x25){
            if(loopCount>1){ loopCount--; p=loopStart; }
        }
        else if(id==0x26) p=p+2+TW(p)*2;
        else if(id==0x27){ }
        else if(id==0x28) p=p+2+TW(p);
        else if(id==0x2a){ if(model==0) AddPulse(3,0); p=p+4; }
        else if(id==0x2b){ if(TB(p+4)!=0) AddPulse(2,0); else AddPulse(1,0); p=p+5; }
        else if(id==0x30) p=p+1+TB(p);
        else if(id==0x31) p=p+2+TB(p+1);
        else if(id==0x32) p=p+2+TW(p);
        else if(id==0x33) p=p+1+TB(p)*3;
        else if(id==0x35) p=p+20+T4(p+16);
        else if(id==0x5a) p=p+9;
        else {
            // unknown: the TZX 1.10 rule is a 4 byte length after the ID
            p=p+4+T4(p);
        }
    }
    return 1;
}

void TapeRewind(){
    tapeBlk=0; tpIdx=0; tpRem=0; tapePlaying=0; tapeLevel=0;
}

// the level at the start of pulse tpIdx, and its length
void TapeEnterPulse(){
    int pv=tpul[tpIdx];
    int kind=pv&3;
    tpRem=pv>>2;
    if(kind==0) tapeLevel=1-tapeLevel;
    else if(kind==1) tapeLevel=0;
    else if(kind==2) tapeLevel=1;
    else { tapePlaying=0; tapeAutoStop=0; }
    while(tapeBlk+1<nBlk){
        if(blkPul[tapeBlk+1]>tpIdx) break;
        tapeBlk++;
    }
}

void TapePlay(){
    if(tapeLoaded==0) return;
    if(tpIdx>=tpN) return;
    if(tpRem<=0){
        if((tpul[tpIdx]&3)==3) tpIdx++;
        if(tpIdx>=tpN) return;
        tapePlaying=1;
        TapeEnterPulse();
    }
    tapePlaying=1;
    tapeLastT=zT;
}

void TapeStop(){
    tapePlaying=0;
}

// plays the tape up to the CPU's T-state
void TapeUpdate(){
    if(tapePlaying==0){ tapeLastT=zT; return; }
    int dt=zT-tapeLastT;
    tapeLastT=zT;
    while(dt>=tpRem){
        dt=dt-tpRem;
        tpIdx++;
        if(tpIdx>=tpN){ tapePlaying=0; tpRem=0; return; }
        int old=tapeLevel;
        TapeEnterPulse();
        if(tapeLevel!=old) SpeakerEvent(zT-dt);
        if(tapePlaying==0) return;
    }
    tpRem=tpRem-dt;
}

// moves the tape to the start of block b without playing
void TapeSeekBlock(int b){
    tapeBlk=b;
    if(b>=nBlk){ tpIdx=tpN; tpRem=0; return; }
    tpIdx=blkPul[b]; tpRem=0;
}

// The end of the tape: the signal falls silent, which ends the last pulse
// with one more edge (loaders time the last bit to it; tapes whose last
// block has no pause need it).
void TapeEnd(){
    AddPulse(0,3500);
    AddPulse(1,3500*100);
}

// Takes the tape file from fbuf/fbLen (zxsnap.h's file buffer, which it
// then owns).
int LoadTape(char* name){
    if(fbLen<=0) return 0;
    if(tdatLen>0) free((void*)tdat);
    if(tpCap>0) free((void*)tpul);
    tdat=fbuf;
    tdatLen=fbLen;
    fbLen=0;                  // the buffer is the tape's now
    // pass 1 counts the pulses, pass 2 stores them
    tpCap=0; tpN=0; nBlk=0;
    int tzx=ParseTzx();
    if(tzx==0) ParseTap();
    TapeEnd();
    tpCap=tpN+1;
    tpul=(int*)malloc(tpCap*4);
    tpN=0; nBlk=0;
    if(tzx!=0) ParseTzx(); else ParseTap();
    TapeEnd();
    tapeLoaded=1;
    TapeRewind();
    int i=0;
    while(name[i]!=0){ if(i<255) tapeName[i]=name[i]; i++; }
    if(i>255) i=255;
    tapeName[i]=0;
    printf("tape %s: %d blocks, %d pulses\n",name,nBlk,tpN);
    return 1;
}

// ---- loader detection ----------------------------------------------------------
// A game's own loader polls port FE in a tight loop. When the same IN runs
// many times close together the tape is started; when that stops for a
// second, a tape started this way is stopped again (as FUSE does).
int feLastT=0;
int feLastPC=-1;
int feCount=0;
int autoPlay=0;           // 1 = the tape was started by the detector
int loaderFrame=0;        // frameNo when a loader was last seen polling

void LoaderDetect(){
    if(tapeLoaded==0) return;
    int dt=zT-feLastT;
    int near=0;
    if(zPC==feLastPC) if(dt>=0) if(dt<1500) near=1;
    if(near!=0) feCount++; else feCount=0;
    feLastT=zT; feLastPC=zPC;
    if(feCount<40) return;
    loaderFrame=frameNo;
    if(tapePlaying==0) if(tpIdx<tpN){ TapePlay(); autoPlay=1; }
}

// once a frame
void LoaderCheck(){
    feLastT=feLastT-frameT;
    if(autoPlay==0) return;
    if(tapePlaying==0){ autoPlay=0; return; }
    if(frameNo-loaderFrame>50){ TapeStop(); autoPlay=0; }
}

// ---- ROM traps ----------------------------------------------------------------
// Called at the RET NZ of LD-BYTES (0x056B) with the 48 BASIC ROM paged in:
// A' = expected flag, carry of F' = load (1) or verify (0), IX = address,
// DE = length. Loads the next block at once and returns through the RET at
// 0x05E2, as FUSE does. Returns 0 to let the ROM go on (and start the tape
// in real time when the block is not a standard one).
int TrapLoad(){
    if(tapeLoaded==0) return 0;
    if(rp[0]!=basicRom*16384) return 0;
    if(tapePlaying!=0) return 0;
    int b=tapeBlk;
    if(b<nBlk) if(tpIdx>blkPul[b]) b++;
    while(b<nBlk){ if(blkPul[b]<tpN) break; b++; }
    if(b>=nBlk) return 0;
    int de=(zD<<8)|zE;
    if(flashLoad==0 || blkStd[b]==0 || blkLen[b]!=de+2){
        TapeSeekBlock(b);
        TapePlay();
        autoPlay=1; loaderFrame=frameNo;
        return 0;
    }
    int dat=blkDat[b];
    int len=blkLen[b];
    int verify=1-(zF2&1);
    int ix=(zXH<<8)|zXL;
    int read=len-1;
    if(read>de) read=de;
    zPC=0x05e2;
    TapeSeekBlock(b+1);
    if(len==0){ zL=1; zF2=1; zF=zF&0xfe; return 1; }
    int flag=zA2;
    zA=0;
    int par=TB(dat);
    zL=par;
    zA2=1; zF2=0x45;
    int i=0;
    int ok=0;
    if(par==flag){
        zL=TB(dat+read);
        ok=1;
        while(i<read){
            int v=TB(dat+1+i);
            par=par^v;
            int a=(ix+i)&65535;
            if(verify!=0){
                if(RD(a)!=v){ zL=v; ok=0; break; }
            } else WR(a,v);
            i++;
        }
        if(ok!=0){
            if(de==i){
                if(read+1<len){
                    par=par^TB(dat+1+read);
                    zA=par;
                    // CP 1: carry set when A==0 (parity matches)
                    int t=zA-1;
                    zF=((t>>8)&1)|2|(t&0x80)|(1&0x28);
                    if((t&255)==0) zF=zF|0x40;
                    if(zA==0) zF=zF|0x10;
                    zB=0xb0;
                } else ok=0;
            } else ok=0;
        }
    }
    if(ok==0){
        zB=0; zL=1; zF=zF&0xfe;
    }
    zC=1;
    zH=par&255;
    de=(de-i)&65535; zD=de>>8; zE=de&255;
    ix=(ix+i)&65535; zXH=ix>>8; zXL=ix&255;
    return 1;
}

// SAVE: at the EX AF,AF' of SA-BYTES (0x04D0) appends the block to
// zxsaved.tap and returns through 0x053E.
int TrapSave(){
    if(rp[0]!=basicRom*16384) return 0;
    int de=(zD<<8)|zE;
    int ix=(zXH<<8)|zXL;
    FILE* f=fopen("zxsaved.tap","ab");
    if(f==0) return 0;
    char* b=(char*)malloc(de+4);
    int len=de+2;
    b[0]=len&255; b[1]=(len>>8)&255;
    int par=zA;
    b[2]=zA;
    for(int i=0;i<de;i++){ int v=RD((ix+i)&65535); par=par^v; b[3+i]=v; }
    b[3+de]=par;
    fwrite((void*)b,1,de+4,f);
    fclose(f);
    free((void*)b);
    printf("saved a block of %d bytes to zxsaved.tap\n",de);
    zPC=0x053e;
    return 1;
}
