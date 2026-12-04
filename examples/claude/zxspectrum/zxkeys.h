// zxkeys.h - the virtual keyboard: a window of its own with the 48K's 40
// keys and their legends, played with the mouse. Insert (or -k) opens and
// closes it.
//
//   left button     press the key while the button is down
//   CAPS / SYMBOL   a click latches the shift key for the next key pressed
//                   (click it again to let go)
//   right button    lock any key down until it is right-clicked again
//                   (to hold keys in games)
//
// Keys pressed by any means (the PC keyboard, typed text, the joystick)
// light up.

#define KB_W 680
#define KB_H 252
#define KB_PITCH 64
#define KB_KEYW 56
#define KB_KEYH 30
#define KB_ROWH 58

int kbdWin=-1;
int kbdMouse=-1;          // key held by the left button, -1 none
int kbdLatch[40];         // 1 = latched shift (until the next key is let go)
int kbdLock[40];          // 1 = locked by the right button
int kbdShown[8];          // the matrix drawn last time (-1 = redraw)
int kbdMain[40];          // key index in the matrix, in screen order

// legends in screen order (4 rows of 10), one string per kind, '\n'
// between keys: one literal each (Scinc mislinks repeated global literals).
// kbdText[kind*40+key] is the parsed legend (Scinc has no 2D arrays).
char* kbdText[200];
char* kbdSrc[5]={
    // the key's own label
    "1\n2\n3\n4\n5\n6\n7\n8\n9\n0\nQ\nW\nE\nR\nT\nY\nU\nI\nO\nP\nA\nS\nD\nF\nG\nH\nJ\nK\nL\nENTER\nCAPS SHIFT\nZ\nX\nC\nV\nB\nN\nM\nSYMBOL SHIFT\nBREAK SPACE",
    // the keyword or edit function on the key (white)
    "EDIT\nCAPS LOCK\nTRUE VID\nINV VID\n<-\nDOWN\nUP\n->\nGRAPHICS\nDELETE\nPLOT\nDRAW\nREM\nRUN\nRAND\nRETURN\nIF\nINPUT\nPOKE\nPRINT\nNEW\nSAVE\nDIM\nFOR\nGOTO\nGOSUB\nLOAD\nLIST\nLET\n\n\nCOPY\nCLEAR\nCONT\nCLS\nBORDER\nNEXT\nPAUSE\n\n",
    // SYMBOL SHIFT (red, on the key)
    "!\n@\n#\n$\n%\n&\n'\n(\n)\n_\n<=\n<>\n>=\n<\n>\nAND\nOR\nAT\n;\n\"\nSTOP\nNOT\nSTEP\nTO\nTHEN\n^\n-\n+\n=\n\n\n:\nGBP\n?\n/\n*\n,\n.\n\n",
    // extended mode (green, above the key)
    "BLUE\nRED\nMAGENTA\nGREEN\nCYAN\nYELLOW\nWHITE\n\n\nBLACK\nSIN\nCOS\nTAN\nINT\nRND\nSTR$\nCHR$\nCODE\nPEEK\nTAB\nREAD\nRESTORE\nDATA\nSGN\nABS\nSQR\nVAL\nLEN\nUSR\n\n\nLN\nEXP\nLPRINT\nLLIST\nBIN\nINKEY$\nPI\n\n",
    // extended mode + SYMBOL SHIFT (red, below the key)
    "DEF FN\nFN\nLINE\nOPEN#\nCLOSE#\nMOVE\nERASE\nPOINT\nCAT\nFORMAT\nASN\nACS\nATN\nVERIFY\nMERGE\n[\n]\nIN\nOUT\n(C)\n~\n|\n\\\n{\n}\nCIRCLE\nVAL$\nSCREEN$\nATTR\n\n\nBEEP\nINK\nPAPER\nFLASH\nBRIGHT\nOVER\nINVERSE\n\n"
};

void InitKbd(){
    // the matrix index of each key in screen order
    char* order="1234567890QWERTYUIOPASDFGHJKL\nCZXCVBNMS ";
    for(int i=0;i<40;i++){
        int c=order[i];
        int k=-1;
        if(c>='A') if(c<='Z') k=letterKey[c-'A'];
        if(c>='0') if(c<='9') k=digitKey[c-'0'];
        if(c=='\n') k=K_ENTER;
        if(c==' ') k=K_SPACE;
        kbdMain[i]=k;
        kbdLatch[i]=0; kbdLock[i]=0;
    }
    kbdMain[30]=K_CAPS;        // the C and S of the bottom row are the shifts
    kbdMain[38]=K_SYM;
    for(int t=0;t<5;t++){
        char* s=kbdSrc[t];
        int p=0;
        for(int i=0;i<40;i++){
            char* q=(char*)malloc(16);
            kbdText[t*40+i]=q;
            int n=0;
            while(s[p]!=0){
                if(s[p]=='\n') break;
                if(n<15){ q[n]=s[p]; n++; }
                p++;
            }
            q[n]=0;
            if(s[p]=='\n') p++;
        }
    }
    for(int r=0;r<8;r++) kbdShown[r]=-1;
}

int KbdX(int i){
    int row=i/10;
    int off=10;
    if(row==1) off=26;
    if(row==2) off=38;
    if(row==3) off=10;
    return off+(i%10)*KB_PITCH;
}

int KbdY(int i){ return 28+(i/10)*KB_ROWH; }

// the key (screen order) under x,y, -1 none
int KbdHit(int x, int y){
    for(int i=0;i<40;i++){
        int kx=KbdX(i);
        int ky=KbdY(i);
        if(x>=kx) if(x<kx+KB_KEYW) if(y>=ky) if(y<ky+KB_KEYH) return i;
    }
    return -1;
}

int KbdIsShift(int i){ if(i==30 || i==38) return 1; return 0; }

// Placing the window under the screen. Under a window manager
// GetWindowPos gives only the window's offset inside its frame; the real
// position arrives in 'WMOV' events (which also report that offset: those
// are skipped). How SetWindowPos maps to the real position depends on the
// WM (xfwm4: the position plus the offset; metacity differs), so the
// window is asked for once, and moved once more if it landed elsewhere.
int mainScale=2;
int mainPosX=0;
int mainPosY=0;
int mainPosKnown=0;
int kbdPosX=0;
int kbdPosY=0;
int kbdPosKnown=0;
int kbdWantX=0;
int kbdWantY=0;
int kbdSetX=0;
int kbdSetY=0;
int kbdCheck=0;
float kbdCheckAt=0;

void KbdWinMoved(int w, int x, int y){
    int ox=0;
    int oy=0;
    wsys.GetWindowPos(w,&ox,&oy);
    if(x==ox) if(y==oy) return;
    if(w==mainWin){ mainPosX=x; mainPosY=y; mainPosKnown=1; }
    if(kbdWin>=0) if(w==kbdWin){ kbdPosX=x; kbdPosY=y; kbdPosKnown=1; }
}

// puts the keyboard window under the screen (when it opens, and when the
// main window is made anew at another scale)
void KbdFollow(){
    int ox=0;
    int oy=0;
    wsys.GetWindowPos(mainWin,&ox,&oy);
    int mx=ox;               // no move seen: the frame is at 0,0 (or no WM)
    int my=oy;
    if(mainPosKnown!=0){ mx=mainPosX; my=mainPosY; }
    kbdWantX=mx;
    kbdWantY=my+SH*mainScale+ox+oy+4;
    kbdSetX=kbdWantX-ox;
    kbdSetY=kbdWantY-oy;
    wsys.SetWindowPos(kbdWin,kbdSetX,kbdSetY);
    kbdPosKnown=0;
    kbdCheck=1;
    kbdCheckAt=Time()+0.5;
}

void OpenKbd(){
    if(kbdWin>=0) return;
    kbdWin=wsys.CreateWindow(KB_W,KB_H,1,1,1);
    KbdFollow();
    for(int r=0;r<8;r++) kbdShown[r]=-1;
}

// once, half a second after opening: move the window where it was meant
// to be if the WM put it elsewhere
void KbdPlace(){
    if(kbdCheck==0) return;
    if(Time()<kbdCheckAt) return;
    kbdCheck=0;
    if(kbdPosKnown==0) return;
    int dx=kbdWantX-kbdPosX;
    int dy=kbdWantY-kbdPosY;
    if(dx*dx+dy*dy<=8) return;
    kbdSetX+=dx;
    kbdSetY+=dy;
    wsys.SetWindowPos(kbdWin,kbdSetX,kbdSetY);
}

void CloseKbd(){
    if(kbdWin<0) return;
    wsys.DeleteWindow(kbdWin);
    kbdWin=-1;
    kbdMouse=-1;
    for(int i=0;i<40;i++){ kbdLatch[i]=0; kbdLock[i]=0; }
}

void ToggleKbd(){ if(kbdWin>=0) CloseKbd(); else OpenKbd(); }

// a mouse event in the keyboard window
void KbdMouse(int type, int x, int y){
    if(type=='MLDN'){
        int i=KbdHit(x,y);
        if(i<0) return;
        if(KbdIsShift(i)!=0){ kbdLatch[i]=1-kbdLatch[i]; return; }
        kbdMouse=i;
    }
    if(type=='MLUP'){
        if(kbdMouse>=0){
            kbdMouse=-1;
            kbdLatch[30]=0; kbdLatch[38]=0;    // latched shifts go with the key
        }
    }
    if(type=='MRDN'){
        int i=KbdHit(x,y);
        if(i>=0) kbdLock[i]=1-kbdLock[i];
    }
}

// presses the keys the mouse holds (called while the matrix is built)
void KbdPress(){
    if(kbdMouse>=0) Press(kbdMain[kbdMouse]);
    for(int i=0;i<40;i++){
        if(kbdLatch[i]!=0) Press(kbdMain[i]);
        if(kbdLock[i]!=0) Press(kbdMain[i]);
    }
}

void KbdLabel(char* s, int x, int y, int w, int c){
    int n=0; while(s[n]!=0) n++;
    if(n==0) return;
    stext(s,x+(w-n*6)/2,y,c);
}

void DrawKbd(){
    if(kbdWin<0) return;
    KbdPlace();
    int same=1;
    for(int r=0;r<8;r++) if(kbdShown[r]!=keyRow[r]) same=0;
    if(same==0){
        for(int r=0;r<8;r++) kbdShown[r]=keyRow[r];
        g.SetActiveRT(wsys.GetWindowRT(kbdWin));
        g.fillrect(0,0,KB_W,KB_H,0xff141414);
        stext("ZX Spectrum",10,4,0xff808080);
        stext("left: press  right: lock  Ins: close",KB_W-10-37*6,4,0xff606060);
        for(int i=0;i<40;i++){
            int k=kbdMain[i];
            int down=(keyRow[k/5]>>(k%5))&1;
            int x=KbdX(i);
            int y=KbdY(i);
            int face=0xff3a3a3e;
            if(down!=0) face=0xffd8a020;
            if(kbdLock[i]!=0) face=0xffc05030;
            if(kbdLatch[i]!=0) face=0xff3070d0;
            g.fillrect(x,y,KB_KEYW,KB_KEYH,0xff707074);
            g.fillrect(x+1,y+1,KB_KEYW-2,KB_KEYH-2,face);
            int ink=0xffffffff;
            if(down!=0) if(kbdLock[i]==0) if(kbdLatch[i]==0) ink=0xff000000;
            // green above, red below the key
            KbdLabel(kbdText[120+i],x-4,y-11,KB_KEYW+8,0xff40c040);
            KbdLabel(kbdText[160+i],x-4,y+KB_KEYH+2,KB_KEYW+8,0xffe04040);
            char* m=kbdText[i];
            if(m[1]==0){
                stexts(m,x+4,y+2,ink,2);
                char* sy=kbdText[80+i];
                int n=0; while(sy[n]!=0) n++;
                stext(sy,x+KB_KEYW-3-n*6,y+3,0xffff5050);
                KbdLabel(kbdText[40+i],x,y+KB_KEYH-11,KB_KEYW,ink);
            } else {
                // two-word keys: one word a line
                char a[16];
                char b[16];
                int p=0;
                int n=0;
                while(m[p]!=0){ if(m[p]==' ') break; a[n]=m[p]; n++; p++; }
                a[n]=0;
                n=0;
                if(m[p]==' ') p++;
                while(m[p]!=0){ b[n]=m[p]; n++; p++; }
                b[n]=0;
                if(b[0]==0) KbdLabel(a,x,y+10,KB_KEYW,ink);
                else { KbdLabel(a,x,y+4,KB_KEYW,ink); KbdLabel(b,x,y+16,KB_KEYW,ink); }
            }
        }
        g.SetActiveRT(wsys.GetWindowRT(mainWin));
    }
    wsys.Present(kbdWin);
}
