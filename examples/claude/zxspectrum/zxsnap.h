// zxsnap.h - snapshots: loads .SNA (48K and 128K), .Z80 (versions 1-3,
// 48K and 128K) and .SCR screens, saves .SNA.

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

int FB(int i){ if(i>=fbLen) return 0; int v=fbuf[i]; return v&255; }
int FW(int i){ return FB(i)|(FB(i+1)<<8); }

void SetBank(int bank, int src){
    int o=bank*16384;
    for(int i=0;i<16384;i++) mem[o+i]=FB(src+i);
}

// a snapshot of a 48K needs the 48K; one of a 128K runs on the 128K or the
// Pentagon (m: 0 48K, 1 128K, 2 Pentagon)
void SnapModel(int m){
    if(m==1) if(model==2) return;
    if(m!=model) SetModel(m);
}

// ---- SNA ----------------------------------------------------------------------
int LoadSna(){
    if(fbLen<49179) return 0;
    int m=0;
    if(fbLen>49179) m=1;
    SnapModel(m);
    ResetMachine();
    AyReset();
    zI=FB(0);
    zL2=FB(1); zH2=FB(2); zE2=FB(3); zD2=FB(4); zC2=FB(5); zB2=FB(6); zF2=FB(7); zA2=FB(8);
    zL=FB(9); zH=FB(10); zE=FB(11); zD=FB(12); zC=FB(13); zB=FB(14);
    zYL=FB(15); zYH=FB(16); zXL=FB(17); zXH=FB(18);
    zIFF2=(FB(19)>>2)&1; zIFF1=zIFF2;
    zR=FB(20)&127; zR7=FB(20)&128;
    zF=FB(21); zA=FB(22);
    zSP=FW(23);
    zIM=FB(25)&3;
    border=FB(26)&7;
    SetBank(5,27); SetBank(2,27+16384);
    if(m==0){
        SetBank(0,27+32768);
        MapPages();
        zPC=RD(zSP)|(RD((zSP+1)&65535)<<8);
        zSP=(zSP+2)&65535;
    } else {
        int p=49179;
        zPC=FW(p);
        port7ffd=FB(p+2);
        pagingLocked=(port7ffd>>5)&1;
        if(betaOk!=0) if(FB(p+3)!=0) trdosIn=1;   // saved inside TR-DOS
        int top=port7ffd&7;
        SetBank(top,27+32768);
        int q=p+4;
        for(int b=0;b<8;b++){
            if(b==5 || b==2 || b==top) continue;
            if(q+16384<=fbLen) SetBank(b,q);
            q+=16384;
        }
        MapPages();
    }
    return 1;
}

int SaveSna(char* name){
    FILE* f=fopen(name,"wb");
    if(f==0) return 0;
    int size=49179;
    if(mem128!=0) size=49179+4+5*16384;
    char* b=(char*)malloc(size+16);
    // the 48K format keeps PC on the stack
    int sp=zSP;
    if(model==0){
        sp=(sp-2)&65535;
        WR(sp,zPC&255);
        WR((sp+1)&65535,zPC>>8);
    }
    b[0]=zI; b[1]=zL2; b[2]=zH2; b[3]=zE2; b[4]=zD2; b[5]=zC2; b[6]=zB2; b[7]=zF2; b[8]=zA2;
    b[9]=zL; b[10]=zH; b[11]=zE; b[12]=zD; b[13]=zC; b[14]=zB;
    b[15]=zYL; b[16]=zYH; b[17]=zXL; b[18]=zXH;
    b[19]=zIFF2*4; b[20]=(zR&127)|zR7; b[21]=zF; b[22]=zA;
    b[23]=sp&255; b[24]=sp>>8; b[25]=zIM; b[26]=border;
    int top=0;
    if(mem128!=0) top=port7ffd&7;
    for(int i=0;i<16384;i++){
        b[27+i]=mem[5*16384+i];
        b[27+16384+i]=mem[2*16384+i];
        b[27+32768+i]=mem[top*16384+i];
    }
    if(mem128!=0){
        int p=49179;
        b[p]=zPC&255; b[p+1]=zPC>>8; b[p+2]=port7ffd; b[p+3]=trdosIn;
        int q=p+4;
        int nb=0;
        for(int k=0;k<8;k++){
            if(k==5 || k==2 || k==top) continue;
            if(nb<5){ for(int i=0;i<16384;i++) b[q+i]=mem[k*16384+i]; q+=16384; }
            nb++;
        }
        size=q;
    }
    fwrite((void*)b,1,size,f);
    fclose(f);
    free((void*)b);
    return 1;
}

// ---- Z80 ----------------------------------------------------------------------
// unpacks the ED ED nn bb runs of data at p (n bytes, or up to an end marker
// when n<0) into bank, or into the 48K address space when bank<0
int Unpack(int p, int n, int bank, int len){
    int o=0;
    int end=p+n;
    if(n<0) end=fbLen;
    while(o<len){
        if(p>=end) break;
        int v=FB(p);
        if(v==0xed) if(FB(p+1)==0xed){
            int cnt=FB(p+2); int x=FB(p+3);
            for(int k=0;k<cnt;k++){
                if(o<len){
                    if(bank>=0) mem[bank*16384+o]=x;
                    else { int a=16384+o; WR(a,x); }
                }
                o++;
            }
            p+=4;
            continue;
        }
        if(bank>=0) mem[bank*16384+o]=v;
        else { int a=16384+o; WR(a,v); }
        o++; p++;
    }
    return p;
}

int LoadZ80(){
    if(fbLen<30) return 0;
    int pc=FW(6);
    int ver=1;
    int hlen=0;
    int hw=0;
    if(pc==0){
        hlen=FW(30);
        ver=2; if(hlen>23) ver=3;
        hw=FB(34);
    }
    int m=0;
    if(ver==2) if(hw>=3) m=1;
    if(ver==3) if(hw>=4) m=1;
    if(ver==3) if(hw==9) m=2;    // Pentagon
    if(m==1) if(hw>=7) if(hw!=12) printf("this .z80 is for another model (%d), trying it as a 128K\n",hw);
    SnapModel(m);
    ResetMachine();
    AyReset();
    zA=FB(0); zF=FB(1); zC=FB(2); zB=FB(3); zL=FB(4); zH=FB(5);
    zSP=FW(8); zI=FB(10); zR=FB(11)&127;
    int f1=FB(12); if(f1==255) f1=1;
    zR7=(f1&1)<<7;
    border=(f1>>1)&7;
    zE=FB(13); zD=FB(14); zC2=FB(15); zB2=FB(16); zE2=FB(17); zD2=FB(18);
    zL2=FB(19); zH2=FB(20); zA2=FB(21); zF2=FB(22);
    zYL=FB(23); zYH=FB(24); zXL=FB(25); zXH=FB(26);
    zIFF1=0; if(FB(27)!=0) zIFF1=1;
    zIFF2=0; if(FB(28)!=0) zIFF2=1;
    zIM=FB(29)&3;
    if(ver==1){
        MapPages();
        zPC=pc;
        if((f1&32)!=0) Unpack(30,-1,-1,49152);
        else for(int i=0;i<49152;i++){ int a=16384+i; WR(a,FB(30+i)); }
        return 1;
    }
    zPC=FW(32);
    if(m==1){
        port7ffd=FB(35);
        pagingLocked=(port7ffd>>5)&1;
        aySel=FB(38)&15;
        for(int r=0;r<16;r++){ int v=FB(39+r)&ayMask[r]; ayR[r]=v; AyApply(r,v); }
    }
    int p=32+hlen;
    while(p+3<=fbLen){
        int len=FW(p); int page=FB(p+2);
        p+=3;
        int bank=-1;
        if(m==1){ if(page>=3) if(page<=10) bank=page-3; }
        else {
            if(page==4) bank=2;
            if(page==5) bank=0;
            if(page==8) bank=5;
        }
        if(len==0xffff){
            if(bank>=0) SetBank(bank,p);
            p+=16384;
        } else {
            if(bank>=0) Unpack(p,len,bank,16384);
            p+=len;
        }
    }
    MapPages();
    return 1;
}

// ---- SCR: a screen dump --------------------------------------------------------
int LoadScr(){
    if(fbLen<6912) return 0;
    for(int i=0;i<6912;i++) mem[scrBank*16384+i]=FB(i);
    return 1;
}
