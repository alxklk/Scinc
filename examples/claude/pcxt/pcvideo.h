// pcvideo.h - the CGA (Color Graphics Adapter): its 6845 CRT controller,
// mode and colour registers, the status port, and drawing a frame from
// video memory (B8000) into scr, 640x200 pixels (shown twice as tall), or
// 640x400 with each line twice (cgaYs 2, in a page). Only what changed is
// drawn again: text cells whose character, attribute, cursor or blink
// state changed, graphics lines whose memory was written (cgaDirty); a
// register change draws everything (cgaFull).
//
// Text: 40 or 80 columns of 8x8 characters (pcfont.h), 16 colours, blink
// or bright backgrounds, the cursor. Graphics: 320x200 in 4 colours (the
// three palettes, the background colour) and 640x200 in 2.

#define SCR_W 640
#define SCR_H 200
#define DISP_MAXW 800
#define DISP_MAXH 600

// the picture of the video card (CGA or VGA): dispW x dispH, 0xAARRGGBB
// (opaque); the CGA's is SCR_W x SCR_H, shown twice as tall
int* disp;
int dispW=SCR_W;
int dispH=SCR_H;
int* scr;                   // the same memory as disp
int dispChanged=1;          // disp was drawn on since it was last shown
int cgaYs=1;                // the lines of disp a CGA line takes
int cgaFull=1;
int cgaTCache[2000];        // text cells drawn: what each shows
int cgaRgb[16];
int cgaPal[16]={0x000000,0x0000AA,0x00AA00,0x00AAAA,0xAA0000,0xAA00AA,0xAA5500,0xAAAAAA,
                0x555555,0x5555FF,0x55FF55,0x55FFFF,0xFF5555,0xFF55FF,0xFFFF55,0xFFFFFF};
int crtc[18];
int crtcIdx=0;
int cgaMode=0x29;           // 3D8h
int cgaColor=0;             // 3D9h
int cgaFrames=0;            // for blinking

void CgaInit()
{
    for(int i=0;i<16;i++)cgaRgb[i]=cgaPal[i]|0xFF000000;
    for(int i=0;i<18;i++)crtc[i]=0;
    crtc[1]=80;
    crtc[6]=25;
    crtc[9]=7;
    crtc[10]=6;
    crtc[11]=7;
    disp=(int*)malloc(DISP_MAXW*DISP_MAXH*4);
    scr=disp;
    for(int i=0;i<SCR_W*SCR_H*cgaYs;i++)scr[i]=cgaRgb[0];
    for(int i=0;i<512;i++)cgaDirty[i]=0;
    cgaFull=1;
}

void CgaWrite(int port, int v)
{
    cgaFull=1;
    if(port==0x3D4||port==0x3D0||port==0x3D2||port==0x3D6)crtcIdx=v&31;
    else if(port==0x3D5||port==0x3D1||port==0x3D3||port==0x3D7)
    {
        if(crtcIdx<18)crtc[crtcIdx]=v;
    }
    else if(port==0x3D8)cgaMode=v;
    else if(port==0x3D9)cgaColor=v;
}

// 3DAh: bit 0 the display is off (retrace or border: past the 640 dots,
// 213 cycles, of a line), bit 3 vertical retrace
int CgaStatus()
{
    int t=cT;
    if(t<0)t=0;
    int line=(t/LINE_T)%262;
    int x=t%LINE_T;
    int s=0;
    if(line>=200||x>=213)s=1;
    if(line>=224&&line<240)s=s|8;
    return s|0xF0;
}

int CgaRead(int port)
{
    if(port==0x3DA)return CgaStatus();
    if(port==0x3D5||port==0x3D1||port==0x3D3||port==0x3D7)
    {
        if(crtcIdx>=12&&crtcIdx<18)return crtc[crtcIdx];
        return 0;
    }
    return 255;
}

void DrawText(int cols)
{
    int start=((crtc[12]<<8)|crtc[13])*2;
    int curs=((crtc[14]<<8)|crtc[15])*2;
    int blinkOn=cgaMode&32;
    int blinkPhase=(cgaFrames>>4)&1;
    int curShow=0;
    if((crtc[10]&0x60)!=0x20)
    {
        if(((cgaFrames>>3)&1)!=0)curShow=1;
    }
    int cs=crtc[10]&31;
    int ce=crtc[11]&31;
    int wide=1;
    if(cols==40)wide=2;
    for(int row=0;row<25;row++)
    {
        for(int col=0;col<cols;col++)
        {
            int a=(start+(row*cols+col)*2)&0x3FFF;
            int ch=mem[0xB8000+a];
            int at=mem[0xB8001+a];
            int fg=cgaRgb[at&15];
            int bgi=(at>>4)&15;
            int hide=0;
            if(blinkOn!=0)
            {
                bgi=bgi&7;
                if((at&128)!=0)
                {
                    if(blinkPhase!=0)hide=1;
                }
            }
            int bg=cgaRgb[bgi];
            int isCur=0;
            if(curShow!=0)
            {
                if(a==(curs&0x3FFF))isCur=1;
            }
            int key=ch|(at<<8)|(hide<<16)|(isCur<<17);
            int ci=row*cols+col;
            if(cgaFull==0)
            {
                if(cgaTCache[ci]==key)continue;
            }
            cgaTCache[ci]=key;
            dispChanged=1;
            int gi=ch*8;
            int o=row*8*SCR_W*cgaYs+col*8*wide;
            for(int y=0;y<8;y++)
            {
                int bits=pcFont[gi+y];
                if(hide!=0)bits=0;
                if(isCur!=0)
                {
                    if(y>=cs&&y<=ce)bits=255;
                }
                int p=o+y*SCR_W*cgaYs;
                int p0=p;
                if(wide==1)
                {
                    for(int b=128;b>0;b=b>>1)
                    {
                        if((bits&b)!=0)scr[p]=fg; else scr[p]=bg;
                        p++;
                    }
                }
                else
                {
                    for(int b=128;b>0;b=b>>1)
                    {
                        int c=bg;
                        if((bits&b)!=0)c=fg;
                        scr[p]=c;
                        scr[p+1]=c;
                        p+=2;
                    }
                }
                if(cgaYs==2)
                {
                    for(int x=0;x<8*wide;x++)scr[p0+SCR_W+x]=scr[p0+x];
                }
            }
        }
    }
}

// a line of graphics: its 80 bytes at off were written since last drawn
int CgaLineDirty(int off)
{
    for(int k=0;k<80;k=k+32)
    {
        if(cgaDirty[((off+k)&0x3FFF)>>5]!=0)return 1;
    }
    if(cgaDirty[((off+79)&0x3FFF)>>5]!=0)return 1;
    return 0;
}

// line y of graphics drawn: in a page, the next line of disp gets it too
void CgaLineDone(int y)
{
    dispChanged=1;
    if(cgaYs==2)
    {
        int a=y*2*SCR_W;
        for(int x=0;x<SCR_W;x++)scr[a+SCR_W+x]=scr[a+x];
    }
}

void DrawGraphics()
{
    int start=((crtc[12]<<8)|crtc[13])*2;
    if((cgaMode&16)!=0)
    {
        // 640x200, black and the foreground colour
        int fg=cgaRgb[cgaColor&15];
        int bk=cgaRgb[0];
        for(int y=0;y<200;y++)
        {
            int base=0xB8000;
            int off=(start+(y>>1)*80+(y&1)*0x2000)&0x3FFF;
            if(cgaFull==0)
            {
                if(CgaLineDirty(off)==0)continue;
            }
            int p=y*SCR_W*cgaYs;
            for(int x=0;x<80;x++)
            {
                int v=mem[base+((off+x)&0x3FFF)];
                for(int b=128;b>0;b=b>>1)
                {
                    if((v&b)!=0)scr[p]=fg; else scr[p]=bk;
                    p++;
                }
            }
            CgaLineDone(y);
        }
        return;
    }
    // 320x200 in 4 colours: the background and a palette
    int c4[4];
    c4[0]=cgaRgb[cgaColor&15];
    int hi=0;
    if((cgaColor&16)!=0)hi=8;
    if((cgaMode&4)!=0)
    {
        c4[1]=cgaRgb[3+hi];
        c4[2]=cgaRgb[4+hi];
        c4[3]=cgaRgb[7+hi];
    }
    else if((cgaColor&32)!=0)
    {
        c4[1]=cgaRgb[3+hi];
        c4[2]=cgaRgb[5+hi];
        c4[3]=cgaRgb[7+hi];
    }
    else
    {
        c4[1]=cgaRgb[2+hi];
        c4[2]=cgaRgb[4+hi];
        c4[3]=cgaRgb[6+hi];
    }
    for(int y=0;y<200;y++)
    {
        int off=(start+(y>>1)*80+(y&1)*0x2000)&0x3FFF;
        if(cgaFull==0)
        {
            if(CgaLineDirty(off)==0)continue;
        }
        int p=y*SCR_W*cgaYs;
        for(int x=0;x<80;x++)
        {
            int v=mem[0xB8000+((off+x)&0x3FFF)];
            for(int s=6;s>=0;s=s-2)
            {
                int c=c4[(v>>s)&3];
                scr[p]=c;
                scr[p+1]=c;
                p+=2;
            }
        }
        CgaLineDone(y);
    }
}

void CgaFrame()
{
    cgaFrames++;
    if(dispW!=SCR_W||dispH!=SCR_H*cgaYs)cgaFull=1;
    dispW=SCR_W;
    dispH=SCR_H*cgaYs;
    if((cgaMode&8)==0)
    {
        // video disabled: black
        if(cgaFull!=0)
        {
            for(int i=0;i<SCR_W*SCR_H*cgaYs;i++)scr[i]=cgaRgb[0];
            dispChanged=1;
        }
        cgaFull=0;
        return;
    }
    if((cgaMode&2)!=0)DrawGraphics();
    else if((cgaMode&1)!=0)DrawText(80);
    else DrawText(40);
    cgaFull=0;
    for(int i=0;i<512;i++)cgaDirty[i]=0;
}
