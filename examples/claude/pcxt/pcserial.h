// pcserial.h - COM1, an 8250 UART at 3F8h on IRQ 4, with a Microsoft
// serial mouse on it.
//
// The UART: the divisor latch, the interrupt enable and identification
// registers (received data, transmitter empty, line and modem status), the
// line and modem control (DTR, RTS, OUT2 gates the IRQ, the loopback), the
// line and modem status, and the scratch register. Bytes take the time of
// their bits at the divisor's rate.
//
// The mouse: powered by DTR and RTS; when they come on it answers 'M'.
// Its movement goes in 3 byte packets (7 bits, 1200 baud):
//   1 L R Y7 Y6 X7 X6,  0 X5..X0,  0 Y5..Y0
// with the buttons held and up to 127 counts each way. The host's movement
// (MouseMotion) adds up and goes out as fast as the line takes it.

int comDll=0x0C;            // the divisor (9600 baud after a reset)
int comDlm=0;
int comIer=0;
int comLcr=0;
int comMcr=0;
int comLsr=0x60;            // the transmitter empty
int comMsrD=0;              // the modem status's delta bits
int comScr=0;
int comRbr=0;
int comThri=0;              // the transmitter empty interrupt is pending
int comIrqOut=0;            // the UART's interrupt output, to the PIC
int comAt=NEVER;            // when the next byte arrives

int msQ[32];                // the mouse's bytes on their way
int msHead=0;
int msTail=0;
int msDx=0;                 // movement not sent yet
int msDy=0;
int msB=0;                  // the buttons: 1 left, 2 right
int msSentB=0;
int msOn=0;                 // powered (DTR and RTS)

// the time of one character at the divisor's rate (in CPU_HZ ticks)
int ComCharT()
{
    int div=(comDlm<<8)|comDll;
    if(div==0)div=65536;
    int bits=1+5+(comLcr&3)+1;
    if((comLcr&4)!=0)bits++;
    if((comLcr&8)!=0)bits++;
    // CPU_HZ / (1843200 / 16 / div) per bit
    float t=(bits*div*16.0*CPU_HZ)/1843200.0;
    return t;
}

// the interrupt to identify (IIR's value), 1 none
int ComIir()
{
    if((comIer&4)!=0&&(comLsr&0x1E)!=0)return 6;
    if((comIer&1)!=0&&(comLsr&1)!=0)return 4;
    if((comIer&2)!=0&&comThri!=0)return 2;
    if((comIer&8)!=0&&comMsrD!=0)return 0;
    return 1;
}

// the IRQ line: an interrupt pending, with OUT2 on (its rising edge)
void ComIrq()
{
    int on=0;
    if(ComIir()!=1&&(comMcr&8)!=0)on=1;
    if(on!=0&&comIrqOut==0)PicIrq(4);
    comIrqOut=on;
}

void ComSchedule(int dt)
{
    if(comAt!=NEVER)return;
    comAt=cT+dt;
    Wake(comAt);
}

void MsPush(int v)
{
    int n=(msTail+1)&31;
    if(n==msHead)return;
    msQ[msTail]=v;
    msTail=n;
}

// the next packet, when the line is free and there is something to say
void MsPacket()
{
    if(msOn==0||msHead!=msTail)return;
    if(msDx==0&&msDy==0&&msB==msSentB)return;
    int dx=msDx;
    int dy=msDy;
    if(dx>127)dx=127;
    if(dx<-127)dx=-127;
    if(dy>127)dy=127;
    if(dy<-127)dy=-127;
    msDx=msDx-dx;
    msDy=msDy-dy;
    msSentB=msB;
    int b1=0x40|((dy>>4)&0x0C)|((dx>>6)&3);
    if((msB&1)!=0)b1=b1|0x20;
    if((msB&2)!=0)b1=b1|0x10;
    MsPush(b1);
    MsPush(dx&0x3F);
    MsPush(dy&0x3F);
    ComSchedule(ComCharT());
}

// the host's mouse: movement in counts (down is +y), the buttons
void MouseMotion(int dx, int dy, int b)
{
    msDx=msDx+dx;
    msDy=msDy+dy;
    // far more than a frame can send is dropped
    if(msDx>2000)msDx=2000;
    if(msDx<-2000)msDx=-2000;
    if(msDy>2000)msDy=2000;
    if(msDy<-2000)msDy=-2000;
    msB=b;
    MsPacket();
}

// a byte arrives (the event); in loopback the UART's own come here too
void ComReceive(int v)
{
    if((comLsr&1)!=0)comLsr=comLsr|2;       // overrun
    comRbr=v;
    comLsr=comLsr|1;
    ComIrq();
}

void ComEvent()
{
    comAt=NEVER;
    if((comMcr&16)!=0)return;
    if(msHead==msTail)
    {
        MsPacket();
        return;
    }
    if((comLsr&1)!=0)
    {
        // the last byte not read yet: this one waits (no overrun here)
        ComSchedule(ComCharT()/4);
        return;
    }
    ComReceive(msQ[msHead]);
    msHead=(msHead+1)&31;
    if(msHead!=msTail)ComSchedule(ComCharT());
    else MsPacket();
}

// DTR and RTS power the mouse: on, it resets and says 'M'
void MsPower()
{
    int on=0;
    if((comMcr&3)==3&&(comMcr&16)==0)on=1;
    if(on!=0&&msOn==0)
    {
        msHead=0;
        msTail=0;
        msDx=0;
        msDy=0;
        msSentB=msB;
        MsPush('M');
        comAt=NEVER;
        ComSchedule(ComCharT()*2);
    }
    msOn=on;
}

int ComMsr()
{
    int v=0;
    if((comMcr&16)!=0)
    {
        // loopback: RTS -> CTS, DTR -> DSR, OUT1 -> RI, OUT2 -> DCD
        if((comMcr&2)!=0)v=v|0x10;
        if((comMcr&1)!=0)v=v|0x20;
        if((comMcr&4)!=0)v=v|0x40;
        if((comMcr&8)!=0)v=v|0x80;
    }
    else if(msOn!=0)v=0x30;                 // the mouse holds CTS and DSR
    return v|comMsrD;
}

void ComReset()
{
    comDll=0x0C;
    comDlm=0;
    comIer=0;
    comLcr=0;
    comMcr=0;
    comLsr=0x60;
    comMsrD=0;
    comScr=0;
    comRbr=0;
    comThri=0;
    comIrqOut=0;
    comAt=NEVER;
    msOn=0;
    msHead=0;
    msTail=0;
}

int ComIn(int port)
{
    int r=port&7;
    if(r==0)
    {
        if((comLcr&0x80)!=0)return comDll;
        int v=comRbr;
        comLsr=comLsr&~1;
        ComIrq();
        if(msHead!=msTail&&comAt==NEVER)ComSchedule(ComCharT());
        return v;
    }
    if(r==1)
    {
        if((comLcr&0x80)!=0)return comDlm;
        return comIer;
    }
    if(r==2)
    {
        int v=ComIir();
        if(v==2)
        {
            comThri=0;
            ComIrq();
        }
        return v;
    }
    if(r==3)return comLcr;
    if(r==4)return comMcr;
    if(r==5)
    {
        int v=comLsr;
        comLsr=comLsr&~0x1E;
        ComIrq();
        return v;
    }
    if(r==6)
    {
        int v=ComMsr();
        comMsrD=0;
        ComIrq();
        return v;
    }
    return comScr;
}

void ComOut(int port, int v)
{
    int r=port&7;
    if(r==0)
    {
        if((comLcr&0x80)!=0)
        {
            comDll=v;
            return;
        }
        // sent at once (the mouse takes nothing); looped back it arrives
        if((comMcr&16)!=0)ComReceive(v&((1<<(5+(comLcr&3)))-1));
        comThri=1;
        ComIrq();
        return;
    }
    if(r==1)
    {
        if((comLcr&0x80)!=0)
        {
            comDlm=v;
            return;
        }
        // enabling the transmitter's interrupt with it empty raises it
        if((v&2)!=0&&(comIer&2)==0)comThri=1;
        comIer=v&15;
        ComIrq();
        return;
    }
    if(r==3)
    {
        comLcr=v;
        return;
    }
    if(r==4)
    {
        int old=ComMsr()&0xF0;
        comMcr=v&31;
        MsPower();
        int now=ComMsr()&0xF0;
        // CTS, DSR, DCD changed; RI's trailing edge
        int d=((old^now)>>4)&0x0B;
        if((old&0x40)!=0&&(now&0x40)==0)d=d|4;
        comMsrD=comMsrD|d;
        ComIrq();
        return;
    }
    if(r==7)comScr=v;
}
