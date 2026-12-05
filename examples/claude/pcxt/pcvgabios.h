// pcvgabios.h - the VGA's BIOS. The card's ROM at C000 (made by VgaRomMake)
// holds only the fonts, the video parameter table and two stubs: the
// option ROM's start, which writes port EFh, and an INT 10h handler that
// writes port EEh and returns. The emulator does the work on those writes:
// VgaBiosInit and VgaBiosCall, here, with the CPU's registers and memory.
//
// It follows IBM's VGA BIOS and the LGPL VGABIOS (whose tables and fonts
// pcvgadata.h has): the modes 0-7 and 0Dh-13h, the cursor, pages,
// scrolling, characters and pixels in every mode, teletype, the palette and
// DAC functions (AH=10h), fonts (AH=11h), alternate select (AH=12h),
// write string (AH=13h), the display combination (AH=1Ah) and the state
// (AH=1Bh). Not there: save/restore state (AH=1Ch) and VESA.

#include "pcvgadata.h"

#define VR_SEG 0xC000
#define VR_SIZE 0x3000             // 12K
#define VR_INT10 0x0010
#define VR_FONT8 0x0100
#define VR_FONT14 0x0900
#define VR_FONT16 0x1700
#define VR_PARAM 0x2700
#define VR_STATIC 0x2E80
#define VR_SAVE 0x2EA0

// the modes: number, memory model (0 colour text, 1 mono text, 2 CGA
// graphics, 3 one plane, 4 four planes, 5 256 colours), bits a pixel, DAC
// palette (pcvgadata.h's vgaPal0-3)
int vbMode[16]={0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x0D,0x0E,0x0F,0x10,0x11,0x12,0x13,0x6A};
int vbModel[16]={0,0,0,0,2,2,2,1,4,4,3,4,3,4,5,4};
int vbBits[16]={4,4,4,4,2,2,1,4,4,4,1,4,1,4,8,4};
int vbDac[16]={2,2,2,2,1,1,1,0,1,1,0,2,2,2,3,2};
int vbMsr[8]={0x2C,0x28,0x2D,0x29,0x2A,0x2E,0x1E,0x29};

// ---------------------------------------------------------------- the ROM

void VgaRomMake()
{
    int b=VR_SEG<<4;
    for(int i=0;i<VR_SIZE;i++)mem[b+i]=0;
    mem[b]=0x55;
    mem[b+1]=0xAA;
    mem[b+2]=VR_SIZE/512;
    mem[b+3]=0xE6;                 // out 0EFh,al
    mem[b+4]=0xEF;
    mem[b+5]=0xCB;                 // retf
    mem[b+VR_INT10]=0xE6;          // out 0EEh,al
    mem[b+VR_INT10+1]=0xEE;
    mem[b+VR_INT10+2]=0xCF;        // iret
    for(int i=0;i<2048;i++)mem[b+VR_FONT8+i]=vgaFont8[i];
    for(int i=0;i<3584;i++)mem[b+VR_FONT14+i]=vgaFont14[i];
    for(int i=0;i<4096;i++)mem[b+VR_FONT16+i]=vgaFont16[i];
    for(int i=0;i<1920;i++)mem[b+VR_PARAM+i]=vgaParam[i];
    for(int i=0;i<16;i++)mem[b+VR_STATIC+i]=vgaStaticFunc[i];
    // the save pointer table: the parameter table, the rest none
    for(int i=0;i<28;i++)mem[b+VR_SAVE+i]=0;
    mem[b+VR_SAVE]=VR_PARAM&255;
    mem[b+VR_SAVE+1]=VR_PARAM>>8;
    mem[b+VR_SAVE+2]=VR_SEG&255;
    mem[b+VR_SAVE+3]=VR_SEG>>8;
    // the checksum: all bytes add up to 0
    int s=0;
    for(int i=0;i<VR_SIZE-1;i++)s=s+mem[b+i];
    mem[b+VR_SIZE-1]=(256-(s&255))&255;
}

// ---------------------------------------------------------------- helpers

int BdaB(int o){ return mem[0x400+o]; }
int BdaW(int o){ return mem[0x400+o]|(mem[0x401+o]<<8); }
void BdaSetB(int o, int v){ mem[0x400+o]=v&255; }
void BdaSetW(int o, int v)
{
    mem[0x400+o]=v&255;
    mem[0x401+o]=(v>>8)&255;
}

void SetVector(int n, int seg, int off)
{
    mem[n*4]=off&255;
    mem[n*4+1]=(off>>8)&255;
    mem[n*4+2]=seg&255;
    mem[n*4+3]=(seg>>8)&255;
}

// the PC's memory at seg:off, as the CPU sees it
int GuestB(int seg, int off)
{
    int a=((seg<<4)+(off&65535))&1048575;
    if((a>>17)==5)return VgaRead(a);
    return mem[a];
}

void GuestSetB(int seg, int off, int v)
{
    int a=((seg<<4)+(off&65535))&1048575;
    WR(a,v&255)
}

void SetAL(int v){ rg[0]=(rg[0]&0xFF00)|(v&255); }
void SetAH(int v){ rg[0]=(rg[0]&255)|((v&255)<<8); }

int VbLine(int mode)
{
    for(int i=0;i<16;i++)
    {
        if(vbMode[i]==mode)return i;
    }
    return -1;
}

int vbCur=3;                       // the mode's line in the lists above

int VbCols(){ return BdaW(0x4A); }
int VbRows(){ return BdaB(0x84)+1; }
int VbCh(){ return BdaW(0x85); }
int VbModel(){ return vbModel[vbCur]; }

// text and CGA graphics are odd/even: an even byte in plane 0, odd in 1
int OePeek(int o){ return vplane[((o&1)<<16)+(o&0xFFFE)]; }
void OePoke(int o, int v)
{
    int po=o&0xFFFE;
    vplane[((o&1)<<16)+po]=v;
    VgaMark(po);
}

// 256 colours are chained: plane o&3
int ChPeek(int o){ return vplane[((o&3)<<16)+(o&0xFFFC)]; }
void ChPoke(int o, int v)
{
    int po=o&0xFFFC;
    vplane[((o&3)<<16)+po]=v;
    VgaMark(po);
}

void PlPoke(int p, int o, int v)
{
    vplane[(p<<16)+(o&0xFFFF)]=v;
    VgaMark(o&0xFFFF);
}

// ---------------------------------------------------------------- cursor

void VbCursorRegs()
{
    int page=BdaB(0x62);
    int pos=BdaW(0x50+page*2);
    int a=BdaW(0x4E)/2+(pos>>8)*VbCols()+(pos&255);
    vCrtc[0x0E]=(a>>8)&255;
    vCrtc[0x0F]=a&255;
}

void VbSetCursorShape(int ch, int cl)
{
    BdaSetB(0x60,cl);
    BdaSetB(0x61,ch);
    int h=VbCh();
    // the CGA's 8 line cursor numbers scaled to the character height
    if((BdaB(0x89)&1)!=0&&h>8&&cl<8&&ch<0x20)
    {
        if(cl!=ch+1)ch=((ch+1)*h/8)-1;
        else ch=((cl+1)*h/8)-2;
        cl=((cl+1)*h/8)-1;
    }
    vCrtc[0x0A]=ch&0x3F;
    vCrtc[0x0B]=cl&0x1F;
}

void VbSetCursor(int page, int row, int col)
{
    BdaSetW(0x50+(page&7)*2,(row<<8)|col);
    if(page==BdaB(0x62))VbCursorRegs();
}

void VbSetPage(int page)
{
    page=page&7;
    int size=BdaW(0x4C);
    int off=page*size;
    BdaSetB(0x62,page);
    BdaSetW(0x4E,off);
    int a=off;
    if(VbModel()<2)a=off/2;
    vCrtc[0x0C]=(a>>8)&255;
    vCrtc[0x0D]=a&255;
    VbCursorRegs();
    vFull=1;
}

// ---------------------------------------------------------------- pixels

// the byte of pixel x, y in the page and the pixel's bit position
int VbPixOff(int page, int x, int y)
{
    int m=VbModel();
    if(m==2)
    {
        int o=(y>>1)*80+(y&1)*0x2000;
        if(vbBits[vbCur]==2)return o+(x>>2);
        return o+(x>>3);
    }
    if(m==5)return y*VbCols()*8+x;
    return page*BdaW(0x4C)+y*VbCols()+(x>>3);
}

void VbPixel(int page, int x, int y, int c)
{
    int m=VbModel();
    int o=VbPixOff(page,x,y);
    if(m==2)
    {
        int v=OePeek(o);
        if(vbBits[vbCur]==2)
        {
            int s=6-2*(x&3);
            if((c&0x80)!=0)v=v^((c&3)<<s);
            else v=(v&(255-(3<<s)))|((c&3)<<s);
        }
        else
        {
            int s=7-(x&7);
            if((c&0x80)!=0)v=v^((c&1)<<s);
            else v=(v&(255-(1<<s)))|((c&1)<<s);
        }
        OePoke(o,v);
        return;
    }
    if(m==5)
    {
        ChPoke(o,c&255);
        return;
    }
    int bit=0x80>>(x&7);
    for(int p=0;p<4;p++)
    {
        int v=vplane[(p<<16)+(o&0xFFFF)];
        int on=(c>>p)&1;
        if((c&0x80)!=0)
        {
            if(on!=0)v=v^bit;
        }
        else
        {
            if(on!=0)v=v|bit; else v=v&(255-bit);
        }
        PlPoke(p,o,v);
    }
}

int VbGetPixel(int page, int x, int y)
{
    int m=VbModel();
    int o=VbPixOff(page,x,y);
    if(m==2)
    {
        if(vbBits[vbCur]==2)return (OePeek(o)>>(6-2*(x&3)))&3;
        return (OePeek(o)>>(7-(x&7)))&1;
    }
    if(m==5)return ChPeek(o);
    int c=0;
    for(int p=0;p<4;p++)
    {
        if((vplane[(p<<16)+(o&0xFFFF)]&(0x80>>(x&7)))!=0)c=c|(1<<p);
    }
    return c;
}

// ---------------------------------------------------------------- characters

// the cell at row, col of a text page: its offset in planes 0 and 1
int VbCell(int page, int row, int col)
{
    return (page*BdaW(0x4C)+(row*VbCols()+col)*2)&0xFFFF;
}

void VbPutCell(int page, int row, int col, int ch, int at)
{
    int o=VbCell(page,row,col);
    vplane[o]=ch;
    if(at>=0)vplane[65536+o]=at;
    VgaMark(o);
}

// a character in graphics: the font INT 43h points at (INT 1Fh for 128-255
// in the 200 line CGA modes)
void VbGfxChar(int page, int row, int col, int ch, int c)
{
    int h=VbCh();
    int vs=mem[0x10E]|(mem[0x10F]<<8);
    int vo=(mem[0x10C]|(mem[0x10D]<<8))+ch*h;
    if(VbModel()==2&&ch>=128)
    {
        vs=mem[0x7E]|(mem[0x7F]<<8);
        vo=(mem[0x7C]|(mem[0x7D]<<8))+(ch-128)*8;
    }
    int x0=col*8;
    int y0=row*h;
    for(int y=0;y<h;y++)
    {
        int bits=GuestB(vs,vo+y);
        for(int x=0;x<8;x++)
        {
            int on=(bits>>(7-x))&1;
            if((c&0x80)!=0)
            {
                if(on!=0)VbPixel(page,x0+x,y0+y,c);
            }
            else
            {
                if(on!=0)VbPixel(page,x0+x,y0+y,c); else VbPixel(page,x0+x,y0+y,0);
            }
        }
    }
}

// n copies of ch at the cursor of page (attribute at, or the cells' own
// if at<0; the colour in graphics)
void VbWriteChars(int page, int ch, int at, int n)
{
    int pos=BdaW(0x50+(page&7)*2);
    int row=pos>>8;
    int col=pos&255;
    int cols=VbCols();
    for(int i=0;i<n;i++)
    {
        if(VbModel()<2)VbPutCell(page,row,col,ch,at);
        else
        {
            int c=at;
            if(c<0)c=rg[3]&255;
            VbGfxChar(page,row,col,ch,c);
        }
        col++;
        if(col>=cols)
        {
            col=0;
            row++;
            if(row>=VbRows())return;
        }
    }
}

// ---------------------------------------------------------------- scrolling

// one line of pixels (graphics) copied from line sy to dy, or filled with
// colour c when sy<0, for character columns c1-c2
void VbGfxLine(int dy, int sy, int c1, int c2, int c)
{
    int m=VbModel();
    int page=BdaB(0x62);
    if(m==2)
    {
        int bpc=1;
        if(vbBits[vbCur]==2)bpc=2;
        int d=VbPixOff(page,0,dy)+c1*bpc;
        int s=VbPixOff(page,0,sy)+c1*bpc;
        int n=(c2-c1+1)*bpc;
        int fill=0;
        if(bpc==2)fill=(c&3)*0x55;
        else if((c&1)!=0)fill=255;
        for(int i=0;i<n;i++)
        {
            if(sy<0)OePoke(d+i,fill); else OePoke(d+i,OePeek(s+i));
        }
        return;
    }
    if(m==5)
    {
        int d=dy*VbCols()*8+c1*8;
        int s=sy*VbCols()*8+c1*8;
        int n=(c2-c1+1)*8;
        for(int i=0;i<n;i++)
        {
            if(sy<0)ChPoke(d+i,c&255); else ChPoke(d+i,ChPeek(s+i));
        }
        return;
    }
    int d=VbPixOff(page,0,dy)+c1;
    int s=VbPixOff(page,0,sy)+c1;
    int n=c2-c1+1;
    for(int p=0;p<4;p++)
    {
        int fill=0;
        if(((c>>p)&1)!=0)fill=255;
        for(int i=0;i<n;i++)
        {
            if(sy<0)PlPoke(p,d+i,fill); else PlPoke(p,d+i,vplane[(p<<16)+((s+i)&0xFFFF)]);
        }
    }
}

// a character row: row dr gets row sr's columns c1-c2, or blanks (sr<0)
void VbRowCopy(int page, int dr, int sr, int c1, int c2, int at)
{
    if(VbModel()<2)
    {
        for(int c=c1;c<=c2;c++)
        {
            int d=VbCell(page,dr,c);
            if(sr<0)
            {
                vplane[d]=32;
                vplane[65536+d]=at;
            }
            else
            {
                int s=VbCell(page,sr,c);
                vplane[d]=vplane[s];
                vplane[65536+d]=vplane[65536+s];
            }
            VgaMark(d);
        }
        return;
    }
    int h=VbCh();
    if(VbModel()==2)h=8;
    for(int y=0;y<h;y++)
    {
        if(sr<0)VbGfxLine(dr*h+y,-1,c1,c2,at);
        else VbGfxLine(dr*h+y,sr*h+y,c1,c2,at);
    }
}

// AH=06h (up) and 07h (down): n lines (0 clears) of the window r1,c1-r2,c2
void VbScroll(int n, int at, int r1, int c1, int r2, int c2, int up)
{
    int rows=VbRows();
    int cols=VbCols();
    if(r2>=rows)r2=rows-1;
    if(c2>=cols)c2=cols-1;
    if(r1>r2||c1>c2)return;
    int h=r2-r1+1;
    if(n==0||n>h)n=h;
    int page=BdaB(0x62);
    if(up!=0)
    {
        for(int r=r1;r<=r2;r++)
        {
            if(r+n<=r2)VbRowCopy(page,r,r+n,c1,c2,at); else VbRowCopy(page,r,-1,c1,c2,at);
        }
    }
    else
    {
        for(int r=r2;r>=r1;r--)
        {
            if(r-n>=r1)VbRowCopy(page,r,r-n,c1,c2,at); else VbRowCopy(page,r,-1,c1,c2,at);
        }
    }
    cT+=n*(c2-c1+1)*8;
}

// AH=0Eh: a character as a terminal writes it
void VbTeletype(int ch, int page, int c)
{
    int pos=BdaW(0x50+page*2);
    int row=pos>>8;
    int col=pos&255;
    int cols=VbCols();
    int rows=VbRows();
    if(ch==7)
    {
        // the bell: ignored
    }
    else if(ch==8)
    {
        if(col>0)col--;
    }
    else if(ch==10)row++;
    else if(ch==13)col=0;
    else
    {
        // (ch<0: only the cursor moves on, for AH=13h)
        if(ch>=0)
        {
            if(VbModel()<2)VbPutCell(page,row,col,ch,-1);
            else VbGfxChar(page,row,col,ch,c);
        }
        col++;
    }
    if(col>=cols)
    {
        col=0;
        row++;
    }
    if(row>=rows)
    {
        // a new line at the bottom, in the attribute of the cell there
        int at=0;
        if(VbModel()<2)at=vplane[65536+VbCell(page,rows-1,col)];
        int keep=BdaB(0x62);
        BdaSetB(0x62,page);
        VbScroll(1,at,0,0,rows-1,cols-1,1);
        BdaSetB(0x62,keep);
        row=rows-1;
    }
    VbSetCursor(page,row,col);
}

// ---------------------------------------------------------------- fonts

// the plane 2 offset of character block b (0-7)
int VbBlock(int b)
{
    return ((b&3)<<14)+((b&4)<<11);
}

// n characters of h lines from seg:off, from character first, into block b
void VbLoadFont(int seg, int off, int n, int first, int b, int h)
{
    int base=131072+VbBlock(b);
    for(int i=0;i<n;i++)
    {
        int o=base+((first+i)&255)*32;
        for(int y=0;y<32;y++)
        {
            if(y<h)vplane[o+y]=GuestB(seg,off+i*h+y); else vplane[o+y]=0;
        }
    }
    vFull=1;
}

// AH=11h AL=1xh: the CRTC set for characters h lines high
void VbFontHeight(int h)
{
    int lines=VgaVDisp();
    if((vCrtc[9]&0x80)!=0)lines=lines/2;
    int rows=lines/h;
    vCrtc[9]=(vCrtc[9]&0xE0)|((h-1)&31);
    vCrtc[0x0A]=h-2;
    vCrtc[0x0B]=h-1;
    vCrtc[0x12]=(rows*h-1)&255;
    BdaSetB(0x84,rows-1);
    BdaSetW(0x85,h);
    BdaSetW(0x4C,(rows*VbCols()*2+255)&0xFF00);
    BdaSetB(0x60,h-1);
    BdaSetB(0x61,h-2);
    vFull=1;
}

void VbFontFn()
{
    int al=rg[0]&255;
    int bl=rg[3]&255;
    int fn=al&0x0F;
    if(al<0x20)
    {
        if(al==0x03)
        {
            vSeq[3]=bl;
            vFull=1;
            return;
        }
        int h=0;
        int off=0;
        if(fn==0)
        {
            VbLoadFont(sr[0],rg[5],rg[1],rg[2],bl&7,rg[3]>>8);
            h=rg[3]>>8;
        }
        else if(fn==1)
        {
            off=VR_FONT14;
            h=14;
        }
        else if(fn==2)
        {
            off=VR_FONT8;
            h=8;
        }
        else if(fn==4)
        {
            off=VR_FONT16;
            h=16;
        }
        else return;
        if(fn!=0)VbLoadFont(VR_SEG,off,256,0,bl&7,h);
        if(al>=0x10&&h>0)VbFontHeight(h);
        return;
    }
    if(al<0x30)
    {
        // fonts for graphics: INT 1Fh, INT 43h and the rows
        if(al==0x20)
        {
            SetVector(0x1F,sr[0],rg[5]);
            return;
        }
        int h=8;
        if(al==0x21)
        {
            SetVector(0x43,sr[0],rg[5]);
            h=rg[1];
        }
        else if(al==0x22)
        {
            SetVector(0x43,VR_SEG,VR_FONT14);
            h=14;
        }
        else if(al==0x23)SetVector(0x43,VR_SEG,VR_FONT8);
        else if(al==0x24)
        {
            SetVector(0x43,VR_SEG,VR_FONT16);
            h=16;
        }
        else return;
        int rows=25;
        if(bl==0)rows=rg[2]&255;
        else if(bl==1)rows=14;
        else if(bl==3)rows=43;
        BdaSetB(0x84,rows-1);
        BdaSetW(0x85,h);
        return;
    }
    if(al==0x30)
    {
        int bh=rg[3]>>8;
        int seg=VR_SEG;
        int off=0;
        if(bh==0)
        {
            off=mem[0x7C]|(mem[0x7D]<<8);
            seg=mem[0x7E]|(mem[0x7F]<<8);
        }
        else if(bh==1)
        {
            off=mem[0x10C]|(mem[0x10D]<<8);
            seg=mem[0x10E]|(mem[0x10F]<<8);
        }
        else if(bh==2||bh==5)off=VR_FONT14;
        else if(bh==3)off=VR_FONT8;
        else if(bh==4)off=VR_FONT8+128*8;
        else off=VR_FONT16;
        sr[0]=seg;
        rg[5]=off;
        rg[1]=VbCh();
        rg[2]=(rg[2]&0xFF00)|BdaB(0x84);
    }
}

// ---------------------------------------------------------------- palette

void VbPaletteFn()
{
    int al=rg[0]&255;
    int bl=rg[3]&255;
    int bh=rg[3]>>8;
    vFull=1;
    if(al==0x00)
    {
        if(bl<0x14)vAc[bl]=bh;
    }
    else if(al==0x01)vAc[0x11]=bh;
    else if(al==0x02)
    {
        for(int i=0;i<16;i++)vAc[i]=GuestB(sr[0],rg[2]+i);
        vAc[0x11]=GuestB(sr[0],rg[2]+16);
    }
    else if(al==0x03)
    {
        if(bl==0)vAc[0x10]=vAc[0x10]&0xF7;
        else if(bl==1)vAc[0x10]=vAc[0x10]|8;
    }
    else if(al==0x07)
    {
        if(bl<0x14)rg[3]=(vAc[bl]<<8)|bl;
    }
    else if(al==0x08)rg[3]=(vAc[0x11]<<8)|bl;
    else if(al==0x09)
    {
        for(int i=0;i<16;i++)GuestSetB(sr[0],rg[2]+i,vAc[i]);
        GuestSetB(sr[0],rg[2]+16,vAc[0x11]);
    }
    else if(al==0x10)
    {
        int i=rg[3]&255;
        vDac[i*3]=(rg[2]>>8)&63;
        vDac[i*3+1]=(rg[1]>>8)&63;
        vDac[i*3+2]=rg[1]&63;
        VgaDacColor(i);
    }
    else if(al==0x12)
    {
        for(int k=0;k<rg[1];k++)
        {
            int i=(rg[3]+k)&255;
            for(int j=0;j<3;j++)vDac[i*3+j]=GuestB(sr[0],rg[2]+k*3+j)&63;
            VgaDacColor(i);
        }
    }
    else if(al==0x13)
    {
        if(bl==0)
        {
            vAc[0x10]=(vAc[0x10]&0x7F)|((bh&1)<<7);
        }
        else if(bl==1)
        {
            if((vAc[0x10]&0x80)!=0)vAc[0x14]=bh&15; else vAc[0x14]=(bh&3)<<2;
        }
    }
    else if(al==0x15)
    {
        int i=rg[3]&255;
        rg[2]=(rg[2]&255)|(vDac[i*3]<<8);
        rg[1]=(vDac[i*3+1]<<8)|vDac[i*3+2];
    }
    else if(al==0x17)
    {
        for(int k=0;k<rg[1];k++)
        {
            int i=(rg[3]+k)&255;
            for(int j=0;j<3;j++)GuestSetB(sr[0],rg[2]+k*3+j,vDac[i*3+j]);
        }
    }
    else if(al==0x18)vDacMask=bl;
    else if(al==0x19)rg[3]=(rg[3]&0xFF00)|vDacMask;
    else if(al==0x1A)
    {
        int page=vAc[0x14]&15;
        if((vAc[0x10]&0x80)==0)page=(vAc[0x14]>>2)&3;
        rg[3]=(page<<8)|((vAc[0x10]>>7)&1);
    }
    else if(al==0x1B)
    {
        for(int k=0;k<rg[1];k++)
        {
            int i=(rg[3]+k)&255;
            int y=(vDac[i*3]*77+vDac[i*3+1]*151+vDac[i*3+2]*28+128)>>8;
            vDac[i*3]=y;
            vDac[i*3+1]=y;
            vDac[i*3+2]=y;
            VgaDacColor(i);
        }
    }
}

// AH=0Bh: the CGA's background and palette, on the attribute controller
void VbCgaPalette()
{
    int bh=rg[3]>>8;
    int bl=rg[3]&255;
    if(bh==0)
    {
        int c=(bl&7)|((bl&8)<<1);
        if(VbModel()==2)
        {
            vAc[0]=c;
            for(int i=1;i<4;i++)vAc[i]=(vAc[i]&0xEF)|(bl&0x10);
        }
        vAc[0x11]=c;
    }
    else
    {
        for(int i=1;i<4;i++)vAc[i]=(vAc[i]&0x10)|(i*2+(bl&1));
    }
    vFull=1;
}

// ---------------------------------------------------------------- mode set

void VbLoadDac(int pal)
{
    for(int i=0;i<768;i++)vDac[i]=0;
    for(int i=0;i<768;i++)
    {
        if(pal==3)vDac[i]=vgaPal3[i];
        else if(i<192)
        {
            if(pal==0)vDac[i]=vgaPal0[i];
            else if(pal==1)vDac[i]=vgaPal1[i];
            else vDac[i]=vgaPal2[i];
        }
    }
    for(int i=0;i<256;i++)VgaDacColor(i);
    vDacMask=255;
}

void VbSetMode(int al)
{
    int noclear=al&0x80;
    int line=VbLine(al&0x7F);
    if(line<0)return;
    vbCur=line;
    int p=vgaLineToVpti[line]*64;
    if((BdaB(0x89)&8)==0)VbLoadDac(vbDac[line]);
    for(int i=0;i<20;i++)vAc[i]=vgaParam[p+35+i];
    vAc[0x14]=0;
    vSeq[0]=3;
    for(int i=0;i<4;i++)vSeq[1+i]=vgaParam[p+5+i];
    for(int i=0;i<9;i++)vGc[i]=vgaParam[p+55+i];
    for(int i=0;i<25;i++)vCrtc[i]=vgaParam[p+10+i];
    vMisc=vgaParam[p+9];
    vAcIdx=0x20;
    vAcFlip=0;
    int model=vbModel[line];
    if(noclear==0)
    {
        if(model<2)
        {
            for(int i=0;i<65536;i=i+2)
            {
                vplane[i]=32;
                vplane[65536+i]=7;
            }
        }
        else
        {
            for(int i=0;i<65536;i++)
            {
                vplane[i]=0;
                vplane[65536+i]=0;
                vplane[131072+i]=0;
                vplane[196608+i]=0;
            }
        }
    }
    int crtcPort=0x3D4;
    if((vMisc&1)==0)crtcPort=0x3B4;
    BdaSetB(0x49,al&0x7F);
    BdaSetW(0x4A,vgaParam[p]);
    BdaSetW(0x4C,vgaParam[p+3]|(vgaParam[p+4]<<8));
    BdaSetW(0x4E,0);
    BdaSetW(0x63,crtcPort);
    BdaSetB(0x84,vgaParam[p+1]);
    BdaSetW(0x85,vgaParam[p+2]);
    BdaSetB(0x87,0x60|noclear);
    BdaSetB(0x88,0xF9);
    BdaSetB(0x89,BdaB(0x89)&0x7F);
    BdaSetB(0x8A,0x08);
    int msr=0;
    if(line<8)msr=vbMsr[line];
    BdaSetB(0x65,msr);
    if((al&0x7F)==6)BdaSetB(0x66,0x3F); else BdaSetB(0x66,0x30);
    for(int i=0;i<8;i++)BdaSetW(0x50+i*2,0);
    BdaSetB(0x62,0);
    vCrtc[0x0C]=0;
    vCrtc[0x0D]=0;
    if(model<2)
    {
        int h=vgaParam[p+2];
        int off=VR_FONT16;
        if(h==8)off=VR_FONT8;
        else if(h==14)off=VR_FONT14;
        VbLoadFont(VR_SEG,off,256,0,0,h);
        VbSetCursorShape(6,7);
    }
    else VbSetCursorShape(0x20,0);
    VbCursorRegs();
    SetVector(0x1F,VR_SEG,VR_FONT8+128*8);
    int h=vgaParam[p+2];
    if(h==14)SetVector(0x43,VR_SEG,VR_FONT14);
    else if(h==16)SetVector(0x43,VR_SEG,VR_FONT16);
    else SetVector(0x43,VR_SEG,VR_FONT8);
    // the equipment word: 80 column colour, or monochrome
    int eq=mem[0x410]&0xCF;
    if(line==7)eq=eq|0x30; else eq=eq|0x20;
    mem[0x410]=eq;
    vFull=1;
    cT+=20000;
}

// ---------------------------------------------------------------- the calls

// AH=1Bh: the functionality and state table at ES:DI
void VbState()
{
    int s=sr[0];
    int d=rg[7];
    GuestSetB(s,d,VR_STATIC&255);
    GuestSetB(s,d+1,VR_STATIC>>8);
    GuestSetB(s,d+2,VR_SEG&255);
    GuestSetB(s,d+3,VR_SEG>>8);
    for(int i=0;i<30;i++)GuestSetB(s,d+4+i,BdaB(0x49+i));
    GuestSetB(s,d+0x22,VbRows());
    GuestSetB(s,d+0x23,VbCh()&255);
    GuestSetB(s,d+0x24,0);
    GuestSetB(s,d+0x25,BdaB(0x8A));
    GuestSetB(s,d+0x26,0);
    int colors=16;
    int bits=vbBits[vbCur];
    if(vbModel[vbCur]==1)colors=0;
    else if(bits==1)colors=2;
    else if(bits==2)colors=4;
    else if(bits==8)colors=256;
    GuestSetB(s,d+0x27,colors&255);
    GuestSetB(s,d+0x28,colors>>8);
    int pages=8;
    if(vbModel[vbCur]>=2)pages=1;
    GuestSetB(s,d+0x29,pages);
    int lines=VgaVDisp();
    int code=2;
    if(lines<300)code=0;
    else if(lines<380)code=1;
    else if(lines>420)code=3;
    GuestSetB(s,d+0x2A,code);
    GuestSetB(s,d+0x2B,0);
    GuestSetB(s,d+0x2C,0);
    GuestSetB(s,d+0x2D,0x21);
    for(int i=0x2E;i<0x40;i++)GuestSetB(s,d+i,0);
    GuestSetB(s,d+0x31,3);
    SetAL(0x1B);
}

// port EEh: INT 10h
void VgaBiosCall()
{
    int ah=rg[0]>>8;
    int al=rg[0]&255;
    int bh=rg[3]>>8;
    int bl=rg[3]&255;
    cT+=300;
    switch(ah)
    {
        case 0x00:
            VbSetMode(al);
            if((al&0x7F)<=7&&(al&0x7F)!=6)SetAL(0x30);
            else if((al&0x7F)==6)SetAL(0x3F);
            else SetAL(0x20);
            return;
        case 0x01:
            VbSetCursorShape(rg[1]>>8,rg[1]&255);
            return;
        case 0x02:
            VbSetCursor(bh&7,rg[2]>>8,rg[2]&255);
            return;
        case 0x03:
            rg[2]=BdaW(0x50+(bh&7)*2);
            rg[1]=(BdaB(0x61)<<8)|BdaB(0x60);
            return;
        case 0x04:
            SetAH(0);
            return;
        case 0x05:
            VbSetPage(al);
            return;
        case 0x06:
            VbScroll(al,bh,rg[1]>>8,rg[1]&255,rg[2]>>8,rg[2]&255,1);
            return;
        case 0x07:
            VbScroll(al,bh,rg[1]>>8,rg[1]&255,rg[2]>>8,rg[2]&255,0);
            return;
        case 0x08:
        {
            if(VbModel()<2)
            {
                int pos=BdaW(0x50+(bh&7)*2);
                int o=VbCell(bh&7,pos>>8,pos&255);
                rg[0]=(vplane[65536+o]<<8)|vplane[o];
            }
            else rg[0]=0;
            return;
        }
        case 0x09:
            VbWriteChars(bh&7,al,bl,rg[1]);
            return;
        case 0x0A:
            VbWriteChars(bh&7,al,-1,rg[1]);
            return;
        case 0x0B:
            VbCgaPalette();
            return;
        case 0x0C:
            if(VbModel()>=2)VbPixel(bh&7,rg[1],rg[2],al);
            return;
        case 0x0D:
            if(VbModel()>=2)SetAL(VbGetPixel(bh&7,rg[1],rg[2]));
            return;
        case 0x0E:
            VbTeletype(al,BdaB(0x62),bl);
            return;
        case 0x0F:
            rg[0]=(VbCols()<<8)|BdaB(0x49)|(BdaB(0x87)&0x80);
            rg[3]=(BdaB(0x62)<<8)|bl;
            return;
        case 0x10:
            VbPaletteFn();
            return;
        case 0x11:
            VbFontFn();
            return;
        case 0x12:
            if(bl==0x10)
            {
                rg[3]=0x0003;
                rg[1]=(rg[1]&0xFF00)|(BdaB(0x88)&15);
            }
            else if(bl==0x20)
            {
                // the print screen handler: the BIOS's is fine
            }
            else if(bl==0x30)
            {
                int f=BdaB(0x89)&0x6F;
                if(al==0)f=f|0x80;
                else if(al==2)f=f|0x10;
                BdaSetB(0x89,f);
                SetAL(0x12);
            }
            else if(bl==0x31)
            {
                if(al==0)BdaSetB(0x89,BdaB(0x89)&0xF7); else BdaSetB(0x89,BdaB(0x89)|8);
                SetAL(0x12);
            }
            else if(bl==0x32||bl==0x35)SetAL(0x12);
            else if(bl==0x33)
            {
                if(al==0)BdaSetB(0x89,BdaB(0x89)&0xFD); else BdaSetB(0x89,BdaB(0x89)|2);
                SetAL(0x12);
            }
            else if(bl==0x34)
            {
                if(al==0)BdaSetB(0x89,BdaB(0x89)|1); else BdaSetB(0x89,BdaB(0x89)&0xFE);
                SetAL(0x12);
            }
            else if(bl==0x36)
            {
                if(al==0)vSeq[1]=vSeq[1]&0xDF; else vSeq[1]=vSeq[1]|0x20;
                vFull=1;
                SetAL(0x12);
            }
            return;
        case 0x13:
        {
            int page=bh&7;
            int keep=BdaW(0x50+page*2);
            VbSetCursor(page,rg[2]>>8,rg[2]&255);
            int o=rg[5];
            for(int i=0;i<rg[1];i++)
            {
                int ch=GuestB(sr[0],o);
                o++;
                int at=bl;
                if((al&2)!=0)
                {
                    at=GuestB(sr[0],o);
                    o++;
                }
                if(ch==7||ch==8||ch==10||ch==13)VbTeletype(ch,page,at);
                else
                {
                    VbWriteChars(page,ch,at,1);
                    VbTeletype(-1,page,at);
                }
            }
            if((al&1)==0)BdaSetW(0x50+page*2,keep);
            VbCursorRegs();
            return;
        }
        case 0x1A:
            if(al==0)
            {
                rg[3]=BdaB(0x8A)&255;
                if(rg[3]==0xFF)rg[3]=8;
                SetAL(0x1A);
            }
            else if(al==1)
            {
                BdaSetB(0x8A,bl);
                SetAL(0x1A);
            }
            return;
        case 0x1B:
            VbState();
            return;
    }
}

// port EFh: the option ROM's start (GLaBIOS calls C000:0003 at POST)
void VgaBiosInit()
{
    SetVector(0x10,VR_SEG,VR_INT10);
    SetVector(0x6D,VR_SEG,VR_INT10);
    BdaSetB(0x87,0x60);
    BdaSetB(0x88,0xF9);
    BdaSetB(0x89,0x51);
    BdaSetB(0x8A,0x08);
    BdaSetW(0xA8,VR_SAVE);
    BdaSetW(0xAA,VR_SEG);
    VbSetMode(3);
}
