// img_dl: decodes pictures for t2fc and draws them into the tui screen as half-block
// cells, two square pixels per cell, the way tvdemo's Mandelbrot is drawn.
//
// Formats: PNG, JPEG (turned upright by its EXIF orientation), GIF (animated too),
// BMP, TGA, PSD, HDR and PNM through stb_image (stb_image.h, public domain), and
// WebP, animated too, through libwebp. libwebp is opened only when a WebP file is,
// so img_dl.so needs nothing beyond the C and C++ libraries and still loads on a
// machine without libwebp (it then just cannot show WebP); build_so.sh needs the
// libwebp headers for it, or leaves WebP out. SVG and SVGZ are drawn by librsvg,
// opened the same way (no headers needed).
//
// Videos (MP4, MKV, WebM, AVI, MOV, ...) play through ffmpeg when it is on the PATH,
// or else GStreamer's gst-launch-1.0: it decodes them scaled down to raw RGBA frames
// on a pipe, a thread here reads them at the video's pace, and each frame becomes
// the slot's picture in turn. With neither they are not pictures.
//
// PDFs are shown a page at a time (img_page), drawn by poppler: libpoppler-glib,
// opened like librsvg, or else poppler-utils' pdftoppm. Zoomed in, the part shown
// is drawn again sharper.
//
// Pictures live in numbered slots and are decoded on a thread of their own, so the
// desktop never waits for a big file: img_open starts it, img_state says when it is
// ready. A newer img_open on the same slot wins over one still being decoded.
#include <algorithm>
#include <cmath>
#include <cctype>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_FAILURE_USERMSG
#include "stb_image.h"

#ifdef HAVE_WEBP
#include <dlfcn.h>
#include <webp/decode.h>
#include <webp/demux.h>

// libwebpdemux's functions, found at run time
static int (*pOptionsInit)(WebPAnimDecoderOptions*,int)=nullptr;
static WebPAnimDecoder* (*pNew)(const WebPData*,const WebPAnimDecoderOptions*,int)=nullptr;
static int (*pGetInfo)(const WebPAnimDecoder*,WebPAnimInfo*)=nullptr;
static int (*pHasMore)(const WebPAnimDecoder*)=nullptr;
static int (*pGetNext)(WebPAnimDecoder*,uint8_t**,int*)=nullptr;
static void (*pDelete)(WebPAnimDecoder*)=nullptr;
static std::mutex webpLock;
static int webpState=0;     // 0 not tried, 1 there, -1 missing

static bool webpLoad()
{
	std::lock_guard<std::mutex> lk(webpLock);
	if(webpState)return webpState>0;
	webpState=-1;
	void* h=dlopen("libwebpdemux.so.2",RTLD_NOW|RTLD_LOCAL);
	if(!h)h=dlopen("libwebpdemux.so",RTLD_NOW|RTLD_LOCAL);
	if(!h)return false;
	pOptionsInit=(int(*)(WebPAnimDecoderOptions*,int))dlsym(h,"WebPAnimDecoderOptionsInitInternal");
	pNew=(WebPAnimDecoder*(*)(const WebPData*,const WebPAnimDecoderOptions*,int))dlsym(h,"WebPAnimDecoderNewInternal");
	pGetInfo=(int(*)(const WebPAnimDecoder*,WebPAnimInfo*))dlsym(h,"WebPAnimDecoderGetInfo");
	pHasMore=(int(*)(const WebPAnimDecoder*))dlsym(h,"WebPAnimDecoderHasMoreFrames");
	pGetNext=(int(*)(WebPAnimDecoder*,uint8_t**,int*))dlsym(h,"WebPAnimDecoderGetNext");
	pDelete=(void(*)(WebPAnimDecoder*))dlsym(h,"WebPAnimDecoderDelete");
	if(!pOptionsInit||!pNew||!pGetInfo||!pHasMore||!pGetNext||!pDelete)return false;
	webpState=1;
	return true;
}
#endif

#include "../../../include/ScincVM.h"
#include "../../../include/ScincBinder.h"

#define IMG_SLOTS 32
#define TV_RGB 0x40000000   // as in tv.h: two 15-bit colours, (fg<<15)|bg

struct Frame
{
	std::vector<uint8_t> rgba;
	int delay=0;      // ms
};

struct Picture
{
	int w=0;
	int h=0;
	std::string format;
	std::vector<Frame> frames;
	// a page of a PDF: which of how many, the size it is shown at in points (turned
	// as the page and img_rotate say), and img_rotate's quarter turns
	int page=-1;
	int pages=0;
	double ptW=0;
	double ptH=0;
	int rot=0;
};

struct Slot
{
	std::mutex m;
	std::string want;          // the file asked for
	int wantGen=0;
	int doneGen=0;
	bool busy=false;           // a thread is decoding for this slot
	int state=0;               // 0 nothing, 1 decoding, 2 ready, -1 failed
	std::shared_ptr<Picture> pic;
	std::string err;
	// the last picture drawn, kept while nothing changes
	std::vector<uint32_t> cache;
	std::vector<uint32_t> pcache;  // the same for img_pixels
	double pcacheKey[13]={-1,0,0,0,0,0,0,0,0,0,0,0,0};
	int cacheKeyI[6]={-1,0,0,0,0,0};
	double cacheKeyF[4]={0,0,0,0};
	int version=0;             // bumped by every change to pic
	std::shared_ptr<struct Video> vid;   // the video playing here
	std::shared_ptr<struct Doc> doc;     // the PDF shown here
	// a part of the PDF page drawn sharper, for zooming in: its pixels are those
	// from tileX,tileY on of the page drawn tileFW*tileFH pixels big
	std::shared_ptr<Picture> tile;
	int tileX=0;
	int tileY=0;
	int tileFW=0;
	int tileFH=0;
	int vMaxW=480;             // what img_video_opts set for the next video
	int vMaxH=360;
	int vFps=12;
	bool vLoop=true;
};

static Slot slots[IMG_SLOTS];

static bool validSlot(int s)
{
	return (s>=0)&&(s<IMG_SLOTS);
}

static void copyOut(const std::string& s, char* buf, int max)
{
	if(max<=0)return;
	int n=(int)s.size();
	if(n>max-1)n=max-1;
	memcpy(buf,s.data(),n);
	buf[n]=0;
}

static bool readFile(const std::string& path, std::vector<uint8_t>& data, std::string& err)
{
	FILE* f=fopen(path.c_str(),"rb");
	if(!f)
	{
		err=strerror(errno);
		return false;
	}
	fseek(f,0,SEEK_END);
	long n=ftell(f);
	fseek(f,0,SEEK_SET);
	if((n<0)||(n>(1L<<30)))
	{
		fclose(f);
		err="The file is too big.";
		return false;
	}
	data.resize(n);
	size_t got=n?fread(data.data(),1,n,f):0;
	fclose(f);
	if((long)got!=n)
	{
		err="The file could not be read.";
		return false;
	}
	return true;
}

// ---------------------------------------------------------------- formats

static bool hasExt(const char* path, const char* ext)
{
	size_t n=strlen(path);
	size_t e=strlen(ext);
	return (n>=e)&&(strcasecmp(path+n-e,ext)==0);
}

// ---------------------------------------------------------------- SVG
// SVG (and gzipped SVGZ) through librsvg, opened at run time like libwebp: no
// headers are needed, the few functions are declared here, and cairo and GObject
// are found through librsvg's own dependencies.
#include <dlfcn.h>

struct SvgError { uint32_t domain; int code; char* message; };
struct SvgDims { int width; int height; double em; double ex; };
struct SvgRect { double x; double y; double width; double height; };

static void* (*svgNewFromFile)(const char*,SvgError**)=nullptr;
static void (*svgGetDimensions)(void*,SvgDims*)=nullptr;
static int (*svgSizeInPixels)(void*,double*,double*)=nullptr;           // 2.52+
static int (*svgRenderDocument)(void*,void*,const SvgRect*,SvgError**)=nullptr;  // 2.46+
static int (*svgRenderCairo)(void*,void*)=nullptr;
static void (*svgUnref)(void*)=nullptr;
static void (*svgErrorFree)(SvgError*)=nullptr;
static void* (*crSurfaceCreate)(int,int,int)=nullptr;
static void* (*crCreate)(void*)=nullptr;
static void (*crScale)(void*,double,double)=nullptr;
static void (*crDestroy)(void*)=nullptr;
static void (*crSurfaceFlush)(void*)=nullptr;
static void (*crSurfaceDestroy)(void*)=nullptr;
static int (*crSurfaceStatus)(void*)=nullptr;
static unsigned char* (*crSurfaceData)(void*)=nullptr;
static int (*crSurfaceStride)(void*)=nullptr;
static std::mutex svgLock;
static int svgState=0;     // 0 not tried, 1 there, -1 missing

static bool svgLoad()
{
	std::lock_guard<std::mutex> lk(svgLock);
	if(svgState)return svgState>0;
	svgState=-1;
	void* h=dlopen("librsvg-2.so.2",RTLD_NOW|RTLD_LOCAL);
	if(!h)h=dlopen("librsvg-2.so",RTLD_NOW|RTLD_LOCAL);
	if(!h)return false;
	#define SVG_SYM(v,name) *(void**)&v=dlsym(h,name)
	SVG_SYM(svgNewFromFile,"rsvg_handle_new_from_file");
	SVG_SYM(svgGetDimensions,"rsvg_handle_get_dimensions");
	SVG_SYM(svgSizeInPixels,"rsvg_handle_get_intrinsic_size_in_pixels");
	SVG_SYM(svgRenderDocument,"rsvg_handle_render_document");
	SVG_SYM(svgRenderCairo,"rsvg_handle_render_cairo");
	SVG_SYM(svgUnref,"g_object_unref");
	SVG_SYM(svgErrorFree,"g_error_free");
	SVG_SYM(crSurfaceCreate,"cairo_image_surface_create");
	SVG_SYM(crCreate,"cairo_create");
	SVG_SYM(crScale,"cairo_scale");
	SVG_SYM(crDestroy,"cairo_destroy");
	SVG_SYM(crSurfaceFlush,"cairo_surface_flush");
	SVG_SYM(crSurfaceDestroy,"cairo_surface_destroy");
	SVG_SYM(crSurfaceStatus,"cairo_surface_status");
	SVG_SYM(crSurfaceData,"cairo_image_surface_get_data");
	SVG_SYM(crSurfaceStride,"cairo_image_surface_get_stride");
	#undef SVG_SYM
	if(!svgNewFromFile||!svgGetDimensions||!(svgRenderDocument||svgRenderCairo)||!svgUnref||
		!svgErrorFree||!crSurfaceCreate||!crCreate||!crScale||!crDestroy||!crSurfaceFlush||
		!crSurfaceDestroy||!crSurfaceStatus||!crSurfaceData||!crSurfaceStride)return false;
	svgState=1;
	return true;
}

// The pixels an SVG is drawn into: its own size, but small drawings (icons) are
// drawn bigger, up to SVG_MIN on the longer side, since they would otherwise only
// be shown with their pixels repeated; and none longer than SVG_MAX.
#define SVG_MIN 1024
#define SVG_MAX 8192

static bool decodeSvg(const std::string& path, Picture& p, std::string& err)
{
	if(!svgLoad())
	{
		err="SVG needs librsvg (librsvg-2.so.2), which this machine does not have.";
		return false;
	}
	SvgError* e=nullptr;
	void* h=svgNewFromFile(path.c_str(),&e);
	if(!h)
	{
		err=(e&&e->message)?e->message:"This SVG file could not be read.";
		if(e)svgErrorFree(e);
		return false;
	}
	double w=0,hh=0;
	if(!svgSizeInPixels||!svgSizeInPixels(h,&w,&hh)||(w<=0)||(hh<=0))
	{
		SvgDims d={0,0,0,0};
		svgGetDimensions(h,&d);
		w=d.width;
		hh=d.height;
	}
	if((w<=0)||(hh<=0))
	{
		w=SVG_MIN;
		hh=SVG_MIN;
	}
	double k=1;
	double longer=std::max(w,hh);
	if(longer<SVG_MIN)k=SVG_MIN/longer;
	if(longer*k>SVG_MAX)k=SVG_MAX/longer;
	p.w=std::max(1,(int)std::lround(w*k));
	p.h=std::max(1,(int)std::lround(hh*k));
	void* surf=crSurfaceCreate(0,p.w,p.h);   // CAIRO_FORMAT_ARGB32
	if(crSurfaceStatus(surf))
	{
		crSurfaceDestroy(surf);
		svgUnref(h);
		err="Not enough memory for this SVG.";
		return false;
	}
	void* cr=crCreate(surf);
	bool ok;
	if(svgRenderDocument)
	{
		SvgRect vp={0,0,(double)p.w,(double)p.h};
		ok=svgRenderDocument(h,cr,&vp,&e)!=0;
	}
	else
	{
		crScale(cr,p.w/w,p.h/hh);
		ok=svgRenderCairo(h,cr)!=0;
	}
	crDestroy(cr);
	crSurfaceFlush(surf);
	if(!ok)
	{
		err=(e&&e->message)?e->message:"This SVG file could not be drawn.";
		if(e)svgErrorFree(e);
		crSurfaceDestroy(surf);
		svgUnref(h);
		return false;
	}
	// cairo's premultiplied ARGB in native order (B G R A bytes) to straight RGBA
	const unsigned char* src=crSurfaceData(surf);
	int stride=crSurfaceStride(surf);
	Frame f;
	f.rgba.resize((size_t)p.w*p.h*4);
	for(int y=0;y<p.h;y++)
	{
		const uint32_t* row=(const uint32_t*)(src+(size_t)y*stride);
		uint8_t* o=&f.rgba[(size_t)y*p.w*4];
		for(int x=0;x<p.w;x++)
		{
			uint32_t v=row[x];
			int a=v>>24;
			int r=(v>>16)&255,g=(v>>8)&255,b=v&255;
			if(a&&(a<255))
			{
				r=std::min(255,(r*255+a/2)/a);
				g=std::min(255,(g*255+a/2)/a);
				b=std::min(255,(b*255+a/2)/a);
			}
			o[x*4]=r;o[x*4+1]=g;o[x*4+2]=b;o[x*4+3]=a;
		}
	}
	crSurfaceDestroy(surf);
	svgUnref(h);
	p.frames.push_back(std::move(f));
	return true;
}

// An SVG by its name (.svg, or .svgz gzipped) and first bytes, or "<svg" without.
static bool sniffSvg(const uint8_t* d, size_t n, const char* path)
{
	if(hasExt(path,".svgz"))return (n>=2)&&(d[0]==0x1F)&&(d[1]==0x8B);
	size_t i=0;
	if((n>=3)&&(d[0]==0xEF)&&(d[1]==0xBB)&&(d[2]==0xBF))i=3;
	while((i<n)&&isspace(d[i]))i++;
	if((n-i>=4)&&!memcmp(d+i,"<svg",4))return true;
	return hasExt(path,".svg")&&(i<n)&&(d[i]=='<');
}

static const char* sniff(const uint8_t* d, size_t n, const char* path)
{
	if(sniffSvg(d,n,path))return "SVG";
	if((n>=8)&&!memcmp(d,"\x89PNG\r\n\x1a\n",8))return "PNG";
	if((n>=3)&&(d[0]==0xFF)&&(d[1]==0xD8)&&(d[2]==0xFF))return "JPEG";
	if((n>=4)&&!memcmp(d,"GIF8",4))return "GIF";
	if((n>=2)&&!memcmp(d,"BM",2))return "BMP";
	if((n>=12)&&!memcmp(d,"RIFF",4)&&!memcmp(d+8,"WEBP",4))return "WebP";
	if((n>=4)&&!memcmp(d,"8BPS",4))return "PSD";
	if((n>=6)&&(!memcmp(d,"#?RADIANCE",n<10?n:10)||!memcmp(d,"#?RGBE",6)))return "HDR";
	if((n>=2)&&(d[0]=='P')&&((d[1]=='5')||(d[1]=='6')))return "PNM";
	if(hasExt(path,".tga"))return "TGA";
	return nullptr;
}

// The EXIF orientation of a JPEG, 1 (upright) to 8.
static int jpegOrientation(const uint8_t* d, size_t n)
{
	size_t i=2;
	while(i+4<=n)
	{
		if(d[i]!=0xFF)return 1;
		int marker=d[i+1];
		size_t len=(d[i+2]<<8)|d[i+3];
		if((marker==0xDA)||(marker==0xD9))return 1;   // the picture data starts
		if((marker==0xE1)&&(i+4+len-2<=n)&&(len>=16)&&!memcmp(d+i+4,"Exif\0\0",6))
		{
			const uint8_t* t=d+i+10;
			size_t tn=len-8;
			bool le=(t[0]=='I');
			auto u16=[&](size_t o)->int{
				if(o+2>tn)return 0;
				return le?(t[o]|(t[o+1]<<8)):((t[o]<<8)|t[o+1]);
			};
			auto u32=[&](size_t o)->size_t{
				if(o+4>tn)return 0;
				if(le)return t[o]|(t[o+1]<<8)|(t[o+2]<<16)|((size_t)t[o+3]<<24);
				return ((size_t)t[o]<<24)|(t[o+1]<<16)|(t[o+2]<<8)|t[o+3];
			};
			size_t ifd=u32(4);
			int count=u16(ifd);
			for(int k=0;k<count;k++)
			{
				size_t e=ifd+2+k*12;
				if(e+12>tn)break;
				if(u16(e)==0x112)
				{
					int o=u16(e+8);
					if((o>=1)&&(o<=8))return o;
					return 1;
				}
			}
			return 1;
		}
		i+=2+len;
	}
	return 1;
}

// Turns a picture as an EXIF orientation says (or 6 to turn it a quarter clockwise).
static void orient(Picture& p, int o)
{
	if(o<=1)return;
	int W=p.w;
	int H=p.h;
	bool swap=(o>=5);
	int nw=swap?H:W;
	int nh=swap?W:H;
	for(Frame& f : p.frames)
	{
		std::vector<uint8_t> out((size_t)nw*nh*4);
		const uint32_t* src=(const uint32_t*)f.rgba.data();
		uint32_t* dst=(uint32_t*)out.data();
		for(int y=0;y<nh;y++)
			for(int x=0;x<nw;x++)
			{
				int sx=x;
				int sy=y;
				if(o==2){sx=W-1-x;sy=y;}
				else if(o==3){sx=W-1-x;sy=H-1-y;}
				else if(o==4){sx=x;sy=H-1-y;}
				else if(o==5){sx=y;sy=x;}
				else if(o==6){sx=y;sy=H-1-x;}
				else if(o==7){sx=W-1-y;sy=H-1-x;}
				else if(o==8){sx=W-1-y;sy=x;}
				dst[(size_t)y*nw+x]=src[(size_t)sy*W+sx];
			}
		f.rgba.swap(out);
	}
	p.w=nw;
	p.h=nh;
}

#ifdef HAVE_WEBP
static bool decodeWebp(const std::vector<uint8_t>& data, Picture& p, std::string& err)
{
	WebPData wd;
	wd.bytes=data.data();
	wd.size=data.size();
	if(!webpLoad())
	{
		err="WebP needs libwebp (libwebpdemux.so.2), which this machine does not have.";
		return false;
	}
	WebPAnimDecoderOptions opt;
	if(!pOptionsInit(&opt,WEBP_DEMUX_ABI_VERSION))
	{
		err="This libwebp is too old.";
		return false;
	}
	opt.color_mode=MODE_RGBA;
	opt.use_threads=1;
	WebPAnimDecoder* dec=pNew(&wd,&opt,WEBP_DEMUX_ABI_VERSION);
	if(!dec)
	{
		err="This WebP file could not be decoded.";
		return false;
	}
	WebPAnimInfo info;
	pGetInfo(dec,&info);
	p.w=info.canvas_width;
	p.h=info.canvas_height;
	int prev=0;
	while(pHasMore(dec))
	{
		uint8_t* buf=nullptr;
		int ts=0;
		if(!pGetNext(dec,&buf,&ts))break;
		Frame f;
		f.rgba.assign(buf,buf+(size_t)p.w*p.h*4);
		f.delay=ts-prev;
		prev=ts;
		p.frames.push_back(std::move(f));
	}
	pDelete(dec);
	if(p.frames.empty())
	{
		err="This WebP file has no pictures.";
		return false;
	}
	return true;
}
#endif

static bool decode(const std::string& path, Picture& p, std::string& err)
{
	std::vector<uint8_t> data;
	if(!readFile(path,data,err))return false;
	const char* fmt=sniff(data.data(),data.size(),path.c_str());
	if(!fmt)
	{
		err="This is not a picture t2fc knows.";
		return false;
	}
	p.format=fmt;
	if(!strcmp(fmt,"SVG"))return decodeSvg(path,p,err);
	if(!strcmp(fmt,"WebP"))
	{
#ifdef HAVE_WEBP
		return decodeWebp(data,p,err);
#else
		err="WebP needs libwebp: build img_dl.so with the libwebp headers installed.";
		return false;
#endif
	}
	if(data.size()>INT32_MAX)
	{
		err="The file is too big.";
		return false;
	}
	int comp=0;
	if(!strcmp(fmt,"GIF"))
	{
		int* delays=nullptr;
		int frames=0;
		stbi_uc* px=stbi_load_gif_from_memory(data.data(),(int)data.size(),&delays,&p.w,&p.h,&frames,&comp,4);
		if(!px)
		{
			err=stbi_failure_reason();
			return false;
		}
		size_t one=(size_t)p.w*p.h*4;
		for(int k=0;k<frames;k++)
		{
			Frame f;
			f.rgba.assign(px+one*k,px+one*(k+1));
			f.delay=delays?delays[k]:100;
			p.frames.push_back(std::move(f));
		}
		stbi_image_free(px);
		if(delays)STBI_FREE(delays);
		return !p.frames.empty();
	}
	stbi_uc* px=stbi_load_from_memory(data.data(),(int)data.size(),&p.w,&p.h,&comp,4);
	if(!px)
	{
		err=stbi_failure_reason();
		return false;
	}
	Frame f;
	f.rgba.assign(px,px+(size_t)p.w*p.h*4);
	stbi_image_free(px);
	p.frames.push_back(std::move(f));
	if(!strcmp(fmt,"JPEG"))orient(p,jpegOrientation(data.data(),data.size()));
	return true;
}

static void worker(int s)
{
	Slot& sl=slots[s];
	while(true)
	{
		std::string path;
		int gen;
		{
			std::lock_guard<std::mutex> lk(sl.m);
			if(sl.doneGen==sl.wantGen)
			{
				sl.busy=false;
				return;
			}
			gen=sl.wantGen;
			path=sl.want;
		}
		auto pic=std::make_shared<Picture>();
		std::string err;
		bool ok=false;
		if(!path.empty())ok=decode(path,*pic,err);
		std::lock_guard<std::mutex> lk(sl.m);
		if((gen==sl.wantGen)&&!path.empty())
		{
			if(ok)
			{
				sl.pic=pic;
				sl.state=2;
				sl.err.clear();
			}
			else
			{
				sl.pic.reset();
				sl.state=-1;
				sl.err=err;
			}
			sl.version++;
		}
		sl.doneGen=gen;
	}
}

// ---------------------------------------------------------------- videos

struct Video
{
	std::mutex m;              // after the slot's lock, never the other way round
	std::condition_variable cv;
	bool stop=false;
	bool paused=false;
	bool atEnd=false;
	long long seek=-1;         // ms to go to, or -1
	int stepFwd=0;             // frames to show on while paused
	pid_t pid=0;
	pid_t probePid=0;          // gst-discoverer, while it runs
	int probed=0;              // GStreamer: 0 being looked at, 1 a video, -1 none
	std::string path;
	int maxW=480;
	int maxH=360;
	int fps=12;                // at most this many frames a second, 0 the video's own
	double rate=12;            // frames a second as played: the video's own, or fps
	bool loop=true;
	// what is known about it
	long long pos=0;           // ms of the frame shown
	long long dur=0;           // ms, 0 when unknown
	int srcW=0;
	int srcH=0;
	int shown=0;               // counts the frames shown
	std::string codec;
};

// The program that decodes videos: ffmpeg, or else GStreamer's gst-launch-1.0 (with
// gst-discoverer-1.0 to learn the size and length), or none, when videos are not
// pictures at all. T2FC_VIDEO=ffmpeg, gstreamer or none picks one.
#define ENG_NONE 0
#define ENG_FFMPEG 1
#define ENG_GST 2
static int engineState=-1;
static std::mutex engineLock;

static bool onPath(const char* prog)
{
	const char* path=getenv("PATH");
	if(!path)path="/usr/bin:/bin";
	std::string all=path;
	size_t a=0;
	while(a<=all.size())
	{
		size_t b=all.find(':',a);
		if(b==std::string::npos)b=all.size();
		std::string f=(b>a?all.substr(a,b-a):std::string("."))+"/"+prog;
		if(access(f.c_str(),X_OK)==0)return true;
		a=b+1;
	}
	return false;
}

static int videoEngine()
{
	std::lock_guard<std::mutex> lk(engineLock);
	if(engineState>=0)return engineState;
	bool ff=onPath("ffmpeg");
	bool gst=onPath("gst-launch-1.0")&&onPath("gst-discoverer-1.0");
	const char* want=getenv("T2FC_VIDEO");
	engineState=ENG_NONE;
	if(want&&!strcmp(want,"none"))engineState=ENG_NONE;
	else if(want&&!strcmp(want,"gstreamer"))engineState=gst?ENG_GST:ENG_NONE;
	else if(want&&!strcmp(want,"ffmpeg"))engineState=ff?ENG_FFMPEG:ENG_NONE;
	else if(ff)engineState=ENG_FFMPEG;
	else if(gst)engineState=ENG_GST;
	return engineState;
}

// The container of a video, from its first bytes (16 are enough), or nullptr.
static const char* sniffVideo(const uint8_t* d, size_t n, const char* path)
{
	if((n>=12)&&!memcmp(d+4,"ftyp",4))
	{
		// ISO media, but HEIF/AVIF pictures and M4A sound are that too
		static const char* notVideo[]={"heic","heix","heim","heis","mif1","msf1","avif","avis","M4A ","M4B ","M4P ","F4A ","F4B "};
		for(const char* b : notVideo)
			if(!memcmp(d+8,b,4))return nullptr;
		if(!memcmp(d+8,"qt  ",4))return "MOV";
		return "MP4";
	}
	if(hasExt(path,".mka")||hasExt(path,".weba"))return nullptr;   // sound only
	if((n>=4)&&(d[0]==0x1A)&&(d[1]==0x45)&&(d[2]==0xDF)&&(d[3]==0xA3))return hasExt(path,".webm")?"WebM":"MKV";
	if((n>=12)&&!memcmp(d,"RIFF",4)&&!memcmp(d+8,"AVI ",4))return "AVI";
	if((n>=4)&&!memcmp(d,"FLV\x01",4))return "FLV";
	if((n>=8)&&!memcmp(d,"\x30\x26\xB2\x75\x8E\x66\xCF\x11",8))return "WMV";
	if((n>=4)&&(d[0]==0)&&(d[1]==0)&&(d[2]==1)&&((d[3]==0xBA)||(d[3]==0xB3)))return "MPEG";
	if((n>=1)&&(d[0]==0x47)&&(hasExt(path,".ts")||hasExt(path,".m2ts")||hasExt(path,".mts")))return "MPEG-TS";
	if((n>=4)&&!memcmp(d,"OggS",4)&&hasExt(path,".ogv"))return "Ogg";
	return nullptr;
}

static long long nowMs()
{
	return std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::steady_clock::now().time_since_epoch()).count();
}

// "00:01:23.45" into ms, or -1.
static long long parseClock(const char* t)
{
	int h=0,m=0;
	double sec=0;
	if(sscanf(t,"%d:%d:%lf",&h,&m,&sec)!=3)return -1;
	return (long long)((h*3600+m*60)*1000LL+sec*1000.0+0.5);
}

// The first "WxH" in a line of ffmpeg's ("1280x720", not "0x31637661").
static bool parseSize(const std::string& l, int& w, int& h)
{
	for(size_t i=0;i+2<l.size();i++)
	{
		if((l[i]<'1')||(l[i]>'9'))continue;
		if((i>0)&&(l[i-1]!=' '))continue;
		size_t k=i;
		while((k<l.size())&&isdigit((unsigned char)l[k]))k++;
		if((k>=l.size())||(l[k]!='x'))continue;
		size_t j=k+1;
		if((j>=l.size())||!isdigit((unsigned char)l[j]))continue;
		while((j<l.size())&&isdigit((unsigned char)l[j]))j++;
		if((j<l.size())&&(l[j]!=' ')&&(l[j]!=',')&&(l[j]!='['))continue;
		w=atoi(l.c_str()+i);
		h=atoi(l.c_str()+k+1);
		if((w>0)&&(h>0))return true;
	}
	return false;
}

// Starts a program with stdin from /dev/null; out gets its standard output, err its
// standard error. Returns its pid, 0 if it could not be started.
// GStreamer's hardware decoders (NVIDIA, VA, V4L2) take seconds to start, which a
// small picture is not worth: they are made the last choice.
static const char* gstSoftware=
	"nvh264dec:0,nvh265dec:0,nvav1dec:0,nvvp8dec:0,nvvp9dec:0,nvmpeg2videodec:0,"
	"nvmpeg4videodec:0,nvmpegvideodec:0,nvjpegdec:0,"
	"vah264dec:0,vah265dec:0,vaav1dec:0,vavp8dec:0,vavp9dec:0,vampeg2dec:0,vajpegdec:0,"
	"vaapih264dec:0,vaapih265dec:0,vaapiav1dec:0,vaapivp8dec:0,vaapivp9dec:0,vaapimpeg2dec:0,"
	"v4l2h264dec:0,v4l2h265dec:0,v4l2vp8dec:0,v4l2vp9dec:0,v4l2mpeg2dec:0,v4l2mpeg4dec:0";

static pid_t spawnProg(std::vector<std::string>& args, int& out, int& err)
{
	int po[2],pe[2];
	if(pipe2(po,O_CLOEXEC)!=0)return 0;
	if(pipe2(pe,O_CLOEXEC)!=0)
	{
		close(po[0]);
		close(po[1]);
		return 0;
	}
	std::vector<char*> argv;
	for(std::string& a : args)argv.push_back((char*)a.c_str());
	argv.push_back(nullptr);
	posix_spawn_file_actions_t fa;
	posix_spawn_file_actions_init(&fa);
	posix_spawn_file_actions_addopen(&fa,0,"/dev/null",O_RDONLY,0);
	posix_spawn_file_actions_adddup2(&fa,po[1],1);
	posix_spawn_file_actions_adddup2(&fa,pe[1],2);
	pid_t pid=0;
	// the environment, with gstSoftware for GStreamer
	std::vector<std::string> envs;
	std::string rank=std::string("GST_PLUGIN_FEATURE_RANK=")+gstSoftware;
	for(char** e=environ;*e;e++)
	{
		if(!strncmp(*e,"GST_PLUGIN_FEATURE_RANK=",24))
		{
			// what is set there wins, so it goes after
			rank=rank+","+(*e+24);
			continue;
		}
		envs.push_back(*e);
	}
	envs.push_back(rank);
	std::vector<char*> envp;
	for(std::string& e : envs)envp.push_back((char*)e.c_str());
	envp.push_back(nullptr);
	int r=posix_spawnp(&pid,argv[0],&fa,nullptr,argv.data(),envp.data());
	posix_spawn_file_actions_destroy(&fa);
	close(po[1]);
	close(pe[1]);
	if(r!=0)
	{
		close(po[0]);
		close(pe[0]);
		return 0;
	}
	out=po[0];
	err=pe[0];
	return pid;
}

// Records a started program as the video's, or kills it when the video has stopped.
static void videoPid(Video& v, pid_t pid)
{
	std::lock_guard<std::mutex> lk(v.m);
	v.pid=pid;
	if(v.stop&&pid)kill(pid,SIGKILL);
}

// Reads a line of fd into line, without its end; false at the end of it.
static bool readLine(int fd, std::string& line)
{
	line.clear();
	char c;
	while(read(fd,&c,1)==1)
	{
		if((c=='\n')||(c=='\r'))
		{
			if(line.empty())continue;
			return true;
		}
		line+=c;
	}
	return !line.empty();
}

// ffmpeg from ms start, frames no bigger than maxW*maxH. Reads what it says before
// the frames: the length, the video stream, and w*h, the size of the frames it
// sends (0 when it sends none; last is then its last words).
static pid_t startFfmpeg(Video& v, long long start, int& out, int& err, int& w, int& h, std::string& last)
{
	char ss[32];
	snprintf(ss,sizeof ss,"%.3f",start/1000.0);
	char vf[256];
	// square pixels, the frame rate, then no bigger than maxW*maxH
	snprintf(vf,sizeof vf,"scale=trunc(iw*sar/2)*2:ih,setsar=1,fps=%.4f,"
		"scale=w=min(%d\\,iw):h=min(%d\\,ih):force_original_aspect_ratio=decrease:flags=area",
		v.rate,v.maxW,v.maxH);
	std::vector<std::string> args={"ffmpeg","-hide_banner","-nostdin","-nostats","-loglevel","info",
		"-ss",ss,"-i",v.path,"-an","-sn","-dn","-vf",vf,"-pix_fmt","rgba","-f","rawvideo","pipe:1"};
	pid_t pid=spawnProg(args,out,err);
	if(!pid)return 0;
	videoPid(v,pid);
	std::string line;
	bool output=false;
	w=0;
	h=0;
	while((w==0)&&readLine(err,line))
	{
		size_t at;
		if((at=line.find("Duration: "))!=std::string::npos)
		{
			long long d=parseClock(line.c_str()+at+10);
			std::lock_guard<std::mutex> lk(v.m);
			if(d>0)v.dur=d;
		}
		if(line.find("Output #0")!=std::string::npos)output=true;
		if((at=line.find("Video: "))!=std::string::npos)
		{
			int a=0,b=0;
			if(output)
			{
				if(parseSize(line,a,b))
				{
					w=a;
					h=b;
				}
			}
			else
			{
				std::string codec=line.substr(at+7);
				size_t e=codec.find_first_of(" ,");
				if(e!=std::string::npos)codec.resize(e);
				parseSize(line,a,b);
				std::lock_guard<std::mutex> lk(v.m);
				if(v.codec.empty())
				{
					v.codec=codec;
					v.srcW=a;
					v.srcH=b;
				}
			}
		}
		last=line;
	}
	return pid;
}

// GStreamer's gst-discoverer-1.0 on the video: its length, codec, size and pixel
// shape. False when it has no video stream.
static bool gstDiscover(Video& v)
{
	std::vector<std::string> args={"gst-discoverer-1.0",v.path};
	int out=-1,err=-1;
	pid_t pid=spawnProg(args,out,err);
	if(!pid)return false;
	{
		std::lock_guard<std::mutex> lk(v.m);
		v.probePid=pid;
		if(v.stop)kill(pid,SIGKILL);
	}
	close(err);
	std::string line;
	bool inVideo=false;
	bool found=false;
	int w=0,h=0;
	long long dur=0;
	std::string codec;
	while(readLine(out,line))
	{
		size_t at;
		size_t k=line.find_first_not_of(' ');
		if(k==std::string::npos)continue;
		std::string t=line.substr(k);
		if(!t.compare(0,10,"Duration: "))dur=parseClock(t.c_str()+10);
		else if(!t.compare(0,7,"video #"))
		{
			inVideo=!found;
			found=true;
			if(inVideo&&((at=t.find(": "))!=std::string::npos))
			{
				codec=t.substr(at+2);
				size_t e=codec.find(" (");
				if(e!=std::string::npos)codec.resize(e);
			}
		}
		else if(!t.compare(0,7,"audio #")||!t.compare(0,10,"subtitles #")||!t.compare(0,11,"container #"))inVideo=false;
		else if(inVideo&&!t.compare(0,7,"Width: "))w=atoi(t.c_str()+7);
		else if(inVideo&&!t.compare(0,8,"Height: "))h=atoi(t.c_str()+8);
	}
	close(out);
	waitpid(pid,nullptr,0);
	std::lock_guard<std::mutex> lk(v.m);
	v.probePid=0;
	bool ok=found&&(w>0)&&(h>0);
	v.probed=ok?1:-1;
	if(ok)
	{
		if(dur>0)v.dur=dur;
		v.codec=codec;
		v.srcW=w;
		v.srcH=h;
	}
	v.cv.notify_all();
	return ok;
}

// gst-discoverer is slow to start (seconds), so it runs beside the playing.
// The video's own frame rate, from ffprobe ("30000/1001"), or 0 when not known.
static double probeRate(const std::string& path)
{
	if(!onPath("ffprobe"))return 0;
	std::vector<std::string> args={"ffprobe","-v","error","-select_streams","v:0",
		"-show_entries","stream=avg_frame_rate,r_frame_rate","-of","default=nw=1",path};
	int out=-1,err=-1;
	pid_t pid=spawnProg(args,out,err);
	if(!pid)return 0;
	close(err);
	double avg=0,r=0;
	std::string line;
	while(readLine(out,line))
	{
		size_t eq=line.find('=');
		if(eq==std::string::npos)continue;
		double a=0,b=1;
		if(sscanf(line.c_str()+eq+1,"%lf/%lf",&a,&b)<1)continue;
		double x=(b>0)?a/b:0;
		if(!line.compare(0,eq,"avg_frame_rate"))avg=x;
		else if(!line.compare(0,eq,"r_frame_rate"))r=x;
	}
	close(out);
	waitpid(pid,nullptr,0);
	// the average, unless it is missing or odd (variable rate files)
	if((avg>=1)&&(avg<=240))return avg;
	if((r>=1)&&(r<=240))return r;
	return 0;
}

// The rate the video plays at: its own, no more than its cap (fps, 0 none) and 60.
static void videoRate(Video& v)
{
	double own=probeRate(v.path);
	double cap=v.fps>0?v.fps:60;
	if(cap>60)cap=60;
	double r=own>0?own:(v.fps>0?v.fps:30);
	if(r>cap)r=cap;
	std::lock_guard<std::mutex> lk(v.m);
	v.rate=r;
}

static void gstProbe(std::shared_ptr<Video> v)
{
	gstDiscover(*v);
}

// gst-launch-1.0 from the start (it cannot seek: the frames before are skipped),
// w*h frames of fps a second on its standard output, the video fitted in with
// borders.
static pid_t startGst(Video& v, int w, int h, int& out, int& err)
{
	// gst-launch joins its arguments into one pipeline description: the file name
	// goes in quotes
	std::string loc="location=\"";
	for(char c : v.path)
	{
		if((c=='"')||(c=='\\'))loc+='\\';
		loc+=c;
	}
	loc+='"';
	char caps[200];
	snprintf(caps,sizeof caps,"video/x-raw,format=RGBA,width=%d,height=%d,framerate=%d/1000,pixel-aspect-ratio=1/1",w,h,(int)(v.rate*1000+0.5));
	std::vector<std::string> args={"gst-launch-1.0","-q","filesrc",loc,"!","decodebin","!",
		"videoconvert","!","videoscale","!","videorate","!",caps,"!","fdsink","fd=1"};
	pid_t pid=spawnProg(args,out,err);
	if(pid)videoPid(v,pid);
	return pid;
}

static bool readAll(int fd, uint8_t* buf, size_t n)
{
	size_t got=0;
	while(got<n)
	{
		ssize_t r=read(fd,buf+got,n-got);
		if(r<0)
		{
			if(errno==EINTR)continue;
			return false;
		}
		if(r==0)return false;
		got+=r;
	}
	return true;
}

// Publishes a frame, or an error, if the video still plays in slot s.
static bool videoPublish(int s, const std::shared_ptr<Video>& v, std::shared_ptr<Picture> pic, const std::string& err)
{
	Slot& sl=slots[s];
	std::lock_guard<std::mutex> lk(sl.m);
	if(sl.vid!=v)return false;
	if(pic)
	{
		sl.pic=pic;
		sl.state=2;
		sl.err.clear();
	}
	else
	{
		sl.pic.reset();
		sl.state=-1;
		sl.err=err;
	}
	sl.version++;
	return true;
}

static void videoRun(int s, std::shared_ptr<Video> v)
{
	int engine=videoEngine();
	long long start=0;
	bool everShown=false;
	// GStreamer: frames of the whole maxW*maxH, as the size is not known in time
	int gw=v->maxW&~1;
	int gh=v->maxH&~1;
	if(engine==ENG_GST)std::thread(gstProbe,v).detach();
	videoRate(*v);
	double rate=v->rate;
	int frameMs=(int)(1000/rate);
	while(true)
	{
		int out=-1,err=-1,w=0,h=0;
		std::string last;
		long long t0=start;         // the time of the first frame the program sends
		pid_t pid=0;
		if(engine==ENG_GST)
		{
			pid=startGst(*v,gw,gh,out,err);
			w=gw;
			h=gh;
			t0=0;
		}
		else pid=startFfmpeg(*v,start,out,err,w,h,last);
		if(!pid)
		{
			videoPublish(s,v,nullptr,engine==ENG_GST?"gst-launch-1.0 could not be started.":"ffmpeg could not be started.");
			return;
		}
		fcntl(err,F_SETFL,fcntl(err,F_GETFL)|O_NONBLOCK);
		long long target=start;     // frames before this are skipped
		long long wall0=0;          // the frame of time tw0 was shown at wall0
		long long tw0=-1;
		int n=0;                    // frames read
		int shownHere=0;
		if(w>0)
		{
			size_t bytes=(size_t)w*h*4;
			std::vector<uint8_t> skip;
			while(true)
			{
				long long t=t0+(long long)(n*1000/rate);
				bool show=t+frameMs/2>=target;
				std::shared_ptr<Picture> pic;
				uint8_t* buf;
				if(show)
				{
					pic=std::make_shared<Picture>();
					pic->w=w;
					pic->h=h;
					pic->frames.resize(1);
					pic->frames[0].rgba.resize(bytes);
					pic->frames[0].delay=frameMs;
					buf=pic->frames[0].rgba.data();
				}
				else
				{
					skip.resize(bytes);
					buf=skip.data();
				}
				if(!readAll(out,buf,bytes))break;
				n++;
				char junk[4096];
				ssize_t r;
				while((r=read(err,junk,sizeof junk-1))>0)
				{
					junk[r]=0;
					std::string words(junk);
					while(!words.empty()&&((words.back()=='\n')||(words.back()=='\r')))words.pop_back();
					size_t nl=words.find_last_of("\n\r");
					if(!words.empty())last=nl==std::string::npos?words:words.substr(nl+1);
				}
				if(!show)
				{
					std::lock_guard<std::mutex> lk(v->m);
					if(v->stop||((v->seek>=0)&&(v->seek<t)))break;
					continue;
				}
				{
					std::lock_guard<std::mutex> lk(v->m);
					pic->format=v->codec;
					v->pos=t;
					v->shown++;
				}
				if(!videoPublish(s,v,pic,""))break;
				everShown=true;
				shownHere++;
				if(tw0<0)
				{
					tw0=t;
					wall0=nowMs();
				}
				// wait for the next frame's time, or a pause, seek or stop
				long long next=t0+(long long)(n*1000/rate);   // n counts this one
				std::unique_lock<std::mutex> lk(v->m);
				while(true)
				{
					if(v->stop)break;
					if(v->seek>=0)
					{
						// GStreamer goes on reading up to a later time; anything
						// else starts again from there
						if((engine==ENG_GST)&&(v->seek>t))
						{
							target=v->seek;
							v->seek=-1;
							tw0=-1;
						}
						break;
					}
					if(v->paused&&(v->stepFwd>0))
					{
						// one frame on, then paused again
						v->stepFwd--;
						break;
					}
					if(v->paused)
					{
						v->cv.wait(lk);
						tw0=next;
						wall0=nowMs();
						continue;
					}
					long long left=wall0+(next-tw0)-nowMs();
					if(left<=0)break;
					v->cv.wait_for(lk,std::chrono::milliseconds(left));
				}
				if(v->stop||(v->seek>=0))break;
			}
		}
		kill(pid,SIGKILL);
		close(out);
		close(err);
		waitpid(pid,nullptr,0);
		std::unique_lock<std::mutex> lk(v->m);
		v->pid=0;
		if(v->stop)return;
		if(v->seek>=0)
		{
			start=v->seek;
			v->seek=-1;
			v->atEnd=false;
			continue;
		}
		if((shownHere==0)&&(!everShown||(start==0)))
		{
			// GStreamer: what gst-discoverer says, when it is done
			if(engine==ENG_GST)
				v->cv.wait_for(lk,std::chrono::seconds(15),[&]{return v->stop||(v->probed!=0);});
			if(v->stop)return;
			lk.unlock();
			std::string why=last;
			if(v->codec.empty())why="There is no video in this file.";
			else if(why.empty())why="No frames came from the video.";
			videoPublish(s,v,nullptr,why);
			return;
		}
		// the end: again from the start, or stay on the last frame until told
		if(v->loop)
		{
			start=0;
			continue;
		}
		v->paused=true;
		v->atEnd=true;
		while(!v->stop&&(v->seek<0)&&v->paused)v->cv.wait(lk);
		if(v->stop)return;
		v->atEnd=false;
		if(v->seek>=0)
		{
			start=v->seek;
			v->seek=-1;
		}
		else start=0;
	}
}

// Ends the video of a slot whose lock is held.
static void videoStop(Slot& sl)
{
	if(!sl.vid)return;
	std::shared_ptr<Video> v=sl.vid;
	sl.vid.reset();
	std::lock_guard<std::mutex> lk(v->m);
	v->stop=true;
	if(v->pid)kill(v->pid,SIGKILL);
	if(v->probePid)kill(v->probePid,SIGKILL);
	v->cv.notify_all();
}

// ---------------------------------------------------------------- PDF
// A PDF is shown a page at a time. The page is drawn by poppler, through
// libpoppler-glib opened at run time like librsvg (no headers needed), or, on a
// machine without it, by poppler-utils' pdftoppm (with pdfinfo for the pages). With
// neither PDFs are not pictures. T2FC_PDF=poppler, pdftoppm or none picks one.
//
// The page's picture is the page at 96 dots an inch (so 100% is its size on paper,
// as browsers show it); a view that zooms in past that asks for the part it shows
// drawn sharper (the slot's tile), and shows the page meanwhile. A thread of the
// slot's own draws: the page asked for (img_page), the parts asked for, and then the
// pages before and after, so that turning to them is quick.
#include <poll.h>

#define PDF_NONE 0
#define PDF_POPPLER 1
#define PDF_TOOLS 2
#define PDF_DPI 96.0
#define PDF_MAXSIDE 4096       // the page's picture is no longer than this
#define PDF_TILEPX 40000000.0  // a sharper part has no more pixels than this
#define PDF_MAXZOOM 16.0       // nor is it drawn more than this many times bigger
#define PDF_CACHE 6            // pages kept drawn

static void* (*popNewFromFile)(const char*,const char*,SvgError**)=nullptr;
static int (*popNPages)(void*)=nullptr;
static void* (*popGetPage)(void*,int)=nullptr;
static void (*popPageSize)(void*,double*,double*)=nullptr;
static void (*popRender)(void*,void*)=nullptr;
static void (*gUnref)(void*)=nullptr;
static void (*gErrorFree)(SvgError*)=nullptr;
static char* (*gToUri)(const char*,const char*,SvgError**)=nullptr;
static void (*gFree)(void*)=nullptr;
static void* (*pcSurfaceCreate)(int,int,int)=nullptr;
static void* (*pcCreate)(void*)=nullptr;
static void (*pcDestroy)(void*)=nullptr;
static void (*pcTranslate)(void*,double,double)=nullptr;
static void (*pcScale)(void*,double,double)=nullptr;
static void (*pcSetRgb)(void*,double,double,double)=nullptr;
static void (*pcPaint)(void*)=nullptr;
static void (*pcSurfaceFlush)(void*)=nullptr;
static void (*pcSurfaceDestroy)(void*)=nullptr;
static int (*pcSurfaceStatus)(void*)=nullptr;
static unsigned char* (*pcSurfaceData)(void*)=nullptr;
static int (*pcSurfaceStride)(void*)=nullptr;

static bool popplerLoad()
{
	void* h=dlopen("libpoppler-glib.so.8",RTLD_NOW|RTLD_LOCAL);
	if(!h)h=dlopen("libpoppler-glib.so",RTLD_NOW|RTLD_LOCAL);
	if(!h)return false;
	#define PDF_SYM(v,name) *(void**)&v=dlsym(h,name)
	PDF_SYM(popNewFromFile,"poppler_document_new_from_file");
	PDF_SYM(popNPages,"poppler_document_get_n_pages");
	PDF_SYM(popGetPage,"poppler_document_get_page");
	PDF_SYM(popPageSize,"poppler_page_get_size");
	PDF_SYM(popRender,"poppler_page_render");
	PDF_SYM(gUnref,"g_object_unref");
	PDF_SYM(gErrorFree,"g_error_free");
	PDF_SYM(gToUri,"g_filename_to_uri");
	PDF_SYM(gFree,"g_free");
	PDF_SYM(pcSurfaceCreate,"cairo_image_surface_create");
	PDF_SYM(pcCreate,"cairo_create");
	PDF_SYM(pcDestroy,"cairo_destroy");
	PDF_SYM(pcTranslate,"cairo_translate");
	PDF_SYM(pcScale,"cairo_scale");
	PDF_SYM(pcSetRgb,"cairo_set_source_rgb");
	PDF_SYM(pcPaint,"cairo_paint");
	PDF_SYM(pcSurfaceFlush,"cairo_surface_flush");
	PDF_SYM(pcSurfaceDestroy,"cairo_surface_destroy");
	PDF_SYM(pcSurfaceStatus,"cairo_surface_status");
	PDF_SYM(pcSurfaceData,"cairo_image_surface_get_data");
	PDF_SYM(pcSurfaceStride,"cairo_image_surface_get_stride");
	#undef PDF_SYM
	return popNewFromFile&&popNPages&&popGetPage&&popPageSize&&popRender&&gUnref&&
		gErrorFree&&gToUri&&gFree&&pcSurfaceCreate&&pcCreate&&pcDestroy&&pcTranslate&&
		pcScale&&pcSetRgb&&pcPaint&&pcSurfaceFlush&&pcSurfaceDestroy&&pcSurfaceStatus&&
		pcSurfaceData&&pcSurfaceStride;
}

static int pdfState=-1;
static std::mutex pdfLock;

static int pdfEngine()
{
	std::lock_guard<std::mutex> lk(pdfLock);
	if(pdfState>=0)return pdfState;
	const char* want=getenv("T2FC_PDF");
	bool tools=onPath("pdftoppm")&&onPath("pdfinfo");
	pdfState=PDF_NONE;
	if(want&&!strcmp(want,"none"))pdfState=PDF_NONE;
	else if(want&&!strcmp(want,"pdftoppm"))pdfState=tools?PDF_TOOLS:PDF_NONE;
	else if(popplerLoad())pdfState=PDF_POPPLER;
	else if(want&&!strcmp(want,"poppler"))pdfState=PDF_NONE;
	else if(tools)pdfState=PDF_TOOLS;
	return pdfState;
}

// A PDF by its first bytes: "%PDF-" at the start (after a little junk, as readers
// allow, when the name ends in .pdf).
static bool sniffPdf(const uint8_t* d, size_t n, const char* path)
{
	if((n>=5)&&!memcmp(d,"%PDF-",5))return true;
	if(!hasExt(path,".pdf"))return false;
	for(size_t i=0;i+5<=n;i++)
		if(!memcmp(d+i,"%PDF-",5))return true;
	return false;
}

struct Doc
{
	std::mutex m;              // after the slot's lock, never the other way round
	std::condition_variable cv;
	bool stop=false;
	pid_t pid=0;               // pdftoppm or pdfinfo, while it runs
	std::string path;
	int engine=PDF_NONE;
	// asked for
	int want=0;                // the page
	int rot=0;                 // img_rotate's quarter turns
	bool tileAsk=false;        // a sharper part: of the page drawn tFW*tFH big (turned
	int tPage=0;               // by tRot), tW*tH pixels from tX,tY on
	int tRot=0;
	int tFW=0,tFH=0,tX=0,tY=0,tW=0,tH=0;
	int lastFW=0,lastFH=0,lastX=0,lastY=0,lastW=0,lastH=0;   // the last part asked for
	bool working=false;        // draws what is asked for
	// shown
	int shownPage=-1;
	int shownRot=0;
	// the thread's own
	int pages=0;
	void* pdoc=nullptr;        // poppler's document
	std::vector<double> ptW;   // the pages' sizes in points, as the page turns itself
	std::vector<double> ptH;
	std::vector<int> pageRot;  // and how it does (pdftoppm needs it)
	std::vector<std::pair<int,std::shared_ptr<Picture>>> cache;   // drawn pages, latest last
};

// Runs a program to its end with what it writes to out and err; false when it could
// not be started or did not end well. d, when given, can kill it.
static bool runCollect(std::vector<std::string> args, std::string& out, std::string& err, Doc* d)
{
	int fo=-1,fe=-1;
	pid_t pid=spawnProg(args,fo,fe);
	if(!pid)
	{
		err=args[0]+" could not be started.";
		return false;
	}
	if(d)
	{
		std::lock_guard<std::mutex> lk(d->m);
		d->pid=pid;
		if(d->stop)kill(pid,SIGKILL);
	}
	pollfd fds[2]={{fo,POLLIN,0},{fe,POLLIN,0}};
	int open=2;
	std::vector<char> buf(1<<16);
	while(open>0)
	{
		if(poll(fds,2,-1)<0)
		{
			if(errno==EINTR)continue;
			break;
		}
		for(int i=0;i<2;i++)
		{
			if((fds[i].fd<0)||!fds[i].revents)continue;
			ssize_t r=read(fds[i].fd,buf.data(),buf.size());
			if(r>0)(i?err:out).append(buf.data(),r);
			else if((r==0)||(errno!=EINTR))
			{
				close(fds[i].fd);
				fds[i].fd=-1;
				open--;
			}
		}
	}
	for(int i=0;i<2;i++)
		if(fds[i].fd>=0)close(fds[i].fd);
	int st=0;
	pid_t w;
	do w=waitpid(pid,&st,0);
	while((w<0)&&(errno==EINTR));
	if(d)
	{
		std::lock_guard<std::mutex> lk(d->m);
		d->pid=0;
	}
	return (w==pid)&&WIFEXITED(st)&&(WEXITSTATUS(st)==0);
}

// The last line a program wrote, for an error.
static std::string lastLine(const std::string& t, const char* otherwise)
{
	size_t e=t.find_last_not_of("\r\n \t");
	if(e==std::string::npos)return otherwise;
	size_t b=t.find_last_of('\n',e);
	b=(b==std::string::npos)?0:b+1;
	return t.substr(b,e+1-b);
}

static bool docOpen(Doc& d, std::string& err)
{
	if(d.engine==PDF_POPPLER)
	{
		SvgError* e=nullptr;
		std::string full=d.path;
		char* rp=realpath(d.path.c_str(),nullptr);
		if(rp)
		{
			full=rp;
			free(rp);
		}
		char* uri=gToUri(full.c_str(),nullptr,&e);
		if(!uri)
		{
			err=(e&&e->message)?e->message:"The file could not be named.";
			if(e)gErrorFree(e);
			return false;
		}
		d.pdoc=popNewFromFile(uri,nullptr,&e);
		gFree(uri);
		if(!d.pdoc)
		{
			err=(e&&e->message)?e->message:"This PDF file could not be read.";
			if(e)gErrorFree(e);
			return false;
		}
		int n=popNPages(d.pdoc);
		for(int k=0;k<n;k++)
		{
			double w=0,h=0;
			void* pg=popGetPage(d.pdoc,k);
			if(pg)
			{
				popPageSize(pg,&w,&h);
				gUnref(pg);
			}
			d.ptW.push_back(w>0?w:612);
			d.ptH.push_back(h>0?h:792);
			d.pageRot.push_back(0);
		}
	}
	else
	{
		std::string out,e;
		runCollect({"pdfinfo","-f","1","-l","2147483647",d.path},out,e,&d);
		size_t at=0;
		while(at<out.size())
		{
			size_t nl=out.find('\n',at);
			if(nl==std::string::npos)nl=out.size();
			std::string l=out.substr(at,nl-at);
			at=nl+1;
			int k=0;
			double w=0,h=0;
			int r=0;
			if(sscanf(l.c_str(),"Page %d size: %lf x %lf",&k,&w,&h)==3)
			{
				if((k<1)||(k>1000000))continue;
				if((int)d.ptW.size()<k)
				{
					d.ptW.resize(k,612);
					d.ptH.resize(k,792);
					d.pageRot.resize(k,0);
				}
				d.ptW[k-1]=w>0?w:612;
				d.ptH[k-1]=h>0?h:792;
			}
			else if((sscanf(l.c_str(),"Page %d rot: %d",&k,&r)==2)&&(k>=1)&&(k<=(int)d.pageRot.size()))
			{
				r=((r%360)+360)%360;
				d.pageRot[k-1]=r;
				if((r==90)||(r==270))std::swap(d.ptW[k-1],d.ptH[k-1]);
			}
		}
		if(d.ptW.empty())
		{
			err=lastLine(e,"This PDF file could not be read.");
			return false;
		}
	}
	if(d.ptW.empty())
	{
		err="This PDF file has no pages.";
		return false;
	}
	d.pages=(int)d.ptW.size();
	return true;
}

// Draws page pg (as it turns itself) fw*fh pixels big and gives the w*h of them from
// x,y on, opaque, on white paper.
static bool docDraw(Doc& d, int pg, int fw, int fh, int x, int y, int w, int h, Picture& p, std::string& err)
{
	p.w=w;
	p.h=h;
	Frame f;
	f.rgba.resize((size_t)w*h*4);
	if(d.engine==PDF_POPPLER)
	{
		void* page=popGetPage(d.pdoc,pg);
		if(!page)
		{
			err="This page could not be read.";
			return false;
		}
		void* surf=pcSurfaceCreate(1,w,h);   // CAIRO_FORMAT_RGB24
		if(pcSurfaceStatus(surf))
		{
			pcSurfaceDestroy(surf);
			gUnref(page);
			err="Not enough memory for this page.";
			return false;
		}
		void* cr=pcCreate(surf);
		pcSetRgb(cr,1,1,1);
		pcPaint(cr);
		pcTranslate(cr,-x,-y);
		pcScale(cr,fw/d.ptW[pg],fh/d.ptH[pg]);
		popRender(page,cr);
		pcDestroy(cr);
		pcSurfaceFlush(surf);
		const unsigned char* src=pcSurfaceData(surf);
		int stride=pcSurfaceStride(surf);
		for(int j=0;j<h;j++)
		{
			const uint32_t* row=(const uint32_t*)(src+(size_t)j*stride);
			uint8_t* o=&f.rgba[(size_t)j*w*4];
			for(int i=0;i<w;i++)
			{
				uint32_t v=row[i];
				o[i*4]=(v>>16)&255;
				o[i*4+1]=(v>>8)&255;
				o[i*4+2]=v&255;
				o[i*4+3]=255;
			}
		}
		pcSurfaceDestroy(surf);
		gUnref(page);
	}
	else
	{
		// pdftoppm's size is of the page before it turns itself, the part after
		int sx=fw;
		int sy=fh;
		if((d.pageRot[pg]==90)||(d.pageRot[pg]==270))std::swap(sx,sy);
		std::string out,e;
		std::vector<std::string> args={"pdftoppm","-f",std::to_string(pg+1),"-l",std::to_string(pg+1),
			"-scale-to-x",std::to_string(sx),"-scale-to-y",std::to_string(sy),"-x",std::to_string(x),
			"-y",std::to_string(y),"-W",std::to_string(w),"-H",std::to_string(h),d.path};
		runCollect(args,out,e,&d);
		// "P6 w h 255" and the pixels
		size_t at=0;
		int num[3]={0,0,0};
		bool ok=(out.size()>2)&&(out[0]=='P')&&(out[1]=='6');
		at=2;
		for(int k=0;(k<3)&&ok;k++)
		{
			while((at<out.size())&&isspace((unsigned char)out[at]))at++;
			if((at>=out.size())||!isdigit((unsigned char)out[at]))ok=false;
			while((at<out.size())&&isdigit((unsigned char)out[at]))num[k]=num[k]*10+(out[at++]-'0');
		}
		at++;
		if(!ok||(num[2]!=255)||(num[0]<=0)||(num[1]<=0)||(out.size()<at+(size_t)num[0]*num[1]*3))
		{
			err=lastLine(e,"pdftoppm could not draw this page.");
			return false;
		}
		// what it gives may be a pixel short of what was asked for at the edges
		std::fill(f.rgba.begin(),f.rgba.end(),255);
		const uint8_t* src=(const uint8_t*)out.data()+at;
		int cw=std::min(w,num[0]);
		int ch=std::min(h,num[1]);
		for(int j=0;j<ch;j++)
			for(int i=0;i<cw;i++)
			{
				const uint8_t* q=src+((size_t)j*num[0]+i)*3;
				uint8_t* o=&f.rgba[((size_t)j*w+i)*4];
				o[0]=q[0];
				o[1]=q[1];
				o[2]=q[2];
			}
	}
	p.frames.clear();
	p.frames.push_back(std::move(f));
	return true;
}

// The size of page pg's picture.
static void docPageSize(const Doc& d, int pg, int& w, int& h)
{
	double k=PDF_DPI/72.0;
	double longer=std::max(d.ptW[pg],d.ptH[pg]);
	if(longer*k>PDF_MAXSIDE)k=PDF_MAXSIDE/longer;
	w=std::max(1,(int)std::lround(d.ptW[pg]*k));
	h=std::max(1,(int)std::lround(d.ptH[pg]*k));
}

// Page pg drawn, from the pages kept or anew (and then kept); not turned by rot.
static std::shared_ptr<Picture> docPage(Doc& d, int pg, std::string& err)
{
	for(size_t i=0;i<d.cache.size();i++)
		if(d.cache[i].first==pg)
		{
			auto c=d.cache[i];
			d.cache.erase(d.cache.begin()+i);
			d.cache.push_back(c);
			return c.second;
		}
	auto p=std::make_shared<Picture>();
	int w,h;
	docPageSize(d,pg,w,h);
	if(!docDraw(d,pg,w,h,0,0,w,h,*p,err))return nullptr;
	p->format="PDF";
	p->page=pg;
	p->pages=d.pages;
	p->ptW=d.ptW[pg];
	p->ptH=d.ptH[pg];
	d.cache.push_back({pg,p});
	if(d.cache.size()>PDF_CACHE)d.cache.erase(d.cache.begin());
	return p;
}

static const int rotCode[4]={1,6,3,8};   // quarter turns as orient's EXIF orientations

// p turned by rot quarter turns clockwise, a copy.
static std::shared_ptr<Picture> docTurn(const Picture& p, int rot)
{
	auto t=std::make_shared<Picture>(p);
	orient(*t,rotCode[rot&3]);
	if(rot&1)std::swap(t->ptW,t->ptH);
	t->rot=rot&3;
	return t;
}

// Ends the PDF of a slot whose lock is held.
static void docStop(Slot& sl)
{
	sl.tile.reset();
	if(!sl.doc)return;
	std::shared_ptr<Doc> d=sl.doc;
	sl.doc.reset();
	std::lock_guard<std::mutex> lk(d->m);
	d->stop=true;
	if(d->pid)kill(d->pid,SIGKILL);
	d->cv.notify_all();
}

static void docRun(int s, std::shared_ptr<Doc> d)
{
	Slot& sl=slots[s];
	std::string err;
	bool ok=docOpen(*d,err);
	if(ok)
	{
		std::lock_guard<std::mutex> lk(d->m);
		if(d->want>=d->pages)d->want=d->pages-1;
		if(d->want<0)d->want=0;
	}
	else
	{
		std::lock_guard<std::mutex> lk(sl.m);
		if(sl.doc==d)
		{
			sl.state=-1;
			sl.err=err;
			sl.version++;
		}
	}
	while(ok)
	{
		int job=0;                 // 1 the page, 2 a sharper part, 3 a page ahead
		int page=0,rot=0,fw=0,fh=0,x=0,y=0,w=0,h=0;
		{
			std::unique_lock<std::mutex> lk(d->m);
			while(!d->stop)
			{
				page=d->want;
				rot=d->rot;
				if((page!=d->shownPage)||(rot!=d->shownRot))job=1;
				else if(d->tileAsk)
				{
					job=2;
					d->tileAsk=false;
					page=d->tPage;
					rot=d->tRot;
					fw=d->tFW;
					fh=d->tFH;
					x=d->tX;
					y=d->tY;
					w=d->tW;
					h=d->tH;
				}
				else
				{
					// the pages after and before
					for(int k : {page+1,page-1,page+2})
					{
						if((k<0)||(k>=d->pages))continue;
						bool kept=false;
						for(auto& c : d->cache)
							if(c.first==k)kept=true;
						if(!kept)
						{
							job=3;
							page=k;
							break;
						}
					}
				}
				if(job)break;
				d->working=false;
				d->cv.wait(lk);
			}
			if(d->stop)break;
			d->working=job!=3;
		}
		if(job==3)
		{
			std::string e;
			docPage(*d,page,e);
			continue;
		}
		if(job==1)
		{
			std::shared_ptr<Picture> p=docPage(*d,page,err);
			std::shared_ptr<Picture> t=p?docTurn(*p,rot):nullptr;
			std::lock_guard<std::mutex> lk(sl.m);
			if(sl.doc!=d)break;
			std::lock_guard<std::mutex> dl(d->m);
			if((d->want!=page)||(d->rot!=rot))continue;   // asked for another meanwhile
			if(t)
			{
				sl.pic=t;
				sl.state=2;
				sl.err.clear();
			}
			else if(sl.state!=2)
			{
				sl.state=-1;
				sl.err=err;
			}
			sl.tile.reset();
			sl.version++;
			d->shownPage=page;
			d->shownRot=rot;
			d->lastFW=0;
			continue;
		}
		// a sharper part: drawn as the page is before rot turns it
		int uw=fw,uh=fh,ux=x,uy=y,uw2=w,uh2=h;
		if(rot&1)
		{
			std::swap(uw,uh);
			std::swap(uw2,uh2);
		}
		if(rot==1){ux=y;uy=uh-x-w;}
		else if(rot==2){ux=uw-x-w;uy=uh-y-h;}
		else if(rot==3){ux=uw-y-h;uy=x;}
		Picture part;
		std::string e;
		if(!docDraw(*d,page,uw,uh,ux,uy,uw2,uh2,part,e))continue;
		orient(part,rotCode[rot&3]);
		auto t=std::make_shared<Picture>(std::move(part));
		std::lock_guard<std::mutex> lk(sl.m);
		if(sl.doc!=d)break;
		std::lock_guard<std::mutex> dl(d->m);
		if((d->shownPage!=page)||(d->shownRot!=rot))continue;
		sl.tile=t;
		sl.tileX=x;
		sl.tileY=y;
		sl.tileFW=fw;
		sl.tileFH=fh;
		sl.version++;
	}
	{
		std::lock_guard<std::mutex> lk(d->m);
		d->working=false;
	}
	if(d->pdoc)gUnref(d->pdoc);
	d->pdoc=nullptr;
	d->cache.clear();
}

// The part of the page a view shows, x0,y0 to x1,y1 in its picture's pixels at
// scale of them a screen pixel, in the pixels of the page drawn fw*fh big.
static void docSpan(const Picture& p, int fw, int fh, double x0, double y0, double x1, double y1,
	int& a0, int& b0, int& a1, int& b1)
{
	double kx=(double)fw/p.w;
	double ky=(double)fh/p.h;
	a0=std::max(0,(int)std::floor(std::max(0.0,x0)*kx));
	b0=std::max(0,(int)std::floor(std::max(0.0,y0)*ky));
	a1=std::min(fw,(int)std::ceil(std::min((double)p.w,x1)*kx));
	b1=std::min(fh,(int)std::ceil(std::min((double)p.h,y1)*ky));
}

// With the slot's lock held, for a view of PDF page p from x0,y0 to x1,y1 at scale:
// asks for that part drawn sharper when the page's picture is not sharp enough and
// the tile is not that part.
static void docAsk(Slot& sl, const Picture& p, double x0, double y0, double x1, double y1, double scale)
{
	std::shared_ptr<Doc> d=sl.doc;
	if(!d||(p.page<0)||!(scale>0)||(scale>=0.95))return;
	double k=std::min(PDF_MAXZOOM,1.0/scale);
	double mw=(std::min((double)p.w,x1)-std::max(0.0,x0))*0.25;
	double mh=(std::min((double)p.h,y1)-std::max(0.0,y0))*0.25;
	if((mw<=0)||(mh<=0))return;
	int fw=0,fh=0,a0=0,b0=0,a1=0,b1=0;
	for(int pass=0;pass<4;pass++)
	{
		fw=std::max(1,(int)std::lround(p.w*k));
		fh=std::max(1,(int)std::lround(p.h*k));
		docSpan(p,fw,fh,x0-mw,y0-mh,x1+mw,y1+mh,a0,b0,a1,b1);
		double area=(double)(a1-a0)*(b1-b0);
		if(area<=PDF_TILEPX)break;
		if(pass==0)
		{
			mw=0;
			mh=0;
		}
		else k*=std::sqrt(PDF_TILEPX/area)*0.99;
	}
	if((a1<=a0)||(b1<=b0))return;
	// what the view itself needs of it
	int v0,w0,v1,w1;
	docSpan(p,fw,fh,x0,y0,x1,y1,v0,w0,v1,w1);
	if(sl.tile&&(sl.tileFW==fw)&&(sl.tileFH==fh)&&(v0>=sl.tileX)&&(w0>=sl.tileY)&&
		(v1<=sl.tileX+sl.tile->w)&&(w1<=sl.tileY+sl.tile->h))return;
	std::lock_guard<std::mutex> lk(d->m);
	if((d->lastFW==fw)&&(d->lastFH==fh)&&(v0>=d->lastX)&&(w0>=d->lastY)&&
		(v1<=d->lastX+d->lastW)&&(w1<=d->lastY+d->lastH))return;
	if((d->shownPage!=p.page)||(d->shownRot!=p.rot))return;
	d->tileAsk=true;
	d->tPage=p.page;
	d->tRot=p.rot;
	d->tFW=d->lastFW=fw;
	d->tFH=d->lastFH=fh;
	d->tX=d->lastX=a0;
	d->tY=d->lastY=b0;
	d->tW=d->lastW=a1-a0;
	d->tH=d->lastH=b1-b0;
	d->working=true;
	d->cv.notify_all();
}

// With the slot's lock held: the tile, when it is sharper than page p and has all
// of the view from x0,y0 to x1,y1 (its pixels are p's times *kx,*ky, less *ox,*oy).
static std::shared_ptr<Picture> docTile(Slot& sl, const Picture& p, double x0, double y0, double x1, double y1,
	double& kx, double& ky, int& ox, int& oy)
{
	if(!sl.tile||(sl.tileFW<=p.w))return nullptr;
	int v0,w0,v1,w1;
	docSpan(p,sl.tileFW,sl.tileFH,x0,y0,x1,y1,v0,w0,v1,w1);
	if((v0<sl.tileX)||(w0<sl.tileY)||(v1>sl.tileX+sl.tile->w)||(w1>sl.tileY+sl.tile->h))return nullptr;
	kx=(double)sl.tileFW/p.w;
	ky=(double)sl.tileFH/p.h;
	ox=sl.tileX;
	oy=sl.tileY;
	return sl.tile;
}

// ---------------------------------------------------------------- the API

// 1 if the file looks like a picture (or video, or PDF) img_open can show.
int img_is(char* path)
{
	FILE* f=fopen(path,"rb");
	if(!f)return 0;
	uint8_t head[16];
	size_t n=fread(head,1,sizeof head,f);
	fclose(f);
	const char* fmt=sniff(head,n,path);
	if(!fmt&&sniffPdf(head,n,path))return (pdfEngine()!=PDF_NONE)?1:0;
	if(!fmt)return (sniffVideo(head,n,path)&&(videoEngine()!=ENG_NONE))?1:0;
#ifndef HAVE_WEBP
	if(!strcmp(fmt,"WebP"))return 0;
#endif
	if(!strcmp(fmt,"SVG")&&!svgLoad())return 0;
	return 1;
}

// 1 if the name ends in the extension of a picture, video or PDF img_open can show,
// any case; the file itself is not read.
int img_ext(char* name)
{
	static const char* pics[]={".png",".jpg",".jpeg",".jpe",".jfif",".gif",".bmp",
		".psd",".hdr",".pic",".pnm",".pgm",".ppm",".tga",nullptr};
	static const char* vids[]={".mp4",".m4v",".mov",".3gp",".mkv",".webm",".avi",".flv",
		".wmv",".asf",".mpg",".mpeg",".ts",".m2ts",".mts",".ogv",nullptr};
	for(int k=0;pics[k];k++)
		if(hasExt(name,pics[k]))return 1;
#ifdef HAVE_WEBP
	if(hasExt(name,".webp"))return 1;
#endif
	if(hasExt(name,".svg")||hasExt(name,".svgz"))return svgLoad()?1:0;
	if(hasExt(name,".pdf"))return (pdfEngine()!=PDF_NONE)?1:0;
	for(int k=0;vids[k];k++)
		if(hasExt(name,vids[k]))return (videoEngine()!=ENG_NONE)?1:0;
	return 0;
}

// As img_is, for the first bytes of a file read some other way (from an archive);
// name gives the extension TGA is known by.
int img_sniff(char* head, int n, char* name)
{
	const char* fmt=sniff((const uint8_t*)head,n<0?0:(size_t)n,name);
	if(!fmt&&sniffPdf((const uint8_t*)head,n<0?0:(size_t)n,name))return (pdfEngine()!=PDF_NONE)?1:0;
	if(!fmt)return (sniffVideo((const uint8_t*)head,n<0?0:(size_t)n,name)&&(videoEngine()!=ENG_NONE))?1:0;
#ifndef HAVE_WEBP
	if(!strcmp(fmt,"WebP"))return 0;
#endif
	if(!strcmp(fmt,"SVG")&&!svgLoad())return 0;
	return 1;
}

// Starts decoding a file into slot s; img_state tells when it is done.
int img_open(int s, char* path)
{
	if(!validSlot(s))return 0;
	Slot& sl=slots[s];
	// a video plays through ffmpeg instead
	uint8_t head[64];
	size_t hn=0;
	FILE* f=fopen(path,"rb");
	if(f)
	{
		hn=fread(head,1,sizeof head,f);
		fclose(f);
	}
	bool video=!sniff(head,hn,path)&&sniffVideo(head,hn,path)&&(videoEngine()!=ENG_NONE);
	bool pdf=!sniff(head,hn,path)&&sniffPdf(head,hn,path)&&(pdfEngine()!=PDF_NONE);
	std::lock_guard<std::mutex> lk(sl.m);
	videoStop(sl);
	docStop(sl);
	sl.state=1;
	sl.pic.reset();
	sl.version++;
	if(pdf)
	{
		// a PDF is drawn a page at a time by a thread of its own
		sl.want.clear();
		sl.wantGen++;
		if(!sl.busy)sl.doneGen=sl.wantGen;
		auto d=std::make_shared<Doc>();
		d->path=path;
		d->engine=pdfEngine();
		sl.doc=d;
		std::thread(docRun,s,d).detach();
		return 1;
	}
	if(video)
	{
		sl.want.clear();
		sl.wantGen++;
		if(!sl.busy)sl.doneGen=sl.wantGen;
		auto v=std::make_shared<Video>();
		v->path=path;
		v->maxW=sl.vMaxW;
		v->maxH=sl.vMaxH;
		v->fps=sl.vFps;
		v->loop=sl.vLoop;
		sl.vid=v;
		std::thread(videoRun,s,v).detach();
		return 1;
	}
	sl.want=path;
	sl.wantGen++;
	if(!sl.busy)
	{
		sl.busy=true;
		std::thread(worker,s).detach();
	}
	return 1;
}

// Forgets slot s's picture.
void img_free(int s)
{
	if(!validSlot(s))return;
	Slot& sl=slots[s];
	std::lock_guard<std::mutex> lk(sl.m);
	videoStop(sl);
	docStop(sl);
	sl.want.clear();
	sl.wantGen++;
	sl.state=0;
	sl.pic.reset();
	sl.cache.clear();
	sl.cache.shrink_to_fit();
	sl.pcache.clear();
	sl.pcache.shrink_to_fit();
	sl.version++;
	if(!sl.busy)sl.doneGen=sl.wantGen;
}

// 0 nothing, 1 decoding, 2 ready, -1 failed (img_error says why).
int img_state(int s)
{
	if(!validSlot(s))return 0;
	std::lock_guard<std::mutex> lk(slots[s].m);
	return slots[s].state;
}

void img_error(int s, char* buf, int max)
{
	if(!validSlot(s))return;
	std::lock_guard<std::mutex> lk(slots[s].m);
	copyOut(slots[s].err,buf,max);
}

void img_format(int s, char* buf, int max)
{
	if(!validSlot(s))return;
	std::lock_guard<std::mutex> lk(slots[s].m);
	copyOut(slots[s].pic?slots[s].pic->format:std::string(),buf,max);
}

// k: 0 width, 1 height, 2 frames, 3 1 if any pixel is not opaque. For a video
// (the frames as ffmpeg sends them, scaled down): 4 1 for a video, 5 the time of
// the frame shown in ms, 6 the length in ms (0 unknown), 7 1 when paused, 8 counts
// the frames shown, 9 and 10 the video's own width and height, 11 1 at the end.
// For a PDF: 8 counts the changes to what is shown, 12 the pages, 13 the page shown
// (from 0), 14 and 15 its width and height in mm, as shown, and 16 1 while a page
// or a part of one asked for is being drawn.
int img_info(int s, int k)
{
	if(!validSlot(s))return 0;
	std::shared_ptr<Picture> p;
	{
		std::lock_guard<std::mutex> lk(slots[s].m);
		p=slots[s].pic;
		std::shared_ptr<Doc> d=slots[s].doc;
		if(d&&((k==8)||(k>=12)))
		{
			if(k==8)return slots[s].version;
			if(k==16)
			{
				std::lock_guard<std::mutex> dl(d->m);
				return (d->working||(slots[s].state==1))?1:0;
			}
			if(!p)return 0;
			if(k==12)return p->pages;
			if(k==13)return p->page;
			if(k==14)return (int)std::lround(p->ptW*25.4/72.0);
			if(k==15)return (int)std::lround(p->ptH*25.4/72.0);
			return 0;
		}
		if(k>=4)
		{
			std::shared_ptr<Video> v=slots[s].vid;
			if(!v)return 0;
			std::lock_guard<std::mutex> vl(v->m);
			if(k==4)return 1;
			if(k==5)return (int)v->pos;
			if(k==6)return (int)v->dur;
			if(k==7)return v->paused?1:0;
			if(k==8)return v->shown;
			if(k==9)return v->srcW;
			if(k==10)return v->srcH;
			if(k==11)return v->atEnd?1:0;
			return 0;
		}
	}
	if(!p)return 0;
	if(k==0)return p->w;
	if(k==1)return p->h;
	if(k==2)return (int)p->frames.size();
	if(k==3)
	{
		for(const Frame& f : p->frames)
			for(size_t i=3;i<f.rgba.size();i+=4)
				if(f.rgba[i]!=255)return 1;
		return 0;
	}
	return 0;
}

// How long frame f stays, in ms.
int img_delay(int s, int f)
{
	if(!validSlot(s))return 100;
	std::shared_ptr<Picture> p;
	{
		std::lock_guard<std::mutex> lk(slots[s].m);
		p=slots[s].pic;
	}
	if(!p||(f<0)||(f>=(int)p->frames.size()))return 100;
	int d=p->frames[f].delay;
	if(d<20)d=100;    // as browsers do with 0 and 10 ms GIF frames
	return d;
}

// Turns the picture a quarter clockwise.
void img_rotate(int s)
{
	if(!validSlot(s))return;
	Slot& sl=slots[s];
	std::lock_guard<std::mutex> lk(sl.m);
	if(!sl.pic)return;
	if(sl.doc&&(sl.pic->page>=0))
	{
		// a PDF: the pages turn from now on too
		std::shared_ptr<Doc> d=sl.doc;
		std::lock_guard<std::mutex> dl(d->m);
		int rot=(sl.pic->rot+1)&3;
		sl.pic=docTurn(*sl.pic,1);
		sl.pic->rot=rot;
		sl.tile.reset();
		d->rot=rot;
		d->shownRot=rot;
		d->lastFW=0;
		d->cv.notify_all();
		sl.version++;
		return;
	}
	auto p=std::make_shared<Picture>(*sl.pic);
	orient(*p,6);
	sl.pic=p;
	sl.version++;
}

// Shows page (from 0) of the PDF in slot s, once it is drawn; the one shown before
// stays meanwhile. Returns the page, as far as there are pages, or -1 for no PDF.
int img_page(int s, int page)
{
	if(!validSlot(s))return -1;
	Slot& sl=slots[s];
	std::lock_guard<std::mutex> lk(sl.m);
	std::shared_ptr<Doc> d=sl.doc;
	if(!d)return -1;
	std::lock_guard<std::mutex> dl(d->m);
	if(d->pages>0)
	{
		if(page>=d->pages)page=d->pages-1;
	}
	if(page<0)page=0;
	d->want=page;
	if(page!=d->shownPage)d->working=true;
	d->cv.notify_all();
	return page;
}

// How the next video opened in slot s plays: frames no bigger than maxW*maxH, at its
// own frame rate but no more than fps a second (0: no cap but 60), and again from
// the start at the end (loop 1) or not.
void img_video_opts(int s, int maxW, int maxH, int fps, int loop)
{
	if(!validSlot(s))return;
	Slot& sl=slots[s];
	std::lock_guard<std::mutex> lk(sl.m);
	sl.vMaxW=std::max(16,maxW);
	sl.vMaxH=std::max(16,maxH);
	sl.vFps=std::min(60,std::max(0,fps));
	sl.vLoop=loop!=0;
}

// Controls the video of slot s: op 0 pauses (arg 1) or plays (0), 1 toggles that,
// 2 goes to arg ms, 3 goes arg ms on (back when negative), 4 pauses and goes arg
// frames on (as played, at its rate; back when negative).
void img_video_ctl(int s, int op, int arg)
{
	if(!validSlot(s))return;
	Slot& sl=slots[s];
	std::lock_guard<std::mutex> lk(sl.m);
	std::shared_ptr<Video> v=sl.vid;
	if(!v)return;
	std::lock_guard<std::mutex> vl(v->m);
	if(op==0)v->paused=arg!=0;
	else if(op==1)v->paused=!v->paused;
	else if((op==4)&&(arg>0))
	{
		// the frames come on from the decoder as they are
		v->paused=true;
		if(!v->atEnd&&(v->seek<0))v->stepFwd+=arg;
	}
	else if(op==4)
	{
		// back: from the frame before, decoded anew; paused there
		v->paused=true;
		v->stepFwd=0;
		long long t=(v->seek>=0?v->seek:v->pos)+(long long)(arg*1000/v->rate);
		if(t<0)t=0;
		v->seek=t;
		v->pos=t;
	}
	else if((op==2)||(op==3))
	{
		long long t=arg;
		if(op==3)t=(v->seek>=0?v->seek:v->pos)+arg;
		if((v->dur>0)&&(t>v->dur-500))t=v->dur-500;
		if(t<0)t=0;
		v->seek=t;
		v->pos=t;
		v->stepFwd=0;
	}
	v->cv.notify_all();
}

// 0: shrinking averages the source pixels a screen pixel covers; 1: a Lanczos
// filter (a = 3) where the picture is shown smaller on both axes. Enlarging
// repeats the pixels either way.
static int filterMode=0;

void img_filter(int mode)
{
	filterMode=mode;
}

static double lanczos3(double x)
{
	if(x<0)x=-x;
	if(x<1e-9)return 1.0;
	if(x>=3.0)return 0.0;
	double px=3.14159265358979323846*x;
	return 3.0*std::sin(px)*std::sin(px/3.0)/(px*px);
}

// The taps of one screen pixel along an axis: source pixels first..first+n-1 with
// these weights, which add up to 1; first<0 when its middle is off the picture.
struct Taps
{
	int first=-1;
	std::vector<float> w;
};

static void lanczosTaps(double o, double s, int n, int size, std::vector<Taps>& out)
{
	out.assign(n,Taps());
	double r=3.0*s;
	for(int k=0;k<n;k++)
	{
		double c=o+(k+0.5)*s;        // the middle, in source pixels
		if((c<0)||(c>=size))continue;
		int a=(int)std::floor(c-r);
		int b=(int)std::ceil(c+r);
		if(a<0)a=0;
		if(b>size)b=size;
		Taps& t=out[k];
		t.first=a;
		t.w.resize(b-a);
		double sum=0;
		for(int i=a;i<b;i++)
		{
			double w=lanczos3((i+0.5-c)/s);
			t.w[i-a]=(float)w;
			sum+=w;
		}
		if(sum!=0)
			for(float& w:t.w)
				w=(float)(w/sum);
	}
}

static inline double clamp255(double v)
{
	if(v<0)return 0;
	if(v>255)return 255;
	return v;
}

// render's work with the Lanczos filter: each source row is filtered across once,
// into a ring of rows as many as a screen pixel's taps down, and the rows are
// filtered down from there. Colours are weighted by their opacity.
static void renderLanczos(const Picture& p, int frame, double ox, double oy, double sx, double sy,
	int pw, int ph, uint32_t bg, std::vector<uint32_t>& out, int cox, int coy, int csh)
{
	const uint8_t* src=p.frames[frame].rgba.data();
	std::vector<Taps> tx;
	std::vector<Taps> ty;
	lanczosTaps(ox,sx,pw,p.w,tx);
	lanczosTaps(oy,sy,ph,p.h,ty);
	int ring=(int)std::ceil(6.0*sy)+3;
	std::vector<float> rows((size_t)ring*pw*4);
	std::vector<int> rowOf(ring,-1);    // the source row each ring row holds
	for(int py=0;py<ph;py++)
	{
		const Taps& v=ty[py];
		if(v.first<0)continue;
		int nv=(int)v.w.size();
		for(int j=v.first;j<v.first+nv;j++)
		{
			int slot=j%ring;
			if(rowOf[slot]==j)continue;
			rowOf[slot]=j;
			float* dst=&rows[(size_t)slot*pw*4];
			const uint8_t* line=src+(size_t)j*p.w*4;
			for(int px=0;px<pw;px++)
			{
				const Taps& h=tx[px];
				float r=0,g=0,b=0,a=0;
				if(h.first>=0)
				{
					const uint8_t* q=line+(size_t)h.first*4;
					for(float w:h.w)
					{
						float aw=w*q[3];
						r+=aw*q[0];
						g+=aw*q[1];
						b+=aw*q[2];
						a+=aw;
						q+=4;
					}
				}
				dst[px*4]=r;
				dst[px*4+1]=g;
				dst[px*4+2]=b;
				dst[px*4+3]=a;
			}
		}
		for(int px=0;px<pw;px++)
		{
			if(tx[px].first<0)continue;
			double r=0,g=0,b=0,a=0;
			for(int k=0;k<nv;k++)
			{
				const float* q=&rows[((size_t)((v.first+k)%ring)*pw+px)*4];
				double w=v.w[k];
				r+=w*q[0];
				g+=w*q[1];
				b+=w*q[2];
				a+=w*q[3];
			}
			uint32_t under=((((px+cox)>>csh)+((py+coy)>>csh))&1)?0x9A9A9A:0x666666;
			double cover=a/255.0;
			if(cover<0)cover=0;
			if(cover>1)cover=1;
			double cr=0,cg=0,cb=0;
			if(a>1e-6)
			{
				cr=clamp255(r/a);
				cg=clamp255(g/a);
				cb=clamp255(b/a);
			}
			auto ch=[&](uint32_t c,int sh){return (double)((c>>sh)&255);};
			int R=(int)(cr*cover+ch(under,16)*(1-cover)+0.5);
			int G=(int)(cg*cover+ch(under,8)*(1-cover)+0.5);
			int B=(int)(cb*cover+ch(under,0)*(1-cover)+0.5);
			out[(size_t)py*pw+px]=(R<<16)|(G<<8)|B;
		}
	}
}

static inline int to15(uint32_t c)
{
	return (((c>>19)&31)<<10)|(((c>>11)&31)<<5)|((c>>3)&31);
}

// Works out the screen pixels: pw*ph, where screen pixel px,py covers the source
// from cx+(px-pw/2)*sx on, sx wide and sy high. Shrinking averages every source
// pixel a screen pixel covers; enlarging repeats them. Clear pixels show a
// checkerboard, and around the picture is bg.
static void render(const Picture& p, int frame, double cx, double cy, double sx, double sy,
	int pw, int ph, uint32_t bg, std::vector<uint32_t>& out, int cox=0, int coy=0, int csh=2)
{
	out.assign((size_t)pw*ph,bg);
	const uint8_t* src=p.frames[frame].rgba.data();
	double ox=cx-pw*0.5*sx;
	double oy=cy-ph*0.5*sy;
	if((filterMode==1)&&(sx>1.0)&&(sy>1.0))
	{
		renderLanczos(p,frame,ox,oy,sx,sy,pw,ph,bg,out,cox,coy,csh);
		return;
	}
	// the source columns of each screen column
	std::vector<int> x0(pw);
	std::vector<int> x1(pw);
	for(int px=0;px<pw;px++)
	{
		double a=ox+px*sx;
		double b=a+sx;
		int i0=(int)std::floor(a+0.5);
		int i1=(int)std::floor(b+0.5);
		if(i1<=i0)
		{
			i0=(int)std::floor(a+sx*0.5);
			i1=i0+1;
		}
		x0[px]=i0;
		x1[px]=i1;
	}
	for(int py=0;py<ph;py++)
	{
		double a=oy+py*sy;
		double b=a+sy;
		int j0=(int)std::floor(a+0.5);
		int j1=(int)std::floor(b+0.5);
		if(j1<=j0)
		{
			j0=(int)std::floor(a+sy*0.5);
			j1=j0+1;
		}
		int cj0=std::max(j0,0);
		int cj1=std::min(j1,p.h);
		if(cj1<=cj0)continue;
		for(int px=0;px<pw;px++)
		{
			int i0=x0[px];
			int i1=x1[px];
			int ci0=std::max(i0,0);
			int ci1=std::min(i1,p.w);
			if(ci1<=ci0)continue;
			uint64_t r=0;
			uint64_t g=0;
			uint64_t bl=0;
			uint64_t al=0;
			for(int j=cj0;j<cj1;j++)
			{
				const uint8_t* row=src+((size_t)j*p.w+ci0)*4;
				for(int i=ci0;i<ci1;i++)
				{
					unsigned aa=row[3];
					r+=row[0]*aa;
					g+=row[1]*aa;
					bl+=row[2]*aa;
					al+=aa;
					row+=4;
				}
			}
			uint64_t inside=(uint64_t)(ci1-ci0)*(cj1-cj0);
			uint64_t all=(uint64_t)(i1-i0)*(j1-j0);
			// what shows through: the checkerboard, as much as the pixels let through
			uint32_t under=((((px+cox)>>csh)+((py+coy)>>csh))&1)?0x9A9A9A:0x666666;
			double cover=(double)al/(255.0*inside);          // opacity of the picture part
			double frac=(double)inside/(double)all;          // how much of it is picture
			double cr=0;
			double cg=0;
			double cb=0;
			if(al>0)
			{
				cr=(double)r/al;
				cg=(double)g/al;
				cb=(double)bl/al;
			}
			auto ch=[&](uint32_t c,int sh){return (double)((c>>sh)&255);};
			double fr=cr*cover+ch(under,16)*(1-cover);
			double fg=cg*cover+ch(under,8)*(1-cover);
			double fb=cb*cover+ch(under,0)*(1-cover);
			fr=fr*frac+ch(bg,16)*(1-frac);
			fg=fg*frac+ch(bg,8)*(1-frac);
			fb=fb*frac+ch(bg,0)*(1-frac);
			int R=(int)(fr+0.5);
			int G=(int)(fg+0.5);
			int B=(int)(fb+0.5);
			out[(size_t)py*pw+px]=(R<<16)|(G<<8)|B;
		}
	}
}

// Draws frame f of slot s into cells x0,y0 .. x0+cw-1,y0+ch-1 of the screen arrays
// (stride cells a row), inside the clip rectangle. cx,cy is the source point at the
// middle and scale the source pixels per screen pixel down, a cell being two screen
// pixels one above the other; aspect is a screen pixel's width over its height.
// uphalf is the upper half block character. Returns 0 when there is no picture.
int img_draw(int s, int f, double cx, double cy, double scale, double aspect, int x0, int y0, int cw, int ch,
	int* cells, int* attrs, int stride, int clx0, int cly0, int clx1, int cly1, int uphalf, int bg)
{
	if(!validSlot(s)||(cw<=0)||(ch<=0)||!(scale>0))return 0;
	Slot& sl=slots[s];
	std::shared_ptr<Picture> p;
	int version;
	int pw=cw;
	int ph=ch*2;
	if(!(aspect>0))aspect=1;
	// a PDF page: drawn sharper where the view zooms in
	std::shared_ptr<Picture> tile;
	double kx=1,ky=1;
	int tox=0,toy=0;
	{
		std::lock_guard<std::mutex> lk(sl.m);
		p=sl.pic;
		version=sl.version;
		if(p&&sl.doc)
		{
			double x0=cx-pw*0.5*scale*aspect;
			double y0=cy-ph*0.5*scale;
			double x1=cx+pw*0.5*scale*aspect;
			double y1=cy+ph*0.5*scale;
			docAsk(sl,*p,x0,y0,x1,y1,std::min(scale,scale*aspect));
			tile=docTile(sl,*p,x0,y0,x1,y1,kx,ky,tox,toy);
		}
	}
	if(!p||p->frames.empty())return 0;
	if((f<0)||(f>=(int)p->frames.size()))f=0;
	bool same=(sl.cacheKeyI[0]==version)&&(sl.cacheKeyI[1]==f)&&(sl.cacheKeyI[2]==pw)&&
		(sl.cacheKeyI[3]==ph)&&(sl.cacheKeyI[4]==bg)&&(sl.cacheKeyI[5]==filterMode)&&(sl.cacheKeyF[0]==cx)&&
		(sl.cacheKeyF[1]==cy)&&(sl.cacheKeyF[2]==scale)&&(sl.cacheKeyF[3]==aspect)&&
		(sl.cache.size()==(size_t)pw*ph);
	if(!same)
	{
		if(tile)render(*tile,0,cx*kx-tox,cy*ky-toy,scale*aspect*kx,scale*ky,pw,ph,(uint32_t)bg,sl.cache);
		else render(*p,f,cx,cy,scale*aspect,scale,pw,ph,(uint32_t)bg,sl.cache);
		sl.cacheKeyF[3]=aspect;
		sl.cacheKeyI[0]=version;
		sl.cacheKeyI[1]=f;
		sl.cacheKeyI[2]=pw;
		sl.cacheKeyI[3]=ph;
		sl.cacheKeyI[4]=bg;
		sl.cacheKeyI[5]=filterMode;
		sl.cacheKeyF[0]=cx;
		sl.cacheKeyF[1]=cy;
		sl.cacheKeyF[2]=scale;
	}
	const std::vector<uint32_t>& pix=sl.cache;
	for(int r=0;r<ch;r++)
	{
		int y=y0+r;
		if((y<cly0)||(y>=cly1))continue;
		for(int c=0;c<cw;c++)
		{
			int x=x0+c;
			if((x<clx0)||(x>=clx1))continue;
			int t=to15(pix[(size_t)(2*r)*pw+c]);
			int b=to15(pix[(size_t)(2*r+1)*pw+c]);
			int i=y*stride+x;
			if(t==b)
			{
				cells[i]=' ';
				attrs[i]=TV_RGB|(b<<15)|b;
			}
			else
			{
				cells[i]=uphalf;
				attrs[i]=TV_RGB|(t<<15)|b;
			}
		}
	}
	return 1;
}

// Real pixels for a graphic window: the view is fullW*fullH pixels with source point
// cx,cy in the middle and scale source pixels per pixel; out gets the w*h of them
// at ox,oy, as 0xFFRRGGBB.
int img_pixels(int s, int f, double cx, double cy, double scale, int fullW, int fullH,
	int ox, int oy, int w, int h, int bg, int* out)
{
	if(!validSlot(s)||(w<=0)||(h<=0)||!(scale>0))return 0;
	Slot& sl=slots[s];
	std::shared_ptr<Picture> p;
	int version;
	std::shared_ptr<Picture> tile;
	double kx=1,ky=1;
	int tox=0,toy=0;
	{
		std::lock_guard<std::mutex> lk(sl.m);
		p=sl.pic;
		version=sl.version;
		if(p&&sl.doc)
		{
			// a PDF page: the whole view asks, this part may draw from the tile
			double vx=cx-fullW*0.5*scale;
			double vy=cy-fullH*0.5*scale;
			docAsk(sl,*p,vx,vy,vx+fullW*scale,vy+fullH*scale,scale);
			tile=docTile(sl,*p,vx+ox*scale,vy+oy*scale,vx+(ox+w)*scale,vy+(oy+h)*scale,kx,ky,tox,toy);
		}
	}
	if(!p||p->frames.empty())return 0;
	if((f<0)||(f>=(int)p->frames.size()))f=0;
	double key[13]={(double)version,(double)f,cx,cy,scale,(double)fullW,(double)fullH,
		(double)ox,(double)oy,(double)w,(double)h,(double)bg,(double)filterMode};
	bool same=(sl.pcache.size()==(size_t)w*h);
	for(int k=0;(k<13)&&same;k++)
		if(sl.pcacheKey[k]!=key[k])same=false;
	if(!same)
	{
		// the middle of the part asked for, in the source
		double x0=cx-fullW*0.5*scale+ox*scale;
		double y0=cy-fullH*0.5*scale+oy*scale;
		double mx=x0+w*0.5*scale;
		double my=y0+h*0.5*scale;
		if(tile)render(*tile,0,mx*kx-tox,my*ky-toy,scale*kx,scale*ky,w,h,(uint32_t)bg,sl.pcache,ox,oy,3);
		else render(*p,f,mx,my,scale,scale,w,h,(uint32_t)bg,sl.pcache,ox,oy,3);
		for(int k=0;k<13;k++)
			sl.pcacheKey[k]=key[k];
	}
	const uint32_t* src=sl.pcache.data();
	for(size_t i=0;i<(size_t)w*h;i++)
		out[i]=(int)(0xFF000000u|src[i]);
	return 1;
}

extern "C" int img_pixels_wrapper(ScincVM* s, void*){ScincBoundCall(s,img_pixels);return 0;}
extern "C" int img_is_wrapper(ScincVM* s, void*){ScincBoundCall(s,img_is);return 0;}
extern "C" int img_sniff_wrapper(ScincVM* s, void*){ScincBoundCall(s,img_sniff);return 0;}
extern "C" int img_ext_wrapper(ScincVM* s, void*){ScincBoundCall(s,img_ext);return 0;}
extern "C" int img_open_wrapper(ScincVM* s, void*){ScincBoundCall(s,img_open);return 0;}
extern "C" int img_free_wrapper(ScincVM* s, void*){ScincBoundCall(s,img_free);return 0;}
extern "C" int img_state_wrapper(ScincVM* s, void*){ScincBoundCall(s,img_state);return 0;}
extern "C" int img_error_wrapper(ScincVM* s, void*){ScincBoundCall(s,img_error);return 0;}
extern "C" int img_format_wrapper(ScincVM* s, void*){ScincBoundCall(s,img_format);return 0;}
extern "C" int img_info_wrapper(ScincVM* s, void*){ScincBoundCall(s,img_info);return 0;}
extern "C" int img_delay_wrapper(ScincVM* s, void*){ScincBoundCall(s,img_delay);return 0;}
extern "C" int img_rotate_wrapper(ScincVM* s, void*){ScincBoundCall(s,img_rotate);return 0;}
extern "C" int img_page_wrapper(ScincVM* s, void*){ScincBoundCall(s,img_page);return 0;}
extern "C" int img_video_opts_wrapper(ScincVM* s, void*){ScincBoundCall(s,img_video_opts);return 0;}
extern "C" int img_video_ctl_wrapper(ScincVM* s, void*){ScincBoundCall(s,img_video_ctl);return 0;}
extern "C" int img_draw_wrapper(ScincVM* s, void*){ScincBoundCall(s,img_draw);return 0;}
extern "C" int img_filter_wrapper(ScincVM* s, void*){ScincBoundCall(s,img_filter);return 0;}
