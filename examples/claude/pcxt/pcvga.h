// pcvga.h - the VGA: its registers (sequencer, graphics controller,
// attribute controller, CRT controller, DAC), its 256K of memory as four
// 64K planes, the CPU's view of them (chain-4, odd/even and planar; write
// modes 0-3, read modes 0 and 1, the latches), the status register's
// retrace timing, and drawing the picture from memory into disp.
//
// The video BIOS (INT 10h) is pcvgabios.h. The picture follows the
// registers, not a mode number: text 40/80 columns with 8 or 9 dot cells
// and any character height, 16 colour planar graphics, CGA compatible 2
// and 4 colour modes (the row scan counter in the address), 256 colours
// chained (mode 13h) or not ("mode X"). Not drawn: smooth scrolling (pel
// panning, preset row scan) and the split screen (line compare).
//
// Only what changed is drawn again: text cells whose character, attribute,
// cursor or blink state changed, and graphics lines whose memory was
// written (vDirty, in 32 byte blocks); a register or palette change draws
// everything (vFull).

#define VGA_LINE 152               // a scan line in CPU cycles (31.47 kHz)
#define VGA_ACTIVE 121             // the part of it that shows

int vplane[262144];                // plane p's byte o at (p<<16)+o
int vLatch[4];
int vSeq[8];
int vSeqIdx=0;
int vGc[16];
int vGcIdx=0;
int vCrtc[32];
int vCrtcIdx=0;
int vAc[32];
int vAcIdx=0;                      // the index, with bit 5: the palette shows
int vAcFlip=0;                     // 3C0h takes the index (0) or the data (1)
int vMisc=0;
int vFeature=0;
int vDac[768];                     // 6 bit red, green, blue
int vDacRgb[256];                  // the same as 0xFFRRGGBB
int vDacW=0;
int vDacR=0;
int vDacC=0;                       // the colour component next
int vDacState=0;
int vDacMask=255;
int vDirty[2048];
int vAnyDirty=0;
int vFull=1;
int vgaBase=0;                     // the VGA's time at cT=0, in cycles
int vFrames=0;
int vTextShown=0;                  // the last picture was text
int vTCache[16384];                // text cells drawn: what each shows
int vPal16[16];
int vSpread[256];                  // a byte's 8 bits, one per nibble

void VgaDacColor(int i)
{
    int r=vDac[i*3];
    int g=vDac[i*3+1];
    int b=vDac[i*3+2];
    r=(r<<2)|(r>>4);
    g=(g<<2)|(g>>4);
    b=(b<<2)|(b>>4);
    vDacRgb[i]=0xFF000000|(r<<16)|(g<<8)|b;
}

void VgaReset()
{
    for(int i=0;i<262144;i++)vplane[i]=0;
    for(int i=0;i<8;i++)vSeq[i]=0;
    for(int i=0;i<16;i++)vGc[i]=0;
    for(int i=0;i<32;i++)vCrtc[i]=0;
    for(int i=0;i<32;i++)vAc[i]=0;
    for(int i=0;i<4;i++)vLatch[i]=0;
    for(int i=0;i<768;i++)vDac[i]=0;
    for(int i=0;i<256;i++)VgaDacColor(i);
    for(int i=0;i<2048;i++)vDirty[i]=0;
    for(int i=0;i<16384;i++)vTCache[i]=-1;
    for(int i=0;i<256;i++)
    {
        int s=0;
        for(int k=0;k<8;k++)
        {
            if(((i>>(7-k))&1)!=0)s=s|(1<<(28-4*k));
        }
        vSpread[i]=s;
    }
    vSeqIdx=0;
    vGcIdx=0;
    vCrtcIdx=0;
    vAcIdx=0;
    vAcFlip=0;
    vMisc=0;
    vDacMask=255;
    vFull=1;
}

// ---------------------------------------------------------------- memory

// the offset of CPU address a (A0000-BFFFF) in the memory window the
// graphics controller maps, or -1
int VgaWin(int a)
{
    int mm=(vGc[6]>>2)&3;
    if(mm==0)return a-0xA0000;
    if(mm==1)
    {
        if(a<0xB0000)return a-0xA0000;
        return -1;
    }
    if(mm==2)
    {
        if(a>=0xB0000&&a<0xB8000)return a-0xB0000;
        return -1;
    }
    if(a>=0xB8000)return a-0xB8000;
    return -1;
}

void VgaMark(int po)
{
    vDirty[(po>>5)&2047]=1;
    vAnyDirty=1;
}

void VgaWrite(int a, int v)
{
    int o=VgaWin(a);
    if(o<0)return;
    int mask=vSeq[2]&15;
    int po=0;
    if((vSeq[4]&8)!=0)
    {
        // chain-4: the low two address bits pick the plane
        mask=mask&(1<<(o&3));
        po=o&0xFFFC;
    }
    else if((vSeq[4]&4)==0)
    {
        // odd/even: even addresses to planes 0 and 2, odd to 1 and 3
        if((o&1)!=0)mask=mask&10; else mask=mask&5;
        po=o&0xFFFE;
    }
    else po=o&0xFFFF;
    if(mask==0)return;
    VgaMark(po);
    // a font in plane 2 changes the text everywhere
    if((mask&4)!=0)
    {
        if((vAc[0x10]&1)==0)vFull=1;
    }
    int wm=vGc[5]&3;
    if(wm==0&&vGc[1]==0&&vGc[3]==0&&vGc[8]==255)
    {
        if((mask&1)!=0)vplane[po]=v;
        if((mask&2)!=0)vplane[65536+po]=v;
        if((mask&4)!=0)vplane[131072+po]=v;
        if((mask&8)!=0)vplane[196608+po]=v;
        return;
    }
    int rot=vGc[3]&7;
    int fn=(vGc[3]>>3)&3;
    int bm=vGc[8];
    if(wm==0||wm==3)
    {
        if(rot!=0)v=((v>>rot)|(v<<(8-rot)))&255;
    }
    if(wm==3)bm=bm&v;
    for(int p=0;p<4;p++)
    {
        if(((mask>>p)&1)==0)continue;
        int l=vLatch[p];
        if(wm==1)
        {
            vplane[(p<<16)+po]=l;
            continue;
        }
        int d=v;
        if(wm==0)
        {
            if(((vGc[1]>>p)&1)!=0)
            {
                if(((vGc[0]>>p)&1)!=0)d=255; else d=0;
            }
        }
        else if(wm==2)
        {
            if(((v>>p)&1)!=0)d=255; else d=0;
        }
        else
        {
            if(((vGc[0]>>p)&1)!=0)d=255; else d=0;
        }
        if(fn==1)d=d&l;
        else if(fn==2)d=d|l;
        else if(fn==3)d=d^l;
        vplane[(p<<16)+po]=(d&bm)|(l&(255-bm));
    }
}

int VgaRead(int a)
{
    int o=VgaWin(a);
    if(o<0)return 255;
    int po=0;
    int pl=0;
    if((vSeq[4]&8)!=0)
    {
        po=o&0xFFFC;
        pl=o&3;
    }
    else if((vGc[5]&16)!=0)
    {
        po=o&0xFFFE;
        pl=(vGc[4]&2)|(o&1);
    }
    else
    {
        po=o&0xFFFF;
        pl=vGc[4]&3;
    }
    vLatch[0]=vplane[po];
    vLatch[1]=vplane[65536+po];
    vLatch[2]=vplane[131072+po];
    vLatch[3]=vplane[196608+po];
    if((vGc[5]&8)==0)return vLatch[pl];
    // read mode 1: 1 where the pixel has the compare colour
    int r=255;
    for(int p=0;p<4;p++)
    {
        if(((vGc[7]>>p)&1)!=0)
        {
            int want=0;
            if(((vGc[2]>>p)&1)!=0)want=255;
            r=r&(255-(vLatch[p]^want));
        }
    }
    return r;
}

// ---------------------------------------------------------------- timing

int VgaVTotal()
{
    int t=vCrtc[6]|((vCrtc[7]&1)<<8)|((vCrtc[7]&0x20)<<4);
    t=t+2;
    if(t<200)t=449;
    return t;
}

int VgaVDisp()
{
    return (vCrtc[0x12]|((vCrtc[7]&2)<<7)|((vCrtc[7]&0x40)<<3))+1;
}

// moves the VGA's clock on by a frame of the machine (pcxt.cpp)
void VgaNextFrame()
{
    int f=VgaVTotal()*VGA_LINE;
    vgaBase=(vgaBase+FRAME_T)%f;
}

// 3DAh: bit 0 the display is off (blanking), bit 3 vertical retrace
int VgaStatus()
{
    int vt=VgaVTotal();
    int t=vgaBase+cT;
    if(t<0)t=0;
    t=t%(vt*VGA_LINE);
    int line=t/VGA_LINE;
    int x=t%VGA_LINE;
    int s=0;
    if(line>=VgaVDisp()||x>=VGA_ACTIVE)s=1;
    int rs=vCrtc[0x10]|((vCrtc[7]&4)<<6)|((vCrtc[7]&0x80)<<2);
    int len=((vCrtc[0x11]&15)-(rs&15))&15;
    if(len==0)len=16;
    if(line>=rs&&line<rs+len)s=9;
    return s;
}

// ---------------------------------------------------------------- ports

// a port of the VGA: 3C0-3CF, and the CRT controller and status at 3Bx
// (monochrome) or 3Dx (colour) as the misc output register says
int VgaPortOk(int port)
{
    if(port>=0x3B0&&port<0x3C0)return 1-(vMisc&1);
    if(port>=0x3D0&&port<0x3E0)return vMisc&1;
    return 1;
}

int VgaIn(int port)
{
    if(VgaPortOk(port)==0)return 255;
    switch(port)
    {
        case 0x3C0: return vAcIdx;
        case 0x3C1: return vAc[vAcIdx&31];
        case 0x3C2: return 0x10;
        case 0x3C3: return 1;
        case 0x3C4: return vSeqIdx;
        case 0x3C5: return vSeq[vSeqIdx];
        case 0x3C6: return vDacMask;
        case 0x3C7: return vDacState;
        case 0x3C8: return vDacW;
        case 0x3C9:
        {
            int v=vDac[vDacR*3+vDacC];
            vDacC++;
            if(vDacC==3)
            {
                vDacC=0;
                vDacR=(vDacR+1)&255;
            }
            return v;
        }
        case 0x3CA: return vFeature;
        case 0x3CC: return vMisc;
        case 0x3CE: return vGcIdx;
        case 0x3CF: return vGc[vGcIdx];
        case 0x3B4: return vCrtcIdx;
        case 0x3D4: return vCrtcIdx;
        case 0x3B5: return vCrtc[vCrtcIdx];
        case 0x3D5: return vCrtc[vCrtcIdx];
        case 0x3BA: { vAcFlip=0; return VgaStatus(); }
        case 0x3DA: { vAcFlip=0; return VgaStatus(); }
    }
    return 255;
}

void VgaOut(int port, int v)
{
    if(VgaPortOk(port)==0)return;
    switch(port)
    {
        case 0x3C0:
            if(vAcFlip==0)
            {
                if(((vAcIdx^v)&0x20)!=0)vFull=1;
                vAcIdx=v&0x3F;
            }
            else
            {
                int i=vAcIdx&31;
                if(i<0x15)vAc[i]=v;
                vFull=1;
            }
            vAcFlip=1-vAcFlip;
            return;
        case 0x3C2:
            vMisc=v;
            vFull=1;
            return;
        case 0x3C4: vSeqIdx=v&7; return;
        case 0x3C5:
            vSeq[vSeqIdx]=v;
            if(vSeqIdx!=2)vFull=1;
            return;
        case 0x3C6:
            vDacMask=v;
            vFull=1;
            return;
        case 0x3C7:
            vDacR=v;
            vDacC=0;
            vDacState=3;
            return;
        case 0x3C8:
            vDacW=v;
            vDacC=0;
            vDacState=0;
            return;
        case 0x3C9:
            vDac[vDacW*3+vDacC]=v&63;
            vDacC++;
            if(vDacC==3)
            {
                vDacC=0;
                VgaDacColor(vDacW);
                vDacW=(vDacW+1)&255;
                vFull=1;
            }
            return;
        case 0x3CE: vGcIdx=v&15; return;
        case 0x3CF:
            vGc[vGcIdx]=v;
            if(vGcIdx==5||vGcIdx==6)vFull=1;
            return;
        case 0x3B4: vCrtcIdx=v&31; return;
        case 0x3D4: vCrtcIdx=v&31; return;
        case 0x3B5:
        case 0x3D5:
        {
            int i=vCrtcIdx;
            if(i>0x18)return;
            // registers 0-7 are write protected (but for line compare)
            if(i<8&&(vCrtc[0x11]&0x80)!=0)
            {
                if(i!=7)return;
                v=(vCrtc[7]&0xEF)|(v&0x10);
            }
            vCrtc[i]=v;
            // the cursor is looked at for each cell anyway
            if(i<0x0A||i>0x0F||i==0x0C||i==0x0D)vFull=1;
            return;
        }
        case 0x3BA: vFeature=v; return;
        case 0x3DA: vFeature=v; return;
    }
}

// ---------------------------------------------------------------- picture

// the plane offset of memory address ma (the CRTC's counter) on row scan
// line rs: byte, word or doubleword addressing, and the CGA compatible
// substitution of address bits 13 and 14 by the row scan counter
int VgaAddr(int ma, int rs)
{
    int p=0;
    if((vCrtc[0x14]&0x40)!=0)p=ma<<2;
    else if((vCrtc[0x17]&0x40)!=0)p=ma;
    else
    {
        if((vCrtc[0x17]&0x20)!=0)p=(ma<<1)|((ma>>15)&1);
        else p=(ma<<1)|((ma>>13)&1);
    }
    if((vCrtc[0x17]&1)==0)p=(p&0xDFFF)|((rs&1)<<13);
    if((vCrtc[0x17]&2)==0)p=(p&0xBFFF)|((rs&2)<<13);
    return p&0xFFFF;
}

// the colour of a 4 bit pixel or attribute: colour plane enable, the
// palette registers, the colour select register, the DAC
void VgaPalette16()
{
    for(int i=0;i<16;i++)
    {
        int p=vAc[i&vAc[0x12]]&0x3F;
        int d=p;
        if((vAc[0x10]&0x80)!=0)d=(p&15)|((vAc[0x14]&3)<<4);
        d=d|((vAc[0x14]&0x0C)<<4);
        vPal16[i]=vDacRgb[d&vDacMask];
    }
}

// copies display line y to the next n-1 lines
void DispRepeat(int y, int n)
{
    int a=y*dispW;
    for(int k=1;k<n;k++)
    {
        int b=a+k*dispW;
        if(y+k>=dispH)return;
        for(int x=0;x<dispW;x++)disp[b+x]=disp[a+x];
    }
}

void VgaDrawText(int cols, int cw, int xs, int ys, int lines)
{
    int msl=(vCrtc[9]&31)+1;
    int rows=lines/msl;
    int start=(vCrtc[0x0C]<<8)|vCrtc[0x0D];
    int pitch=vCrtc[0x13]*2;
    int cur=(vCrtc[0x0E]<<8)|vCrtc[0x0F];
    int curOn=0;
    if((vCrtc[0x0A]&0x20)==0)
    {
        if(((vFrames>>3)&1)!=0)curOn=1;
    }
    int cs=vCrtc[0x0A]&31;
    int ce=vCrtc[0x0B]&31;
    int blink=vAc[0x10]&8;
    int phase=(vFrames>>4)&1;
    int lineGfx=vAc[0x10]&4;
    int ul=vCrtc[0x14]&31;
    int s3=vSeq[3];
    int mapA=((((s3>>5)&1)<<2)|((s3>>2)&3));
    int mapB=((((s3>>4)&1)<<2)|(s3&3));
    int fontA=131072+((mapA&3)<<14)+((mapA&4)<<11);
    int fontB=131072+((mapB&3)<<14)+((mapB&4)<<11);
    if(rows*cols>16384)rows=16384/cols;
    for(int r=0;r<rows;r++)
    {
        int ma=start+r*pitch;
        for(int c=0;c<cols;c++)
        {
            int p=VgaAddr(ma+c,0);
            int ch=vplane[p];
            int at=vplane[65536+p];
            int hide=0;
            if(blink!=0)
            {
                if((at&128)!=0&&phase!=0)hide=1;
            }
            int isCur=0;
            if(curOn!=0)
            {
                if(((ma+c)&0xFFFF)==cur)isCur=1;
            }
            int key=ch|(at<<8)|(hide<<16)|(isCur<<17);
            int ci=r*cols+c;
            if(vFull==0)
            {
                if(vTCache[ci]==key)continue;
            }
            vTCache[ci]=key;
            dispChanged=1;
            int fg=vPal16[at&15];
            int bg=0;
            if(blink!=0)bg=vPal16[(at>>4)&7]; else bg=vPal16[at>>4];
            int font=fontB;
            if((at&8)!=0)font=fontA;
            font=font+ch*32;
            int nine=0;
            if(cw==9)
            {
                if(lineGfx!=0&&ch>=0xC0&&ch<=0xDF)nine=1;
            }
            for(int y=0;y<msl;y++)
            {
                int bits=vplane[font+y];
                if(hide!=0)bits=0;
                if(y==ul)
                {
                    if((at&0x77)==1)bits=255;
                }
                if(isCur!=0)
                {
                    if(y>=cs&&y<=ce)bits=255;
                }
                int b9=0;
                if(cw==9)
                {
                    if(nine!=0)b9=bits&1;
                    if(isCur!=0)
                    {
                        if(y>=cs&&y<=ce)b9=1;
                    }
                }
                int dy=(r*msl+y)*ys;
                if(dy>=dispH)break;
                int o=dy*dispW+c*cw*xs;
                if(xs==1)
                {
                    for(int b=128;b>0;b=b>>1)
                    {
                        if((bits&b)!=0)disp[o]=fg; else disp[o]=bg;
                        o++;
                    }
                    if(cw==9)
                    {
                        if(b9!=0)disp[o]=fg; else disp[o]=bg;
                    }
                }
                else
                {
                    for(int b=128;b>0;b=b>>1)
                    {
                        int col=bg;
                        if((bits&b)!=0)col=fg;
                        disp[o]=col;
                        disp[o+1]=col;
                        o+=2;
                    }
                    if(cw==9)
                    {
                        int col=bg;
                        if(b9!=0)col=fg;
                        disp[o]=col;
                        disp[o+1]=col;
                    }
                }
                if(ys>1)
                {
                    // the cell's line, repeated (double scan)
                    int a=dy*dispW+c*cw*xs;
                    int n=cw*xs;
                    for(int k=1;k<ys;k++)
                    {
                        int bb=a+k*dispW;
                        for(int x=0;x<n;x++)disp[bb+x]=disp[a+x];
                    }
                }
            }
        }
    }
}

// a line's memory was written since the last picture
int VgaLineDirty(int pa, int pb)
{
    if(pb<pa)return 1;
    for(int k=pa>>5;k<=(pb>>5);k++)
    {
        if(vDirty[k]!=0)return 1;
    }
    return 0;
}

void VgaDrawGraphics(int cols, int xs, int ys, int lines, int sub)
{
    int msl=(vCrtc[9]&31)+1;
    int start=(vCrtc[0x0C]<<8)|vCrtc[0x0D];
    int pitch=vCrtc[0x13]*2;
    int c256=vAc[0x10]&0x40;
    int cga=vGc[5]&0x20;
    for(int ly=0;ly<lines;ly++)
    {
        int row=ly;
        int rs=0;
        if(sub!=0)
        {
            row=ly/msl;
            rs=ly%msl;
        }
        int ma=start+row*pitch;
        if(vFull==0)
        {
            if(VgaLineDirty(VgaAddr(ma,rs),VgaAddr(ma+cols-1,rs))==0)continue;
        }
        int dy=ly*ys;
        if(dy>=dispH)break;
        int o=dy*dispW;
        for(int c=0;c<cols;c++)
        {
            int p=VgaAddr(ma+c,rs);
            if(c256!=0)
            {
                // 4 pixels of a byte each, from planes 0-3
                for(int q=0;q<4;q++)
                {
                    int col=vDacRgb[vplane[(q<<16)+p]&vDacMask];
                    for(int k=0;k<xs;k++)
                    {
                        disp[o]=col;
                        o++;
                    }
                }
            }
            else if(cga!=0)
            {
                // CGA 4 colours: 4 pixels of 2 bits from plane 0, 4 from plane 1
                int b=vplane[p];
                for(int q=0;q<8;q++)
                {
                    if(q==4)b=vplane[65536+p];
                    int col=vPal16[(b>>(6-2*(q&3)))&3];
                    for(int k=0;k<xs;k++)
                    {
                        disp[o]=col;
                        o++;
                    }
                }
            }
            else
            {
                // 8 pixels of 4 bits, a bit from each plane
                int w=vSpread[vplane[p]]|(vSpread[vplane[65536+p]]<<1)|(vSpread[vplane[131072+p]]<<2)|(vSpread[vplane[196608+p]]<<3);
                for(int q=28;q>=0;q=q-4)
                {
                    int col=vPal16[(w>>q)&15];
                    for(int k=0;k<xs;k++)
                    {
                        disp[o]=col;
                        o++;
                    }
                }
            }
        }
        DispRepeat(dy,ys);
        dispChanged=1;
    }
}

// makes the picture (once a frame); the size of disp follows the mode
void VgaFrame()
{
    vFrames++;
    int gfx=vAc[0x10]&1;
    int cols=vCrtc[1]+1;
    int cw=8;
    if(gfx==0)
    {
        if((vSeq[1]&1)==0)cw=9;
    }
    int half=(vSeq[1]>>3)&1;
    int lines=VgaVDisp();
    int msl=(vCrtc[9]&31)+1;
    int ds=1;
    if((vCrtc[9]&0x80)!=0)ds=2;
    // the picture's pixels and how many display pixels each takes
    int w=cols*cw;
    int dots=cols*cw;
    if(gfx!=0)
    {
        if((vAc[0x10]&0x40)!=0)w=cols*4;
    }
    if(half!=0)dots=dots*2;
    int xs=dots/w;
    if(xs<1)xs=1;
    int sub=0;
    if((vCrtc[0x17]&3)!=3)sub=1;
    int ys=ds;
    int ln=lines/ds;
    if(gfx!=0&&sub==0)
    {
        ys=ds*msl;
        ln=lines/ys;
    }
    int dw=w*xs;
    int dh=ln*ys;
    if(dw<320||dh<200||dw>DISP_MAXW||dh>DISP_MAXH||ln<1)
    {
        // not a picture (being set up)
        dw=640;
        dh=400;
        vFull=1;
    }
    if(dw!=dispW||dh!=dispH)
    {
        dispW=dw;
        dispH=dh;
        vFull=1;
    }
    if(gfx==0&&vTextShown==0)vFull=1;
    vTextShown=1-gfx;
    if((vSeq[1]&0x20)!=0||(vAcIdx&0x20)==0||dw!=w*xs)
    {
        // the screen is off
        if(vFull!=0)
        {
            for(int i=0;i<dispW*dispH;i++)disp[i]=0xFF000000;
            dispChanged=1;
        }
        vFull=0;
        return;
    }
    VgaPalette16();
    if(vFull!=0)
    {
        for(int i=0;i<dispW*dispH;i++)disp[i]=0xFF000000;
        dispChanged=1;
    }
    if(gfx==0)VgaDrawText(cols,cw,xs,ys,ln);
    else VgaDrawGraphics(cols,xs,ys,ln,sub);
    vFull=0;
    if(vAnyDirty!=0)
    {
        for(int i=0;i<2048;i++)vDirty[i]=0;
        vAnyDirty=0;
    }
}
