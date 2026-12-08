// pchd.h - the AT's disks (pcat286.cpp). INT 13h (the BIOS extension's,
// pcat.h) for the floppies as an AT BIOS does it: by each image's own
// geometry (GLaBIOS's stops at its table's 9 sectors a track), with the
// disk change line. And the hard disk: drive C, an image file of sectors
// (as dd makes them), seen two ways: through INT 13h (DL=80h) and as an AT
// (IDE) disk at ports 1F0h-1F7h and 3F6h with IRQ 14, for systems with
// their own driver.
//
// The geometry (cylinders, heads, sectors a track) comes from the
// partition table's ends, else 4 heads and 17 sectors (an MFM disk) up to
// 34M and 16 heads and 63 sectors above. INT 41h points at the parameter
// table, CMOS says drive type 47 (its own), INT 19h boots the disk when
// drive A is empty.

char* hdBuf;
int hdSize=0;
int hdCyl=0;
int hdHeads=0;
int hdSpt=0;
int hdDirty=0;
char hdName[256];
int hdStatus=0;             // INT 13h's last status

// the image in fbuf becomes the disk (fbuf is kept as it); name: where W
// writes it; 0: too small
int HdTake(char* name)
{
    if(fbLen<512)return 0;
    hdBuf=fbuf;
    hdSize=fbLen-(fbLen%512);
    fbLen=0;
    snprintf(hdName,256,"%s",name);
    hdDirty=0;
    int sectors=hdSize/512;
    hdHeads=0;
    if(((hdBuf[510]&255)==0x55)&&((hdBuf[511]&255)==0xAA))
    {
        // the largest end head and sector of the partitions
        for(int i=0;i<4;i++)
        {
            int e=446+i*16;
            if((hdBuf[e+4]&255)==0)continue;
            int h=(hdBuf[e+5]&255)+1;
            int s=hdBuf[e+6]&63;
            if((h>hdHeads)&&(s>0))
            {
                hdHeads=h;
                hdSpt=s;
            }
        }
    }
    if(hdHeads==0)
    {
        hdHeads=4;
        hdSpt=17;
        if(sectors>1024*4*17)
        {
            hdHeads=16;
            hdSpt=63;
        }
    }
    hdCyl=sectors/(hdHeads*hdSpt);
    if(hdCyl>1024)hdCyl=1024;
    hdCount=1;
    return 1;
}

// the image from a file; 0: not there
int HdLoad(char* path)
{
    if(ReadWholeFile(path)==0)return 0;
    return HdTake(path);
}

int HdB(int i)
{
    return hdBuf[i]&255;
}

// writes the image back (the menu's W); 1 if it did
int HdSave()
{
    if((hdCount==0)||(hdDirty==0))return 0;
    FILE* f=fopen(hdName,"wb");
    if(f==0)return 0;
    fwrite((void*)hdBuf,1,hdSize,f);
    fclose(f);
    hdDirty=0;
    return 1;
}

// ---------------------------------------------------------------- INT 13h

// sector n's bytes to the PC's memory at ES:BX+o (0) or back (1)
void HdMove(int lba, int o, int dir)
{
    int b=lba*512;
    for(int i=0;i<512;i++)
    {
        int a=LIN(sb[0]+((rg[3]+o+i)&65535),1-dir);
        if(dir==0)
        {
            WR(a,HdB(b+i))
        }
        else hdBuf[b+i]=mem[a];
    }
    if(dir!=0)hdDirty=1;
}

// ---------------------------------------------------------------- the floppies' INT 13h

int fdStatus=0;

int FdInt13()
{
    int ah=rg[0]>>8;
    int al=rg[0]&255;
    int d=rg[2]&255;
    int st=0;
    if(ah==8)
    {
        // the drive's type (CMOS), its largest medium, the parameter table
        if(d>1)st=1;
        else
        {
            int t=(cmos[0x10]>>(4-4*d))&15;
            int c=39;
            int s=9;
            if(t==2)
            {
                c=79;
                s=15;
            }
            else if(t==3)c=79;
            else if(t==4)
            {
                c=79;
                s=18;
            }
            rg[3]=(rg[3]&0xFF00)|t;
            rg[1]=(c<<8)|s;
            rg[2]=0x0102;
            rg[7]=mem[0x78]|(mem[0x79]<<8);
            sr[0]=mem[0x7A]|(mem[0x7B]<<8);
            sb[0]=sr[0]<<4;
            rg[0]=rg[0]&255;
            RetFlags(0,0);
            return 1;
        }
    }
    else if(ah==0x15)
    {
        // a floppy drive with a change line
        if(d>1)SetAH(0);
        else SetAH(2);
        RetFlags(0,0);
        return 1;
    }
    else if(ah==0x16)
    {
        if((d<2)&&(dskChanged[d]!=0))
        {
            dskChanged[d]=0;
            st=6;
        }
    }
    else if(ah==1)
    {
        SetAH(fdStatus);
        RetFlags(fdStatus!=0,0);
        return 1;
    }
    else if((ah>=2)&&(ah<=5))
    {
        int c=rg[1]>>8;
        int s=rg[1]&63;
        int h=rg[2]>>8;
        int done=0;
        if((d>1)||(dskSize[d]==0))st=0x80;
        else if(dskChanged[d]!=0)
        {
            // the first access after a change says so
            dskChanged[d]=0;
            st=6;
        }
        else if(ah==5)done=al;
        else
        {
            for(int i=0;i<al;i++)
            {
                int off=SectorAt(d,c,h,s+i);
                if(off<0)
                {
                    st=4;
                    break;
                }
                for(int j=0;j<512;j++)
                {
                    int a=LIN(sb[0]+((rg[3]+i*512+j)&65535),ah==2);
                    if(ah==2)
                    {
                        WR(a,dsk[off+j])
                    }
                    else if(ah==3)dsk[off+j]=mem[a];
                }
                if(ah==3)dskDirty[d]=1;
                done++;
            }
        }
        rg[0]=done;
        cT+=1000+done*3000;
    }
    else if((ah!=0)&&(ah!=0x17)&&(ah!=0x18))st=1;
    fdStatus=st;
    mem[0x441]=st;
    SetAH(st);
    RetFlags(st!=0,0);
    return 1;
}

// INT 13h: the floppies, and DL=80h; 1 done
int Int13()
{
    int dl=rg[2]&255;
    if(dl<0x80)return FdInt13();
    if(hdCount==0)return 0;
    int ah=rg[0]>>8;
    int al=rg[0]&255;
    if(dl!=0x80)
    {
        SetAH(1);
        hdStatus=1;
        if(ah==8)rg[2]=(rg[2]&0xFF00)|hdCount;
        RetFlags(1,0);
        return 1;
    }
    int c=(rg[1]>>8)|((rg[1]&0xC0)<<2);
    int s=rg[1]&63;
    int h=rg[2]>>8;
    int st=0;
    if((ah==2)||(ah==3)||(ah==4))
    {
        int done=0;
        int lba=(c*hdHeads+h)*hdSpt+s-1;
        if((s==0)||(h>=hdHeads)||(c>=hdCyl))st=4;
        else
        {
            for(int i=0;i<al;i++)
            {
                if((lba+i+1)*512>hdSize)
                {
                    st=4;
                    break;
                }
                if(ah==2)HdMove(lba+i,i*512,0);
                else if(ah==3)HdMove(lba+i,i*512,1);
                done++;
            }
        }
        rg[0]=done;
        cT+=done*200;
    }
    else if(ah==8)
    {
        int mc=hdCyl-1;
        rg[1]=((mc&255)<<8)|((mc>>2)&0xC0)|hdSpt;
        rg[2]=((hdHeads-1)<<8)|hdCount;
    }
    else if(ah==0x15)
    {
        int n=hdCyl*hdHeads*hdSpt;
        rg[1]=n>>16;
        rg[2]=n&65535;
        SetAH(3);
        hdStatus=0;
        RetFlags(0,0);
        return 1;
    }
    else if(ah==1)
    {
        SetAH(hdStatus);
        RetFlags(hdStatus!=0,0);
        return 1;
    }
    else if((ah==0x41)||(ah>0x15))st=1;
    // 0 reset, 5 format, 9 parameters, 0Ch seek, 0Dh reset, 10h ready,
    // 11h recalibrate, 14h diagnostics: done
    hdStatus=st;
    SetAH(st);
    RetFlags(st!=0,0);
    return 1;
}

// INT 19h: drive C when drive A is empty
int Int19()
{
    if((dskSize[0]>0)||(hdCount==0))return 0;
    if((HdB(510)!=0x55)||(HdB(511)!=0xAA))return 0;
    for(int i=0;i<512;i++)mem[0x7C00+i]=HdB(i);
    rg[2]=0x80;
    ip=0x7C00;
    sr[1]=0;
    sb[1]=0;
    csb=0;
    return 2;
}

// the parameter table at INT 41h, the disk count at 40:75
void HdRomInit()
{
    mem[0x475]=hdCount;
    if(hdCount==0)return;
    int b=(AR_SEG<<4)+AR_HDP;
    for(int i=0;i<16;i++)mem[b+i]=0;
    mem[b]=hdCyl&255;
    mem[b+1]=hdCyl>>8;
    mem[b+2]=hdHeads;
    mem[b+5]=0xFF;
    mem[b+6]=0xFF;
    if(hdHeads>8)mem[b+8]=8;
    mem[b+12]=hdCyl&255;
    mem[b+13]=hdCyl>>8;
    mem[b+14]=hdSpt;
    SetVector(0x41,AR_SEG,AR_HDP);
}

// ---------------------------------------------------------------- the AT disk controller
// The task file: error/features, sector count, sector, cylinder, drive and
// head, status/command; 3F6h the device control (nIEN, reset). Read and
// write sectors, identify, set the translation (91h), and the commands that
// only answer (seek, recalibrate, verify...). Drive 1 is not there.

int ataReg[8];              // 1F0h-1F7h as written (1: features, 7: command)
int ataStat=0x50;
int ataErr=0;
int ataCtl=0;
int ataCmd=0;               // the transfer under way: 20h read, 30h write, ECh identify; 0 none
int ataBuf[512];
int ataPos=0;
int ataLeft=0;              // sectors left
int ataLba=0;
int ataHeads=0;             // the translation (91h)
int ataSpt=0;
int hdAt=NEVER;             // when IRQ 14 comes

#define ST_BSY 0x80
#define ST_RDY 0x50             // ready, seek complete
#define ST_DRQ 0x08
#define ST_ERR 0x01

void HdReset()
{
    for(int i=0;i<8;i++)ataReg[i]=0;
    ataReg[2]=1;
    ataReg[3]=1;
    ataStat=ST_RDY;
    ataErr=1;
    ataCtl=0;
    ataCmd=0;
    ataPos=0;
    ataLeft=0;
    ataHeads=hdHeads;
    ataSpt=hdSpt;
    hdAt=NEVER;
}

void HdIrq()
{
    hdAt=cT+500;
    Wake(hdAt);
}

void HdEvent()
{
    hdAt=NEVER;
    if((ataCtl&2)==0)PicIrq(14);
}

// the sector the task file names (CHS by the translation, or LBA)
int AtaSector()
{
    int cyl=ataReg[4]|(ataReg[5]<<8);
    int dh=ataReg[6];
    if((dh&0x40)!=0)return ((dh&15)<<24)|(cyl<<8)|ataReg[3];
    if((ataSpt==0)||(ataReg[3]==0))return -1;
    return (cyl*ataHeads+(dh&15))*ataSpt+ataReg[3]-1;
}

void AtaError(int e)
{
    ataErr=e;
    ataStat=ST_RDY|ST_ERR;
    ataCmd=0;
    HdIrq();
}

void AtaLoad()
{
    for(int i=0;i<512;i++)ataBuf[i]=HdB(ataLba*512+i);
    ataPos=0;
}

// IDENTIFY's 256 words
void AtaIdWord(int w, int v)
{
    ataBuf[w*2]=v&255;
    ataBuf[w*2+1]=(v>>8)&255;
}

void AtaIdText(int w, int n, char* t)
{
    int end=0;
    for(int i=0;i<n*2;i++)
    {
        int c=' ';
        if(end==0)
        {
            if(t[i]==0)end=1; else c=t[i];
        }
        // the bytes of each word swapped
        ataBuf[w*2+(i^1)]=c;
    }
}

void AtaIdentify()
{
    for(int i=0;i<512;i++)ataBuf[i]=0;
    int n=hdCyl*hdHeads*hdSpt;
    AtaIdWord(0,0x0040);
    AtaIdWord(1,hdCyl);
    AtaIdWord(3,hdHeads);
    AtaIdWord(4,512*hdSpt);
    AtaIdWord(5,512);
    AtaIdWord(6,hdSpt);
    AtaIdText(10,10,"SCINC0001");
    AtaIdText(23,4,"1.0");
    AtaIdText(27,20,"SCINC AT HARD DISK");
    AtaIdWord(49,0x0200);
    AtaIdWord(53,1);
    AtaIdWord(54,hdCyl);
    AtaIdWord(55,ataHeads);
    AtaIdWord(56,ataSpt);
    AtaIdWord(57,n&65535);
    AtaIdWord(58,n>>16);
    AtaIdWord(60,n&65535);
    AtaIdWord(61,n>>16);
    ataPos=0;
}

void AtaCommand(int c)
{
    ataReg[7]=c;
    if((hdCount==0)||((ataReg[6]&0x10)!=0))return;
    ataErr=0;
    int n=ataReg[2];
    if(n==0)n=256;
    if((c&0xF0)==0x20)
    {
        ataLba=AtaSector();
        if((ataLba<0)||((ataLba+n)*512>hdSize))
        {
            AtaError(0x10);
            return;
        }
        ataCmd=0x20;
        ataLeft=n;
        AtaLoad();
        ataStat=ST_RDY|ST_DRQ;
        HdIrq();
        return;
    }
    if((c&0xF0)==0x30)
    {
        ataLba=AtaSector();
        if((ataLba<0)||((ataLba+n)*512>hdSize))
        {
            AtaError(0x10);
            return;
        }
        ataCmd=0x30;
        ataLeft=n;
        ataPos=0;
        ataStat=ST_RDY|ST_DRQ;
        return;
    }
    if(c==0xEC)
    {
        ataCmd=0xEC;
        ataLeft=1;
        AtaIdentify();
        ataStat=ST_RDY|ST_DRQ;
        HdIrq();
        return;
    }
    if(c==0x91)
    {
        ataHeads=(ataReg[6]&15)+1;
        ataSpt=ataReg[2];
    }
    else if(((c&0xF0)!=0x10)&&((c&0xF0)!=0x70)&&((c&0xFE)!=0x40)&&(c!=0x90)&&(c!=0xEF)&&((c&0xF0)!=0xE0)&&(c!=0xF5))
    {
        // not known: aborted
        AtaError(4);
        return;
    }
    if(c==0x90)ataErr=1;
    ataCmd=0;
    ataStat=ST_RDY;
    HdIrq();
}

// a byte of the data port moved (read: ataBuf to the PC; write: in)
void AtaDataDone()
{
    if(ataPos<512)return;
    ataPos=0;
    if(ataCmd==0x30)
    {
        for(int i=0;i<512;i++)hdBuf[ataLba*512+i]=ataBuf[i];
        hdDirty=1;
    }
    ataLeft--;
    ataLba++;
    if((ataLeft<=0)||(ataCmd==0xEC))
    {
        if(ataCmd==0x30)HdIrq();
        ataCmd=0;
        ataStat=ST_RDY;
        return;
    }
    if(ataCmd==0x20)AtaLoad();
    HdIrq();
}

int HdDataIn()
{
    if((ataCmd!=0x20)&&(ataCmd!=0xEC))return 65535;
    int v=ataBuf[ataPos]|(ataBuf[ataPos+1]<<8);
    ataPos=ataPos+2;
    AtaDataDone();
    return v;
}

void HdDataOut(int v)
{
    if(ataCmd!=0x30)return;
    ataBuf[ataPos]=v&255;
    ataBuf[ataPos+1]=(v>>8)&255;
    ataPos=ataPos+2;
    AtaDataDone();
}

int HdIn(int port)
{
    if((hdCount==0)||((ataReg[6]&0x10)!=0))
    {
        // no drive (or drive 1)
        if(port==0x1F6)return ataReg[6];
        return 0;
    }
    if(port==0x3F6)return ataStat;
    int r=port&7;
    if(r==0)
    {
        if((ataCmd!=0x20)&&(ataCmd!=0xEC))return 255;
        int v=ataBuf[ataPos];
        ataPos++;
        AtaDataDone();
        return v;
    }
    if(r==1)return ataErr;
    if(r==7)return ataStat;
    return ataReg[r];
}

void HdOut(int port, int v)
{
    if(port==0x3F6)
    {
        if(((v&4)!=0)&&((ataCtl&4)==0))HdReset();
        ataCtl=v;
        return;
    }
    int r=port&7;
    if(r==0)
    {
        if(ataCmd!=0x30)return;
        ataBuf[ataPos]=v;
        ataPos++;
        AtaDataDone();
        return;
    }
    if(r==7)
    {
        AtaCommand(v);
        return;
    }
    ataReg[r]=v;
}
