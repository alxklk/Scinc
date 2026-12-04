// zxdisk.h - the Beta 128 disk interface: a WD1793 floppy controller with
// one drive, TR-DOS disk images (.trd, and .scl turned into one) and the
// paging of the TR-DOS ROM (zxmachine.h pages it on instruction fetches).
//
// The controller works on whole sectors, the way TR-DOS uses it: a read or
// write command makes the 256 bytes available at once through the data
// register (DRQ stays set until they are all moved), and the head steps
// without delay. The index pulse follows the disk's turning (5 turns a
// second), as TR-DOS times some waits by it. Write track (FORMAT) is read
// for the sectors it writes. Changes stay in memory: F4 opens the disk
// anew from its file.
//
// Ports, while the TR-DOS ROM is paged in: 1F command / status, 3F track,
// 5F sector, 7F data, FF system register (write: drive, side, density;
// read: bit 7 INTRQ, bit 6 DRQ).

#define DISK_SIZE 655360
char* disk;               // the image: (cylinder*sides+side)*16+sector-1, 256 bytes each
int diskIn=0;             // a disk is in drive A
int diskSides=2;
int diskCyls=80;

int fdcStatus=0;
int fdcTrack=0;
int fdcSector=1;
int fdcData=0;
int fdcType=1;            // the type of the last command (1 = seek/step)
int fdcBusy=0;
int fdcDrq=0;
int fdcIntrq=0;
int fdcErr=0;             // type 2/3 error bits: 0x10 record not found
int fdcStepDir=1;
int fdcHead=0;            // the cylinder under the head
int fdcHld=0;             // head loaded
int fdcSide=0;
int fdcDrive=0;
int fdcSys=0;
int xMode=0;              // 0 none, 1 read, 2 write, 3 read address, 4 write track
int xPos=0;               // bytes moved so far
int xLen=0;
int xOff=0;               // offset of the sector in disk
int xMulti=0;
int idBuf[6];
int wtState=0;            // write track: 0 gap, 1 ID, 2 waiting for data, 3 data
int wtCount=0;
int wtSec=0;
int wtSync=0;
int rotT=0;               // T-states into the disk's turn at the start of the frame
#define ROT_T 700000      // one turn at 300 rpm (3.5 MHz)

// an instruction fetch that may page the TR-DOS ROM in or out (Z80_M1 in
// zxmachine.h); only over the 48 BASIC ROM (on the 128K: ROM 1 selected)
void M1Slow(){
    if(mem128!=0) if((port7ffd&0x10)==0) return;
    if(trdosIn==0){ trdosIn=1; MapPages(); }
    else if(zPC>=16384){ trdosIn=0; MapPages(); }
}

void FdcReset(){
    fdcStatus=0; fdcTrack=0; fdcSector=1; fdcData=0; fdcType=1;
    fdcBusy=0; fdcDrq=0; fdcIntrq=0; fdcErr=0; fdcStepDir=1;
    fdcHead=0; fdcHld=0; fdcSide=0; xMode=0;
}

// the place of a sector in the image, -1 if there is no such sector under
// the head (the ID's track must also match the track register)
int SectorOffset(int sec){
    if(diskIn==0) return -1;
    if(sec<1 || sec>16) return -1;
    if(fdcHead>=diskCyls) return -1;
    if(fdcSide>=diskSides) return -1;
    if(fdcTrack!=fdcHead) return -1;
    return ((fdcHead*diskSides+fdcSide)*16+sec-1)*256;
}

int DiskPos(){
    int t=rotT+zT;
    while(t>=ROT_T) t-=ROT_T;
    return t;
}

void FdcDone(){
    fdcBusy=0; fdcDrq=0; fdcIntrq=1; xMode=0;
}

void FdcCommand(int c){
    if((c&0xf0)==0xd0){
        // force interrupt
        fdcBusy=0; fdcDrq=0; xMode=0; fdcType=1;
        fdcIntrq=0; if((c&0x0f)!=0) fdcIntrq=1;
        return;
    }
    if(fdcBusy!=0) return;
    fdcIntrq=0;
    fdcErr=0;
    if((c&0x80)==0){
        // type 1: restore, seek, step, step in, step out
        fdcType=1;
        int op=c>>4;
        if(op==0){ fdcHead=0; fdcTrack=0; }
        else if(op==1){
            int d=fdcData-fdcTrack;
            fdcHead+=d;
            fdcTrack=fdcData;
        } else {
            if(op>=4) if(op<=5) fdcStepDir=1;
            if(op>=6) fdcStepDir=-1;
            fdcHead+=fdcStepDir;
            if((c&0x10)!=0) fdcTrack=(fdcTrack+fdcStepDir)&255;
        }
        if(fdcHead<0) fdcHead=0;
        if(fdcHead>85) fdcHead=85;
        if((c&0x08)!=0) fdcHld=1;
        if((c&0x04)!=0) if(diskIn==0 || fdcTrack!=fdcHead) fdcErr=0x10;   // verify: seek error
        FdcDone();
        return;
    }
    fdcType=2;
    if((c&0xe0)==0x80 || (c&0xe0)==0xa0){
        // read / write sector
        xOff=SectorOffset(fdcSector);
        if(xOff<0){ fdcErr=0x10; FdcDone(); return; }
        xMode=1; if((c&0x20)!=0) xMode=2;
        xMulti=(c>>4)&1;
        xPos=0; xLen=256;
        fdcBusy=1; fdcDrq=1;
        return;
    }
    fdcType=3;
    if((c&0xf0)==0xc0){
        // read address: the ID of the next sector to pass the head
        if(diskIn==0 || fdcHead>=diskCyls || fdcSide>=diskSides){ fdcErr=0x10; FdcDone(); return; }
        int s=DiskPos()*16/ROT_T;
        idBuf[0]=fdcHead; idBuf[1]=fdcSide; idBuf[2]=s+1; idBuf[3]=1; idBuf[4]=0; idBuf[5]=0;
        fdcSector=fdcHead;
        xMode=3; xPos=0; xLen=6;
        fdcBusy=1; fdcDrq=1;
        return;
    }
    if((c&0xf0)==0xf0){
        // write track (format)
        if(diskIn==0){ fdcErr=0x10; FdcDone(); return; }
        xMode=4; xPos=0; xLen=6250;
        wtState=0; wtSync=0;
        fdcBusy=1; fdcDrq=1;
        return;
    }
    // read track: not supported
    fdcErr=0x10;
    FdcDone();
}

// the next byte of a transfer is read from the data register
int FdcReadData(){
    if(xMode==1){
        int v=disk[xOff+xPos]&255;
        xPos++;
        if(xPos>=xLen){
            if(xMulti!=0){
                fdcSector++;
                int o=SectorOffset(fdcSector);
                if(o>=0){ xOff=o; xPos=0; return v; }
            }
            FdcDone();
        }
        fdcData=v;
        return v;
    }
    if(xMode==3){
        int v=idBuf[xPos];
        xPos++;
        if(xPos>=xLen) FdcDone();
        fdcData=v;
        return v;
    }
    return fdcData;
}

// a byte of a format: the sectors' IDs and data are picked out of the raw
// stream (F5 = A1 sync mark, F7 = the CRC)
void WriteTrackByte(int v){
    if(wtState==1){
        idBuf[wtCount]=v; wtCount++;
        if(wtCount>=4){ wtSec=idBuf[2]; wtState=2; }
        return;
    }
    if(wtState==3){
        if(wtCount<256) if(wtSec>=1) if(wtSec<=16) if(fdcHead<diskCyls) if(fdcSide<diskSides)
            disk[((fdcHead*diskSides+fdcSide)*16+wtSec-1)*256+wtCount]=v;
        wtCount++;
        if(wtCount>=256) wtState=0;
        return;
    }
    if(v==0xf5){ wtSync=1; return; }
    if(wtSync!=0){
        if(v==0xfe){ wtState=1; wtCount=0; }
        if(v==0xfb) if(wtState==2){ wtState=3; wtCount=0; }
    }
    wtSync=0;
}

void FdcWriteData(int v){
    fdcData=v;
    if(xMode==2){
        disk[xOff+xPos]=v;
        xPos++;
        if(xPos>=xLen){
            if(xMulti!=0){
                fdcSector++;
                int o=SectorOffset(fdcSector);
                if(o>=0){ xOff=o; xPos=0; return; }
            }
            FdcDone();
        }
        return;
    }
    if(xMode==4){
        WriteTrackByte(v);
        xPos++;
        if(xPos>=xLen) FdcDone();
    }
}

int FdcReadStatus(){
    fdcIntrq=0;
    int s=0;
    if(diskIn==0) s=0x80;
    if(fdcType==1){
        if(fdcHld!=0) s=s|0x20;
        s=s|fdcErr;
        if(fdcHead==0) s=s|0x04;
        if(diskIn!=0) if(DiskPos()<14000) s=s|0x02;   // the index hole
    } else {
        s=s|fdcErr;
        if(fdcDrq!=0) s=s|0x02;
    }
    if(fdcBusy!=0) s=s|0x01;
    return s;
}

// a port read while TR-DOS is paged in: -1 if the port is not the Beta's
int BetaIn(int port){
    int lo=port&255;
    if(lo==0x1f) return FdcReadStatus();
    if(lo==0x3f) return fdcTrack;
    if(lo==0x5f) return fdcSector;
    if(lo==0x7f) return FdcReadData();
    if(lo==0xff){
        int v=0;
        if(fdcIntrq!=0) v=v|0x80;
        if(fdcDrq!=0) v=v|0x40;
        return v;
    }
    return -1;
}

void BetaOut(int port, int v){
    int lo=port&255;
    if(lo==0x1f) FdcCommand(v);
    else if(lo==0x3f) fdcTrack=v;
    else if(lo==0x5f) fdcSector=v;
    else if(lo==0x7f) FdcWriteData(v);
    else if(lo==0xff){
        fdcSys=v;
        fdcDrive=v&3;
        fdcSide=1; if((v&0x10)!=0) fdcSide=0;
    }
}

// the disk turns on between frames
void DiskFrame(){
    rotT+=frameT;
    while(rotT>=ROT_T) rotT-=ROT_T;
}

void InitDisk(){
    disk=(char*)malloc(DISK_SIZE);
    for(int i=0;i<DISK_SIZE;i++) disk[i]=0;
    LoadTrdos();
    FdcReset();
}

// ---- images -------------------------------------------------------------------

// fbuf holds a .trd: it goes into the drive
int InsertTrd(){
    if(fbLen<2304) return 0;
    for(int i=0;i<DISK_SIZE;i++) disk[i]=0;
    int n=fbLen; if(n>DISK_SIZE) n=DISK_SIZE;
    for(int i=0;i<n;i++) disk[i]=FB(i);
    int t=FB(0x8e3);
    diskSides=2; diskCyls=80;
    if(t==0x17){ diskCyls=40; }
    if(t==0x18){ diskSides=1; }
    if(t==0x19){ diskSides=1; diskCyls=40; }
    diskIn=1;
    return 1;
}

// fbuf holds an .scl (a TR-DOS file archive): it becomes an 80 track
// double sided disk with those files
int InsertScl(){
    if(fbLen<9) return 0;
    char* sig="SINCLAIR";
    for(int i=0;i<8;i++) if(FB(i)!=sig[i]) return 0;
    for(int i=0;i<DISK_SIZE;i++) disk[i]=0;
    int n=FB(8);
    if(n>128) return 0;
    int data=9+n*14;
    int tr=1;
    int sec=0;
    int used=0;
    for(int f=0;f<n;f++){
        int h=9+f*14;
        int e=f*16;
        for(int i=0;i<14;i++) disk[e+i]=FB(h+i);
        int len=FB(h+13);
        disk[e+14]=sec;
        disk[e+15]=tr;
        int dst=(tr*16+sec)*256;
        for(int i=0;i<len*256;i++){
            if(data+i<fbLen) if(dst+i<DISK_SIZE) disk[dst+i]=FB(data+i);
        }
        data+=len*256;
        sec+=len;
        used+=len;
        while(sec>=16){ sec-=16; tr++; }
    }
    // the disk's information sector (track 0, sector 9)
    int d=8*256;
    disk[d+0xe1]=sec;
    disk[d+0xe2]=tr;
    disk[d+0xe3]=0x16;        // 80 tracks, double sided
    disk[d+0xe4]=n;
    int left=2544-used;
    disk[d+0xe5]=left&255;
    disk[d+0xe6]=left>>8;
    disk[d+0xe7]=0x10;        // TR-DOS
    for(int i=0;i<9;i++) disk[d+0xea+i]=32;
    for(int i=0;i<8;i++) disk[d+0xf5+i]=32;
    diskSides=2; diskCyls=80;
    diskIn=1;
    return 1;
}

// starts the disk: TR-DOS from a reset runs the disk's "boot" file (as
// FUSE's auto-load: the 48 BASIC ROM selected and TR-DOS paged over it)
void BootDisk(){
    if(mem128!=0){ port7ffd=0x10; MapPages(); }
    trdosIn=1;
    MapPages();
}
