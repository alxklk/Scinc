// What the Scinc interpreter provides by itself, for the native build of the
// emulators and other programs (build.sh), on SDL2:
//  - graphics.h: one window whose pixels the program draws on (rectangles,
//    BitBlt, Scinc's bitmap font), shown at the window's scale, and the
//    window's input as Scinc events with Scinc's key codes (after
//    t2fc-native's compat/gfx_sdl.cpp);
//  - sound.h: 48 kHz stereo through SDL's audio queue;
//  - drop.h (../drop): files and text dropped on the window, the
//    clipboard;
//  - Time and Wait, and the locale Scinc sets (UTF-8, for printf's %lc).
#include <SDL.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <string>
#include <unistd.h>
#include <clocale>

#include "graphics.h"
#include "sound.h"
#include "scinc_fonts.h"

// ---------------------------------------------------------------- time

double Time()
{
	// set on the first call, which may come from a global initialiser
	static const auto t0=std::chrono::steady_clock::now();
	return std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count();
}

void Wait(double s)
{
	if(s>0)usleep((useconds_t)(s*1e6));
}

// ---------------------------------------------------------------- locale

// Scinc sets this locale before the program starts; the sources skip their
// own setlocale under __SCINC__
__attribute__((constructor(101))) static void ScincLocale()
{
	setlocale(LC_ALL,"en_US.utf8");
}

// A program may open its window from a global initialiser (ws.h), which may
// run before this file's own, so everything here is plain data, ready
// before any initialiser runs.
namespace
{
SDL_Window* win=nullptr;
SDL_Renderer* ren=nullptr;
SDL_Texture* tex=nullptr;
int W=0;
int H=0;
int scaleX=1;                       // window pixels to a pixel of the program's
int scaleY=1;
int winId=0;                        // the window's number, new each time it is made anew
uint32_t* pix=nullptr;              // 0xAARRGGBB, as Scinc's render target
uint32_t color=0xFFFFFFFF;
bool clipOn=false;
int clipX0=0,clipY0=0,clipX1=0,clipY1=0;
const int QN=4096;
SScincEvent queue[QN];              // the events waiting, a ring
int qHead=0;
int qTail=0;
int (*callback)(SScincEvent)=nullptr;
const int HELD=6000;
unsigned char held[HELD];           // the keys down, by Scinc key code
int mouseX=0,mouseY=0,mouseB=0;
bool captured=false;                // SetMouseCapture: relative mouse mode
int capDX=0,capDY=0;                // its movement not taken yet

// drop.h's items: kind and text
struct DropItem
{
	int kind;
	std::string what;
};
std::deque<DropItem>* drops=nullptr;

void Bounds(int& x0, int& y0, int& x1, int& y1)
{
	x0=std::max(x0,0);
	y0=std::max(y0,0);
	x1=std::min(x1,W);
	y1=std::min(y1,H);
	if(clipOn)
	{
		x0=std::max(x0,clipX0);
		y0=std::max(y0,clipY0);
		x1=std::min(x1,clipX1);
		y1=std::min(y1,clipY1);
	}
}

inline uint32_t Blend(uint32_t dst, uint32_t src)
{
	uint32_t a=src>>24;
	if(a==255)return src;
	if(a==0)return dst;
	uint32_t r=0xFF000000;
	for(int sh=0;sh<24;sh+=8)
	{
		uint32_t d=(dst>>sh)&255;
		uint32_t s=(src>>sh)&255;
		r|=((s*a+d*(255-a))/255)<<sh;
	}
	return r;
}

int KeyCode(const SDL_Keysym& k)
{
	SDL_Keycode s=k.sym;
	switch(s)
	{
	case SDLK_ESCAPE: return KEYCODE_ESC;
	case SDLK_RETURN: return KEYCODE_ENTER;
	case SDLK_KP_ENTER: return KEYCODE_GR_ENTER;
	case SDLK_TAB: return KEYCODE_TAB;
	case SDLK_BACKSPACE: return KEYCODE_BACKSPACE;
	case SDLK_DELETE: return KEYCODE_DEL;
	case SDLK_INSERT: return KEYCODE_INS;
	case SDLK_HOME: return KEYCODE_HOME;
	case SDLK_END: return KEYCODE_END;
	case SDLK_PAGEUP: return KEYCODE_PGUP;
	case SDLK_PAGEDOWN: return KEYCODE_PGDN;
	case SDLK_UP: return KEYCODE_UP;
	case SDLK_DOWN: return KEYCODE_DOWN;
	case SDLK_LEFT: return KEYCODE_LEFT;
	case SDLK_RIGHT: return KEYCODE_RIGHT;
	case SDLK_LCTRL: return KEYCODE_LCTRL;
	case SDLK_RCTRL: return KEYCODE_RCTRL;
	case SDLK_LALT: return KEYCODE_LALT;
	case SDLK_RALT: return KEYCODE_RALT;
	case SDLK_LSHIFT: return KEYCODE_LSHIFT;
	case SDLK_RSHIFT: return KEYCODE_RSHIFT;
	case SDLK_LGUI: return KEYCODE_LWIN;
	case SDLK_RGUI: return KEYCODE_RWIN;
	case SDLK_APPLICATION: case SDLK_MENU: return KEYCODE_CTX;
	case SDLK_CAPSLOCK: return KEYCODE_CAPSLK;
	case SDLK_KP_PLUS: return KEYCODE_GR_ADD;
	case SDLK_KP_MINUS: return KEYCODE_GR_SUB;
	case SDLK_KP_MULTIPLY: return KEYCODE_GR_MUL;
	case SDLK_KP_DIVIDE: return KEYCODE_GR_DIV;
	case SDLK_KP_PERIOD: return KEYCODE_GR_POINT;
	case SDLK_NUMLOCKCLEAR: return KEYCODE_GR_NUMLOCK;
	case SDLK_PAUSE: return KEYCODE_PAUSE;
	case SDLK_PRINTSCREEN: return KEYCODE_PRTSCR;
	case SDLK_SCROLLLOCK: return KEYCODE_SCROLL;
	default: break;
	}
	if((s>=SDLK_F1)&&(s<=SDLK_F12))return KEYCODE_F1+(s-SDLK_F1);
	if((s>=SDLK_KP_1)&&(s<=SDLK_KP_9))return KEYCODE_GR_1+(s-SDLK_KP_1);
	if(s==SDLK_KP_0)return KEYCODE_GR_0;
	if((s>=32)&&(s<127))return s;
	// a key of another layout: the US key at its place
	SDL_Scancode sc=k.scancode;
	if((sc>=SDL_SCANCODE_A)&&(sc<=SDL_SCANCODE_Z))return 'a'+(sc-SDL_SCANCODE_A);
	if((sc>=SDL_SCANCODE_1)&&(sc<=SDL_SCANCODE_9))return '1'+(sc-SDL_SCANCODE_1);
	if(sc==SDL_SCANCODE_0)return '0';
	switch(sc)
	{
	case SDL_SCANCODE_MINUS: return '-';
	case SDL_SCANCODE_EQUALS: return '=';
	case SDL_SCANCODE_LEFTBRACKET: return '[';
	case SDL_SCANCODE_RIGHTBRACKET: return ']';
	case SDL_SCANCODE_BACKSLASH: return '\\';
	case SDL_SCANCODE_SEMICOLON: return ';';
	case SDL_SCANCODE_APOSTROPHE: return '\'';
	case SDL_SCANCODE_GRAVE: return '`';
	case SDL_SCANCODE_COMMA: return ',';
	case SDL_SCANCODE_PERIOD: return '.';
	case SDL_SCANCODE_SLASH: return '/';
	default: break;
	}
	return KEYCODE_UNDEF;
}

void Push(SScincEvent e)
{
	if(callback&&callback(e))return;
	int next=(qTail+1)%QN;
	if(next==qHead)return;          // full: the oldest are kept
	queue[qTail]=e;
	qTail=next;
}

SScincEvent Ev(int type, int x=0, int y=0)
{
	SScincEvent e;
	e.type=type;
	e.x=x;
	e.y=y;
	e.z=0;
	e.w=winId;     // as in Scinc, every event names its window
	e.h=0;
	return e;
}

void Show()
{
	if(!ren)return;
	SDL_UpdateTexture(tex,nullptr,pix,W*4);
	// at the scale, as Scinc shows a window's render target: cut off where
	// the window is smaller, black where it is bigger
	SDL_SetRenderDrawColor(ren,0,0,0,255);
	SDL_RenderClear(ren);
	SDL_Rect dst={0,0,W*scaleX,H*scaleY};
	SDL_RenderCopy(ren,tex,nullptr,&dst);
	SDL_RenderPresent(ren);
}

// The pixels and the texture at w x h, cleared to black.
void MakePixels(int w, int h)
{
	if(tex)SDL_DestroyTexture(tex);
	delete[] pix;
	W=w;
	H=h;
	tex=SDL_CreateTexture(ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,w,h);
	pix=new uint32_t[(size_t)w*h];
	std::fill(pix,pix+(size_t)w*h,0xFF000000u);
	clipOn=false;
}

void Moved()
{
	int x=0,y=0,w=0,h=0;
	SDL_GetWindowPosition(win,&x,&y);
	SDL_GetWindowSize(win,&w,&h);
	SScincEvent e=Ev('WMOV',x,y);
	e.z=w;
	e.h=h;
	Push(e);
	Show();
}

bool IsUrl(const std::string& s)
{
	return (s.compare(0,7,"http://")==0)||(s.compare(0,8,"https://")==0);
}

void Dropped(int kind, const char* what)
{
	if(!drops)drops=new std::deque<DropItem>;
	std::string s(what?what:"");
	// a link dragged from a browser, or a file's URL
	while(!s.empty()&&((s.back()=='\n')||(s.back()=='\r')))s.pop_back();
	if(s.compare(0,7,"file://")==0)
	{
		s=s.substr(7);
		kind=1;
	}
	if((kind!=1)&&IsUrl(s)&&(s.find_first_of(" \n")==std::string::npos))kind=2;
	drops->push_back({kind,s});
}

void Translate(const SDL_Event& ev)
{
	switch(ev.type)
	{
	case SDL_QUIT:
		Push(Ev('WDEL'));
		break;
	case SDL_WINDOWEVENT:
		if(ev.window.event==SDL_WINDOWEVENT_CLOSE)Push(Ev('WDEL'));
		else if((ev.window.event==SDL_WINDOWEVENT_SIZE_CHANGED)||(ev.window.event==SDL_WINDOWEVENT_MOVED))Moved();
		else if(ev.window.event==SDL_WINDOWEVENT_EXPOSED)Show();
		else if(ev.window.event==SDL_WINDOWEVENT_FOCUS_LOST)
		{
			// the capture ends (as Scinc's)
			if(captured)
			{
				SDL_SetRelativeMouseMode(SDL_FALSE);
				captured=false;
			}
			// the keys held go up: a key let go in another window is never seen
			for(int k=0;k<HELD;k++)
				if(held[k])
				{
					held[k]=0;
					Push(Ev('KBUP',k));
				}
		}
		break;
	case SDL_KEYDOWN:
	{
		int k=KeyCode(ev.key.keysym);
		if(k==KEYCODE_UNDEF)break;
		if((k>=0)&&(k<HELD))held[k]=1;
		Push(Ev('KBDN',k));
		break;
	}
	case SDL_KEYUP:
	{
		int k=KeyCode(ev.key.keysym);
		if(k==KEYCODE_UNDEF)break;
		if((k>=0)&&(k<HELD))held[k]=0;
		Push(Ev('KBUP',k));
		break;
	}
	case SDL_TEXTINPUT:
	{
		// one CHAR for each character of the UTF-8 text
		const unsigned char* s=(const unsigned char*)ev.text.text;
		while(*s)
		{
			int c=*s++;
			int more=0;
			if(c>=0xF0)
			{
				c&=7;
				more=3;
			}
			else if(c>=0xE0)
			{
				c&=15;
				more=2;
			}
			else if(c>=0xC0)
			{
				c&=31;
				more=1;
			}
			for(int i=0;(i<more)&&*s;i++)
				c=(c<<6)|(*s++&63);
			Push(Ev('CHAR',c));
		}
		break;
	}
	case SDL_MOUSEBUTTONDOWN:
	case SDL_MOUSEBUTTONUP:
	{
		bool down=ev.type==SDL_MOUSEBUTTONDOWN;
		int t=0;
		if(ev.button.button==SDL_BUTTON_LEFT)t=down?'MLDN':'MLUP';
		else if(ev.button.button==SDL_BUTTON_RIGHT)t=down?'MRDN':'MRUP';
		else if(ev.button.button==SDL_BUTTON_MIDDLE)t=down?'MMDN':'MMUP';
		mouseX=ev.button.x/scaleX;
		mouseY=ev.button.y/scaleY;
		int bit=ev.button.button==SDL_BUTTON_LEFT?1:ev.button.button==SDL_BUTTON_RIGHT?2:4;
		if(down)mouseB|=bit;
		else mouseB&=~bit;
		if(t)Push(Ev(t,mouseX,mouseY));
		break;
	}
	case SDL_MOUSEMOTION:
		if(captured)
		{
			capDX+=ev.motion.xrel;
			capDY+=ev.motion.yrel;
			break;
		}
		mouseX=ev.motion.x/scaleX;
		mouseY=ev.motion.y/scaleY;
		Push(Ev('MMOV',mouseX,mouseY));
		break;
	case SDL_DROPFILE:
		Dropped(1,ev.drop.file);
		SDL_free(ev.drop.file);
		break;
	case SDL_DROPTEXT:
		Dropped(3,ev.drop.file);
		SDL_free(ev.drop.file);
		break;
	default:
		break;
	}
}

std::string ProgName()
{
	char buf[4096];
	ssize_t n=readlink("/proc/self/exe",buf,sizeof buf-1);
	if(n<=0)return "Scinc";
	buf[n]=0;
	const char* s=strrchr(buf,'/');
	return s?s+1:buf;
}

// ---------------------------------------------------------------- PNG

uint32_t crcTab[256];

uint32_t Crc(uint32_t c, const unsigned char* p, size_t n)
{
	if(crcTab[1]==0)
		for(uint32_t i=0;i<256;i++)
		{
			uint32_t k=i;
			for(int j=0;j<8;j++)k=(k&1)?0xEDB88320u^(k>>1):k>>1;
			crcTab[i]=k;
		}
	c=~c;
	for(size_t i=0;i<n;i++)c=crcTab[(c^p[i])&255]^(c>>8);
	return ~c;
}

void Be32(std::string& s, uint32_t v)
{
	s+=(char)(v>>24);
	s+=(char)(v>>16);
	s+=(char)(v>>8);
	s+=(char)v;
}

void Chunk(FILE* f, const char* type, const std::string& data)
{
	std::string c;
	Be32(c,(uint32_t)data.size());
	std::string body=std::string(type,4)+data;
	c+=body;
	Be32(c,Crc(0,(const unsigned char*)body.data(),body.size()));
	fwrite(c.data(),1,c.size(),f);
}

// RGB, 8 bits, zlib's stored blocks (no compression: no zlib needed)
bool WritePng(const char* file)
{
	FILE* f=fopen(file,"wb");
	if(!f)return false;
	fwrite("\x89PNG\r\n\x1a\n",1,8,f);
	std::string ihdr;
	Be32(ihdr,W);
	Be32(ihdr,H);
	ihdr+=std::string("\x08\x02\x00\x00\x00",5);
	Chunk(f,"IHDR",ihdr);
	std::string raw;
	raw.reserve((size_t)H*(W*3+1));
	for(int y=0;y<H;y++)
	{
		raw+='\0';
		for(int x=0;x<W;x++)
		{
			uint32_t p=pix[(size_t)y*W+x];
			raw+=(char)(p>>16);
			raw+=(char)(p>>8);
			raw+=(char)p;
		}
	}
	std::string z("\x78\x01",2);
	size_t pos=0;
	do
	{
		size_t n=std::min<size_t>(65535,raw.size()-pos);
		bool last=pos+n==raw.size();
		z+=(char)(last?1:0);
		z+=(char)(n&255);
		z+=(char)(n>>8);
		z+=(char)(~n&255);
		z+=(char)((~n>>8)&255);
		z.append(raw,pos,n);
		pos+=n;
	}
	while(pos<raw.size());
	uint32_t a=1,b=0;
	for(unsigned char c:raw)
	{
		a=(a+c)%65521;
		b=(b+a)%65521;
	}
	Be32(z,(b<<16)|a);
	Chunk(f,"IDAT",z);
	Chunk(f,"IEND","");
	fclose(f);
	return true;
}

// ---------------------------------------------------------------- audio

SDL_AudioDeviceID audioDev=0;
bool audioTried=false;
// no sound device: the queue drains by the clock, so the program keeps its pace
double fakeQueued=0;
double fakeAt=0;

void AudioOpen()
{
	if(audioTried)return;
	audioTried=true;
	if(SDL_InitSubSystem(SDL_INIT_AUDIO)!=0)return;
	SDL_AudioSpec want;
	SDL_AudioSpec have;
	SDL_zero(want);
	want.freq=48000;
	want.format=AUDIO_S16SYS;
	want.channels=2;
	want.samples=1024;
	audioDev=SDL_OpenAudioDevice(nullptr,0,&want,&have,0);
	if(audioDev!=0)SDL_PauseAudioDevice(audioDev,0);
	fakeAt=Time();
}

void FakeDrain()
{
	double t=Time();
	fakeQueued=std::max(0.0,fakeQueued-(t-fakeAt)*48000);
	fakeAt=t;
}
}

// ---------------------------------------------------------------- windows

int CWinSys::CreateWindow(int w, int h, int sx, int sy, int mode)
{
	(void)mode;
	if(sx<1)sx=1;
	if(sy<1)sy=1;
	if(win)
	{
		// made anew in another size or scale: the same SDL window, new pixels
		scaleX=sx;
		scaleY=sy;
		MakePixels(w,h);
		SDL_SetWindowSize(win,w*sx,h*sy);
		winId++;
		return winId;
	}
	// Ctrl+C and kill end the program, as they do the interpreter (SDL would
	// make them a request to close the window)
	SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS,"1");
	if(SDL_Init(SDL_INIT_VIDEO)!=0)
	{
		fprintf(stderr,"SDL: %s\n",SDL_GetError());
		exit(1);
	}
	scaleX=sx;
	scaleY=sy;
	win=SDL_CreateWindow(ProgName().c_str(),SDL_WINDOWPOS_UNDEFINED,SDL_WINDOWPOS_UNDEFINED,w*sx,h*sy,SDL_WINDOW_SHOWN);
	if(!win)
	{
		fprintf(stderr,"SDL: %s\n",SDL_GetError());
		exit(1);
	}
	ren=SDL_CreateRenderer(win,-1,SDL_RENDERER_ACCELERATED);
	if(!ren)ren=SDL_CreateRenderer(win,-1,SDL_RENDERER_SOFTWARE);
	MakePixels(w,h);
	SDL_StartTextInput();
	return 0;
}

void CWinSys::DeleteWindow(int)
{
}

int CWinSys::GetWindowRT(int)
{
	return 1;
}

int CWinSys::GetWindowPos(int, int* x, int* y)
{
	*x=0;
	*y=0;
	return 1;
}

int CWinSys::SetWindowPos(int, int x, int y)
{
	if(win)SDL_SetWindowPosition(win,x,y);
	return 1;
}

void CWinSys::Present(int)
{
	Show();
}

// ---------------------------------------------------------------- events

void Poll()
{
	SDL_Event ev;
	while(SDL_PollEvent(&ev))Translate(ev);
}

void WaitForScincEvent(double seconds)
{
	if(qHead!=qTail)return;
	int ms=(int)(seconds*1000+0.5);
	if(ms<1)ms=1;
	SDL_WaitEventTimeout(nullptr,ms);
}

int SetEventCallback(int (*func)(SScincEvent))
{
	callback=func;
	return 1;
}

int GetScincEvent(SScincEvent& e)
{
	if(qHead==qTail)return 0;
	e=queue[qHead];
	qHead=(qHead+1)%QN;
	return 1;
}

void GetMouseState(int& x, int& y, int& buttons)
{
	x=mouseX;
	y=mouseY;
	buttons=mouseB;
}

int SetMouseCapture(int on)
{
	if(!on)
	{
		if(captured)SDL_SetRelativeMouseMode(SDL_FALSE);
		captured=false;
		return 0;
	}
	if(captured)return 1;
	if(!win||!(SDL_GetWindowFlags(win)&SDL_WINDOW_INPUT_FOCUS))return 0;
	if(SDL_SetRelativeMouseMode(SDL_TRUE)!=0)return 0;
	captured=true;
	capDX=0;
	capDY=0;
	return 1;
}

int GetMouseMotion(int& dx, int& dy)
{
	dx=capDX;
	dy=capDY;
	capDX=0;
	capDY=0;
	return captured?1:0;
}

int KeyPressed(int code)
{
	if((code<0)||(code>=HELD))return 0;
	return held[code];
}

// ---------------------------------------------------------------- drawing

void Graph::rgba32(int argb){color=(uint32_t)argb;}

void Graph::fillrect(int x, int y, int w, int h){fillrect(x,y,w,h,(int)color);}

void Graph::fillrect(int x, int y, int w, int h, int argb)
{
	int x0=x,y0=y,x1=x+w,y1=y+h;
	Bounds(x0,y0,x1,y1);
	uint32_t c=(uint32_t)argb;
	for(int yy=y0;yy<y1;yy++)
	{
		uint32_t* row=&pix[(size_t)yy*W];
		if((c>>24)==255)std::fill(row+x0,row+x1,c);
		else
			for(int xx=x0;xx<x1;xx++)
				row[xx]=Blend(row[xx],c);
	}
}

void Graph::Rect(int x, int y, int w, int h, int argb)
{
	fillrect(x,y,w,h,argb);
}

int Graph::GetActiveRT()
{
	return 1;
}

void Graph::SetActiveRT(int)
{
}

void Graph::FillRT()
{
	bool was=clipOn;
	clipOn=false;
	fillrect(0,0,W,H,(int)color);
	clipOn=was;
}

void Graph::BitBlt(void* pixels, int w, int h, int x, int y)
{
	const uint32_t* src=(const uint32_t*)pixels;
	int x0=x,y0=y,x1=x+w,y1=y+h;
	Bounds(x0,y0,x1,y1);
	if(x1<=x0)return;
	for(int yy=y0;yy<y1;yy++)
		memcpy(&pix[(size_t)yy*W+x0],&src[(size_t)(yy-y)*w+(x0-x)],(x1-x0)*4);
}

void Graph::Clip(int x, int y, int w, int h)
{
	clipOn=true;
	clipX0=x;
	clipY0=y;
	clipX1=x+w;
	clipY1=y+h;
}

void Graph::UnClip()
{
	clipOn=false;
}

void Graph::WriteImage(const char* file, const char* format, const char*)
{
	if(strcmp(format,"png")!=0||!pix||!WritePng(file))
		fprintf(stderr,"WriteImage: %s not written\n",file);
}

// ---------------------------------------------------------------- text and pixels

int stexts(const char* s, int x, int y, int argb, int font)
{
	int cw=font?9:6;
	int ch=font?16:12;
	int x0=0,y0=0,x1=W,y1=H;
	Bounds(x0,y0,x1,y1);
	uint32_t c=(uint32_t)argb|0xFF000000;
	for(const unsigned char* p=(const unsigned char*)s;*p;p++,x+=cw)
	{
		for(int r=0;r<ch;r++)
		{
			int bits=font?scFont9[*p][r]:scFont6[*p][r];
			if(!bits)continue;
			int yy=y+r;
			if((yy<y0)||(yy>=y1))continue;
			for(int k=0;k<cw;k++)
				if(bits&(1<<(cw-1-k)))
				{
					int xx=x+k;
					if((xx>=x0)&&(xx<x1))pix[(size_t)yy*W+xx]=c;
				}
		}
	}
	return 1;
}

int stext(const char* s, int x, int y, int argb)
{
	return stexts(s,x,y,argb,0);
}

void PutPixel(int x, int y, int argb)
{
	if((x>=0)&&(y>=0)&&(x<W)&&(y<H))pix[(size_t)y*W+x]=(uint32_t)argb;
}

int GetPixel(int x, int y)
{
	if((x>=0)&&(y>=0)&&(x<W)&&(y<H))return (int)pix[(size_t)y*W+x];
	return 0;
}

// ---------------------------------------------------------------- sound

void CSound::snd_out(double l, double r)
{
	double b[2]={l,r};
	snd_out_buf(b,1);
}

void CSound::snd_out_buf(double* buf, int count)
{
	AudioOpen();
	if(count<=0)return;
	if(audioDev==0)
	{
		FakeDrain();
		fakeQueued+=count;
		return;
	}
	static int16_t* out=nullptr;
	static int outN=0;
	if(count>outN)
	{
		delete[] out;
		outN=count;
		out=new int16_t[outN*2];
	}
	for(int i=0;i<count*2;i++)
	{
		double v=buf[i];
		if(v>1.0)v=1.0;
		if(v<-1.0)v=-1.0;
		out[i]=(int16_t)(32767*v);
	}
	SDL_QueueAudio(audioDev,out,count*4);
}

int CSound::snd_bufhealth()
{
	AudioOpen();
	if(audioDev==0)
	{
		FakeDrain();
		return (int)fakeQueued;
	}
	return (int)(SDL_GetQueuedAudioSize(audioDev)/4);
}

void CSound::Poll()
{
}

// ---------------------------------------------------------------- drop.h

int DropInit()
{
	SDL_EventState(SDL_DROPFILE,SDL_ENABLE);
	SDL_EventState(SDL_DROPTEXT,SDL_ENABLE);
	return 1;
}

int DropPoll(char* out, int size)
{
	if(!drops||drops->empty())return 0;
	DropItem it=drops->front();
	drops->pop_front();
	if(size>0)
	{
		int n=std::min((int)it.what.size(),size-1);
		memcpy(out,it.what.data(),n);
		out[n]=0;
	}
	return it.kind;
}

// files arrive as paths here, never as their bytes
int DropDataSize()
{
	return 0;
}

int DropData(char* buf, int size)
{
	if(size>0)buf[0]=0;
	return 0;
}

int DropPaste()
{
	if(!SDL_HasClipboardText())return 0;
	char* t=SDL_GetClipboardText();
	if(!t)return 0;
	if(*t)Dropped(3,t);
	SDL_free(t);
	return 1;
}

int DropPick()
{
	return 0;
}

int DropProxyUrl(const char*, char* out, int size)
{
	if(size>0)out[0]=0;
	return 0;
}
