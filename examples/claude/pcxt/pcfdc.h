// pcfdc.h - the floppy disk controller (NEC 765) and drives A and B.
//
// A disk is an image file held in memory: the sectors in order, cylinder
// by cylinder and side by side, 512 bytes each. The geometry comes from
// the size (160K, 180K, 320K, 360K, 720K, 1.2M, 1.44M). Sectors move
// through DMA channel 2; each command ends with IRQ 6 a little later.
// Changes stay in memory until written back (pcxt.cpp's menu, W).

#define DISK_MAX 1474560

int dsk[2949120];           // the two images, DISK_MAX each
int dskSize[2];
int dskCyl[2];
int dskHeads[2];
int dskSpt[2];
int dskDirty[2];
int dskChanged[2];          // a disk went in or out (the AT's change line)
char dskName[512];          // two names of 256

int fdcDor=0;               // digital output register (3F2h)
int fdcPcn[4];              // each drive's present cylinder
int fdcCmd[9];              // the command bytes
int fdcCmdN=0;              // bytes received
int fdcCmdLen=0;            // bytes the command takes
int fdcRes[7];              // result bytes
int fdcResN=0;
int fdcResPos=0;
int fdcSt0=0;               // for SENSE INTERRUPT
int fdcIntPending=0;        // an interrupt to report (count, after a reset: 4)
int fdcIntDrive=0;
int fdcAt=NEVER;            // when the IRQ of the running command comes
int fdcBusy=0;

int DiskGeometry(int d, int size)
{
    int c=0;
    int h=0;
    int s=0;
    if(size==163840){ c=40; h=1; s=8; }
    if(size==184320){ c=40; h=1; s=9; }
    if(size==327680){ c=40; h=2; s=8; }
    if(size==368640){ c=40; h=2; s=9; }
    if(size==737280){ c=80; h=2; s=9; }
    if(size==1228800){ c=80; h=2; s=15; }
    if(size==1474560){ c=80; h=2; s=18; }
    if(c==0)return 0;
    dskCyl[d]=c;
    dskHeads[d]=h;
    dskSpt[d]=s;
    dskSize[d]=size;
    dskChanged[d]=1;
    return 1;
}

void FdcReset()
{
    for(int i=0;i<4;i++)fdcPcn[i]=0;
    fdcCmdN=0;
    fdcResN=0;
    fdcResPos=0;
    fdcBusy=0;
    fdcAt=NEVER;
    fdcIntPending=0;
}

void FdcIrqLater(int dt)
{
    fdcAt=cT+dt;
    Wake(fdcAt);
}

// the event: the command finished
void FdcEvent()
{
    fdcAt=NEVER;
    fdcBusy=0;
    if((fdcDor&8)!=0)PicIrq(6);
}

void FdcResult7(int st0, int st1, int st2, int c, int h, int r, int n)
{
    fdcRes[0]=st0;
    fdcRes[1]=st1;
    fdcRes[2]=st2;
    fdcRes[3]=c;
    fdcRes[4]=h;
    fdcRes[5]=r;
    fdcRes[6]=n;
    fdcResN=7;
    fdcResPos=0;
}

// the offset of sector (c, h, r) in drive d's image, or -1
int SectorAt(int d, int c, int h, int r)
{
    if(dskSize[d]==0)return -1;
    if(c<0||c>=dskCyl[d])return -1;
    if(h>=dskHeads[d])return -1;
    if(r<1||r>dskSpt[d])return -1;
    return d*DISK_MAX+((c*dskHeads[d]+h)*dskSpt[d]+r-1)*512;
}

// READ DATA (write=0) or WRITE DATA (write=1)
void FdcTransfer(int write)
{
    int d=fdcCmd[1]&3;
    int h=(fdcCmd[1]>>2)&1;
    int c=fdcCmd[2];
    int r=fdcCmd[4];
    int eot=fdcCmd[6];
    int mt=fdcCmd[0]&128;
    int st0=d|(h<<2);
    int st1=0;
    int st2=0;
    if(d>1||dskSize[d]==0)
    {
        // no disk: not ready
        FdcResult7(st0|0x48,0,0,c,fdcCmd[3],r,fdcCmd[5]);
        FdcIrqLater(2000);
        return;
    }
    if(fdcPcn[d]!=c)st2=st2|0x10;       // wrong cylinder
    int n=0;
    int done=0;
    while(done==0)
    {
        int off=SectorAt(d,fdcPcn[d],h,r);
        if(off<0)
        {
            // no such sector
            st0=st0|0x40;
            st1=st1|4;
            break;
        }
        for(int i=0;i<512;i++)
        {
            if(write==0)
            {
                if(DmaByte(2,dsk[off+i],0)<0)
                {
                    done=2;
                    break;
                }
            }
            else
            {
                int v=DmaByte(2,0,1);
                if(v<0)
                {
                    done=2;
                    break;
                }
                dsk[off+i]=v;
                dskDirty[d]=1;
            }
            if(dmaTc!=0)
            {
                if(i==511)done=1;
            }
        }
        if(done==2)
        {
            // the DMA channel is masked: overrun
            st0=st0|0x40;
            st1=st1|0x10;
            break;
        }
        n++;
        // the next sector: past the end of the track, the other side (MT)
        // or the next cylinder
        if(r==eot)
        {
            r=1;
            if(mt!=0&&h==0&&dskHeads[d]>1)
            {
                h=1;
                st0=(st0&~4)|4;
            }
            else
            {
                h=0;
                c=c+1;
                if(done==0)
                {
                    // end of cylinder without terminal count
                    st0=st0|0x40;
                    st1=st1|0x80;
                    break;
                }
            }
        }
        else r=r+1;
    }
    FdcResult7(st0,st1,st2,c,h,r,fdcCmd[5]);
    FdcIrqLater(1000+n*200);
}

void FdcFormat()
{
    int d=fdcCmd[1]&3;
    int h=(fdcCmd[1]>>2)&1;
    int sc=fdcCmd[3];
    int fill=fdcCmd[5];
    int st0=d|(h<<2);
    if(d>1||dskSize[d]==0)
    {
        FdcResult7(st0|0x48,0,0,0,0,0,0);
        FdcIrqLater(2000);
        return;
    }
    int c=0;
    int r=0;
    for(int i=0;i<sc;i++)
    {
        c=DmaByte(2,0,1);
        int hh=DmaByte(2,0,1);
        r=DmaByte(2,0,1);
        int nn=DmaByte(2,0,1);
        int off=SectorAt(d,c,h,r);
        if(off>=0)
        {
            for(int k=0;k<512;k++)dsk[off+k]=fill;
            dskDirty[d]=1;
        }
    }
    FdcResult7(st0,0,0,c,h,r,fdcCmd[2]);
    FdcIrqLater(20000);
}

int FdcCmdLength(int c)
{
    switch(c&31)
    {
        case 3: return 3;
        case 4: return 2;
        case 5: return 9;
        case 6: return 9;
        case 7: return 2;
        case 8: return 1;
        case 9: return 9;
        case 10: return 2;
        case 12: return 9;
        case 13: return 6;
        case 15: return 3;
    }
    return 1;
}

void FdcExecute()
{
    int c=fdcCmd[0]&31;
    int d=fdcCmd[1]&3;
    fdcResN=0;
    fdcResPos=0;
    switch(c)
    {
        case 3:
            // SPECIFY
            return;
        case 4:
        {
            // SENSE DRIVE STATUS: ST3
            int st3=d|(fdcCmd[1]&4)|0x20|0x08;     // ready, two-sided
            if(fdcPcn[d]==0)st3=st3|0x10;           // track 0
            fdcRes[0]=st3;
            fdcResN=1;
            return;
        }
        case 7:
            // RECALIBRATE
            fdcPcn[d]=0;
            fdcSt0=0x20|d;
            if(d>1)fdcSt0=0x70|d;                   // no drive: equipment check
            fdcIntPending=1;
            fdcBusy=1;
            FdcIrqLater(3000);
            return;
        case 8:
            // SENSE INTERRUPT
            if(fdcIntPending==0)
            {
                fdcRes[0]=0x80;
                fdcResN=1;
                return;
            }
            fdcRes[0]=fdcSt0;
            fdcRes[1]=fdcPcn[fdcSt0&3];
            fdcResN=2;
            fdcIntPending--;
            if(fdcIntPending>0)fdcSt0=(fdcSt0&~3)|((fdcSt0+1)&3);
            return;
        case 15:
            // SEEK
            fdcPcn[d]=fdcCmd[2];
            fdcSt0=0x20|d|(fdcCmd[1]&4);
            fdcIntPending=1;
            fdcBusy=1;
            FdcIrqLater(3000);
            return;
        case 6:
            fdcBusy=1;
            FdcTransfer(0);
            return;
        case 5:
            fdcBusy=1;
            FdcTransfer(1);
            return;
        case 10:
        {
            // READ ID: the sector under the head (the first)
            int h=(fdcCmd[1]>>2)&1;
            int st0=d|(h<<2);
            if(d>1||dskSize[d]==0)FdcResult7(st0|0x48,0,0,0,0,0,0);
            else FdcResult7(st0,0,0,fdcPcn[d],h,1,2);
            fdcBusy=1;
            FdcIrqLater(2000);
            return;
        }
        case 13:
            fdcBusy=1;
            FdcFormat();
            return;
    }
    // anything else is invalid
    fdcRes[0]=0x80;
    fdcResN=1;
}

int FdcMsr()
{
    if(fdcBusy!=0)return 0x10;
    if(fdcResN>0)return 0xD0;           // RQM, DIO (to the CPU), busy
    if(fdcCmdN>0)return 0x90;           // RQM, busy
    return 0x80;
}

void FdcWrite(int port, int v)
{
    if(port==0x3F2)
    {
        int old=fdcDor;
        fdcDor=v;
        if((old&4)==0)
        {
            if((v&4)!=0)
            {
                // out of reset: an interrupt, then four drives to sense
                FdcReset();
                fdcSt0=0xC0;
                fdcIntPending=4;
                FdcIrqLater(500);
            }
        }
        return;
    }
    if(port!=0x3F5)return;
    if(fdcBusy!=0||fdcResN>0)return;
    if(fdcCmdN==0)fdcCmdLen=FdcCmdLength(v);
    fdcCmd[fdcCmdN]=v;
    fdcCmdN++;
    if(fdcCmdN>=fdcCmdLen)
    {
        fdcCmdN=0;
        FdcExecute();
    }
}

int FdcRead(int port)
{
    if(port==0x3F4)return FdcMsr();
    if(port==0x3F5)
    {
        if(fdcBusy!=0)return 255;
        if(fdcResN==0)return 255;
        int v=fdcRes[fdcResPos];
        fdcResPos++;
        if(fdcResPos>=fdcResN)
        {
            fdcResN=0;
            fdcResPos=0;
        }
        return v;
    }
    return 255;
}

void DiskEject(int d)
{
    dskChanged[d]=1;
    dskSize[d]=0;
    dskDirty[d]=0;
}
