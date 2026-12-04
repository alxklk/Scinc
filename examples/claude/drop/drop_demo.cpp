// drop_demo.cpp - shows what drop.h delivers: drop files or links on the
// window, or paste (Shift+Insert, or Ctrl+V in a page). F2 opens the file
// picker (pages only).
//
//   ./build_so.sh; Scinc drop_demo.cpp       (or open drop_demo.cpp.html)

#define G_SCREEN_WIDTH 480
#define G_SCREEN_HEIGHT 200
#define G_SCREEN_SCALE 2
#define NO_GREEDY_EVENT
#include "graphics.h"
#include "../../ws.h"
#include "drop.h"

Graph g;

char what[2048];
char line1[256];
char line2[256];
int count=0;

void Show(int kind){
    count++;
    char* k="?";
    if(kind==DROP_FILE) k="file";
    if(kind==DROP_URL) k="URL";
    if(kind==DROP_TEXT) k="text";
    if(kind==DROP_DATA) k="data";
    if(kind==DROP_DATA) snprintf(line1,256,"%d: %s, %d bytes",count,k,DropDataSize());
    else snprintf(line1,256,"%d: %s",count,k);
    int n=0;
    while(what[n]!=0){ if(n>=250) break; line2[n]=what[n]; if(line2[n]<32) line2[n]=32; n++; }
    line2[n]=0;
    printf("%s: %s\n",line1,what);
}

int main(){
    line1[0]=0; line2[0]=0;
    int ok=DropInit();
    if(ok!=0) snprintf(line1,256,"drop a file or link here, or paste"); else snprintf(line1,256,"drops are not available here");
    printf("%s\n",line1);
    int shift=0;
    while(1){
        Poll();
        SScincEvent ev;
        while(GetScincEvent(ev)){
            if(ev.type=='KBDN'){
                if(ev.x==3004 || ev.x==3005) shift=1;
                if(ev.x==4012) if(shift!=0) DropPaste();
                if(ev.x==2002) DropPick();
            }
            if(ev.type=='KBUP') if(ev.x==3004 || ev.x==3005) shift=0;
        }
        int k=DropPoll(what,2048);
        while(k!=DROP_NONE){
            Show(k);
            k=DropPoll(what,2048);
        }
        g.fillrect(0,0,480,200,0xff202830);
        stext(line1,10,10,0xffffffff);
        stext(line2,10,30,0xffa0e0a0);
        Present();
        Wait(0.02);
    }
    return 0;
}
