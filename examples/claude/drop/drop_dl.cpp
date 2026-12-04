// drop_dl.cpp - native side of drop.h for X11: drag and drop (XDND, by proxy)
// and clipboard reading for a Scinc program's window. Build: ./build_so.sh
//
// The Scinc runtime owns the window and ignores drag-and-drop messages, and
// a client receives a ClientMessage only on its own windows. XDND has a way
// around this: a target may name a proxy window (XdndProxy), and sources
// then send their messages there. So this library opens its own display
// connection, creates a hidden window, finds the program's top-level windows
// (the X Resource extension says which process owns each window) and sets
// XdndAware and XdndProxy on them. Everything then runs on the library's
// connection, polled by DropPoll: no thread.
//
// libXRes is loaded at run time (its development header is often missing);
// without it, a single top-level window of the program cannot be told from
// others, and drops are off.

#include "../../../include/ScincVM.h"
#include "../../../include/ScincBinder.h"

#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <dlfcn.h>
#include <unistd.h>
#include <sys/stat.h>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <deque>
#include <string>
#include <vector>

#if defined(_WIN32)
#define EXPORT __declspec(dllexport)
#else
#define EXPORT __attribute__((visibility("default")))
#endif

enum { DROP_NONE = 0, DROP_FILE = 1, DROP_URL = 2, DROP_TEXT = 3, DROP_DATA = 4 };

struct Item { int kind; std::string text; };

static Display* dpy = nullptr;
static Window proxy = 0;       // our hidden window: receives XDND and selections
static bool marked = false;    // a window of the program is a drop target
static std::vector<Window> mapped;   // newly mapped top-level windows to look at
static std::deque<Item> items;
static std::string lastData;   // DROP_DATA is never produced natively

static Atom A_XdndAware, A_XdndProxy, A_XdndEnter, A_XdndPosition, A_XdndStatus,
	A_XdndLeave, A_XdndDrop, A_XdndFinished, A_XdndSelection, A_XdndActionCopy,
	A_XdndTypeList, A_UriList, A_Utf8, A_TextPlainUtf8, A_TextPlain, A_Clipboard,
	A_Targets, A_Incr, A_DropProp, A_ClipProp;

static bool haveXRes = false;  // libXRes loaded: the window can be looked for
static time_t lastLook = 0;     // when it was last looked for

// the drag in progress
static Window dragSource = 0;
static int dragVersion = 0;
// the window the source sent its messages to, which every reply names:
// GTK and Firefox name the program's window, Chromium the proxy, and
// Chromium ignores replies from any other window
static Window dragTo = 0;
static Atom dragType = None;    // the type we will ask for, None = refuse

// ---------------------------------------------------------------- XRes

struct XResClientIdSpec { XID client; unsigned int mask; };
struct XResClientIdValue { XResClientIdSpec spec; long length; void* value; };
typedef Status (*QueryIdsFn)(Display*, long, XResClientIdSpec*, long*, XResClientIdValue**);
typedef pid_t (*GetPidFn)(XResClientIdValue*);
typedef void (*DestroyFn)(long, XResClientIdValue*);
static QueryIdsFn xresQuery = nullptr;
static GetPidFn xresPid = nullptr;
static DestroyFn xresDestroy = nullptr;

static bool LoadXRes()
{
	void* h = dlopen("libXRes.so.1", RTLD_NOW);
	if (!h) h = dlopen("libXRes.so", RTLD_NOW);
	if (!h) return false;
	xresQuery = (QueryIdsFn)dlsym(h, "XResQueryClientIds");
	xresPid = (GetPidFn)dlsym(h, "XResGetClientPid");
	xresDestroy = (DestroyFn)dlsym(h, "XResClientIdsDestroy");
	return xresQuery && xresPid && xresDestroy;
}

// the process owning window w, -1 if unknown
static pid_t WindowPid(Window w)
{
	XResClientIdSpec spec = { w, 2 /* XRES_CLIENT_ID_PID_MASK */ };
	long n = 0;
	XResClientIdValue* ids = nullptr;
	if (xresQuery(dpy, 1, &spec, &n, &ids) != Success) return -1;   // returns Success (0), not True
	pid_t pid = -1;
	for (long i = 0; i < n; i++) {
		pid_t p = xresPid(&ids[i]);
		if (p > 0) pid = p;
	}
	xresDestroy(n, ids);
	return pid;
}

static void MarkWindow(Window w);

// Makes every window of this process at or below w a drop target (w is a
// top-level window: the program's own, or a window manager's frame around
// it). Returns how many it found.
static int MarkOwn(Window w, pid_t me, int depth)
{
	if (w == proxy) return 0;   // ours too, but not the program's
	if (WindowPid(w) == me) {
		XWindowAttributes a;
		if (XGetWindowAttributes(dpy, w, &a) && a.c_class == InputOutput) {
			MarkWindow(w);
			return 1;
		}
	}
	if (depth > 3) return 0;
	Window root, parent, *kids = nullptr;
	unsigned int n = 0;
	if (!XQueryTree(dpy, w, &root, &parent, &kids, &n)) return 0;
	int found = 0;
	for (unsigned int i = 0; i < n; i++) found += MarkOwn(kids[i], me, depth + 1);
	if (kids) XFree(kids);
	return found;
}

// A window can vanish between the calls that look at it, and Xlib's
// default answer to the error is to end the program. The handler is
// shared with the runtime's own connection, so it is swapped only while
// this library's requests are answered.
static int IgnoreXError(Display*, XErrorEvent*) { return 0; }

static int MarkOwnSafely(Window w)
{
	XSync(dpy, False);
	int (*old)(Display*, XErrorEvent*) = XSetErrorHandler(IgnoreXError);
	int found = MarkOwn(w, getpid(), 0);
	XSync(dpy, False);
	XSetErrorHandler(old);
	return found;
}

// ---------------------------------------------------------------- text to items

static std::string Trim(const std::string& s)
{
	size_t a = 0, b = s.size();
	while (a < b && (unsigned char)s[a] <= ' ') a++;
	while (b > a && (unsigned char)s[b - 1] <= ' ') b--;
	return s.substr(a, b - a);
}

static int Hex(int c)
{
	if (c >= '0' && c <= '9') return c - '0';
	if (c >= 'a' && c <= 'f') return c - 'a' + 10;
	if (c >= 'A' && c <= 'F') return c - 'A' + 10;
	return -1;
}

static std::string UrlDecode(const std::string& s)
{
	std::string o;
	for (size_t i = 0; i < s.size(); i++) {
		if (s[i] == '%' && i + 2 < s.size() && Hex(s[i + 1]) >= 0 && Hex(s[i + 2]) >= 0) {
			o += (char)(Hex(s[i + 1]) * 16 + Hex(s[i + 2]));
			i += 2;
		} else o += s[i];
	}
	return o;
}

static bool StartsWith(const std::string& s, const char* p)
{
	return strncasecmp(s.c_str(), p, strlen(p)) == 0;
}

static bool IsFile(const std::string& p)
{
	struct stat st;
	return stat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

// One dropped or pasted string: a file:// URI or a path becomes DROP_FILE,
// an http(s) or ftp URL DROP_URL, anything else DROP_TEXT. A uri-list gives
// its first entry ('#' lines are comments).
static void AddText(const std::string& raw, bool uriList)
{
	std::string s = raw;
	if (uriList) {
		size_t p = 0;
		std::string first;
		while (p < s.size()) {
			size_t e = s.find('\n', p);
			if (e == std::string::npos) e = s.size();
			std::string line = Trim(s.substr(p, e - p));
			if (!line.empty() && line[0] != '#') { first = line; break; }
			p = e + 1;
		}
		s = first;
	}
	std::string t = Trim(s);
	if (t.empty()) return;
	bool oneLine = t.find('\n') == std::string::npos;
	if (oneLine && StartsWith(t, "file://")) {
		std::string path = t.substr(7);
		if (!path.empty() && path[0] != '/') {   // file://host/path
			size_t sl = path.find('/');
			path = sl == std::string::npos ? "" : path.substr(sl);
		}
		items.push_back({DROP_FILE, UrlDecode(path)});
		return;
	}
	if (oneLine && (StartsWith(t, "http://") || StartsWith(t, "https://") || StartsWith(t, "ftp://"))) {
		items.push_back({DROP_URL, t});
		return;
	}
	if (oneLine && IsFile(t)) {
		items.push_back({DROP_FILE, t});
		return;
	}
	items.push_back({DROP_TEXT, s});
}

// ---------------------------------------------------------------- selections

// Reads property prop of our window as bytes (deleting it).
static bool ReadProp(Atom prop, std::string& out, Atom* typeOut)
{
	out.clear();
	long offset = 0;
	for (;;) {
		Atom type;
		int format;
		unsigned long n, after;
		unsigned char* data = nullptr;
		if (XGetWindowProperty(dpy, proxy, prop, offset, 1 << 16, False, AnyPropertyType,
				&type, &format, &n, &after, &data) != Success) return false;
		if (typeOut) *typeOut = type;
		if (type == A_Incr) { if (data) XFree(data); return false; }   // too big: not supported
		size_t bytes = n * (format / 8);
		if (data) { out.append((const char*)data, bytes); XFree(data); }
		if (!after) break;
		offset += (long)(bytes / 4);
	}
	XDeleteProperty(dpy, proxy, prop);
	return true;
}

static void SendXdnd(Window to, Atom type, long l0, long l1, long l2, long l3, long l4)
{
	XEvent e;
	memset(&e, 0, sizeof e);
	e.xclient.type = ClientMessage;
	e.xclient.display = dpy;
	e.xclient.window = to;
	e.xclient.message_type = type;
	e.xclient.format = 32;
	e.xclient.data.l[0] = l0; e.xclient.data.l[1] = l1; e.xclient.data.l[2] = l2;
	e.xclient.data.l[3] = l3; e.xclient.data.l[4] = l4;
	XSendEvent(dpy, to, False, NoEventMask, &e);
	XFlush(dpy);
}

// the best type to ask a drag source for, from its list
static Atom ChooseType(const std::vector<Atom>& types)
{
	Atom pref[] = { A_UriList, A_Utf8, A_TextPlainUtf8, A_TextPlain, XA_STRING };
	for (Atom p : pref)
		for (Atom t : types)
			if (t == p) return p;
	return None;
}

// pending clipboard request: which selection is being asked for
static Atom clipAsking = None;
static time_t clipAskedAt = 0;

static void AskClipboard(Atom selection)
{
	clipAsking = selection;
	clipAskedAt = time(nullptr);
	XConvertSelection(dpy, selection, A_Utf8, A_ClipProp, proxy, CurrentTime);
	XFlush(dpy);
}

static void HandleEvent(XEvent& e)
{
	if (e.type == MapNotify) {
		if (e.xmap.event == DefaultRootWindow(dpy)) mapped.push_back(e.xmap.window);
		return;
	}
	if (e.type == ClientMessage) {
		Atom m = e.xclient.message_type;
		const long* l = e.xclient.data.l;
		dragTo = e.xclient.window;
		if (m == A_XdndEnter) {
			dragSource = (Window)l[0];
			dragVersion = (int)((unsigned long)l[1] >> 24);
			std::vector<Atom> types;
			if (l[1] & 1) {   // more than three types: read the source's list
				Atom type;
				int format;
				unsigned long n, after;
				unsigned char* data = nullptr;
				if (XGetWindowProperty(dpy, dragSource, A_XdndTypeList, 0, 1024, False, XA_ATOM,
						&type, &format, &n, &after, &data) == Success && data) {
					Atom* a = (Atom*)data;
					for (unsigned long i = 0; i < n; i++) types.push_back(a[i]);
					XFree(data);
				}
			} else {
				for (int i = 2; i < 5; i++) if (l[i]) types.push_back((Atom)l[i]);
			}
			dragType = ChooseType(types);
		} else if (m == A_XdndPosition) {
			dragSource = (Window)l[0];
			bool ok = dragType != None;
			SendXdnd(dragSource, A_XdndStatus, (long)dragTo, ok ? 1 : 0, 0, 0,
				ok ? (long)A_XdndActionCopy : 0);
		} else if (m == A_XdndLeave) {
			dragSource = 0;
		} else if (m == A_XdndDrop) {
			dragSource = (Window)l[0];
			if (dragType == None) {
				SendXdnd(dragSource, A_XdndFinished, (long)dragTo, 0, 0, 0, 0);
				dragSource = 0;
			} else {
				Time t = dragVersion >= 1 ? (Time)l[2] : CurrentTime;
				XConvertSelection(dpy, A_XdndSelection, dragType, A_DropProp, proxy, t);
				XFlush(dpy);
			}
		}
	} else if (e.type == SelectionNotify) {
		XSelectionEvent& s = e.xselection;
		if (s.selection == A_XdndSelection) {
			std::string data;
			bool ok = s.property != None && ReadProp(s.property, data, nullptr);
			if (ok) AddText(data, dragType == A_UriList);
			if (dragSource) {
				SendXdnd(dragSource, A_XdndFinished, (long)dragTo, ok ? 1 : 0, 0, 0,
					ok ? (long)A_XdndActionCopy : 0);
			}
			dragSource = 0;
		} else if (s.selection == clipAsking) {
			std::string data;
			if (s.property != None && ReadProp(s.property, data, nullptr)) {
				clipAsking = None;
				AddText(data, false);
			} else if (s.target == A_Utf8) {
				XConvertSelection(dpy, clipAsking, XA_STRING, A_ClipProp, proxy, CurrentTime);
				XFlush(dpy);
			} else if (clipAsking == A_Clipboard) {
				AskClipboard(XA_PRIMARY);   // nothing on CLIPBOARD: try the selection
			} else {
				clipAsking = None;
			}
		}
	}
}

static void FindTarget();

static void Pump()
{
	if (!dpy) return;
	if (!marked && haveXRes && time(nullptr) != lastLook) FindTarget();
	while (XPending(dpy)) {
		XEvent e;
		XNextEvent(dpy, &e);
		HandleEvent(e);
	}
	// a window the program opens later (a second window, or one made anew
	// at another size) is a drop target too
	if (haveXRes) {
		for (Window w : mapped)
			if (MarkOwnSafely(w) > 0) marked = true;
	}
	mapped.clear();
	if (clipAsking != None && time(nullptr) - clipAskedAt > 2) clipAsking = None;   // no owner answered
}

// ---------------------------------------------------------------- the API

// The program's name for its window title: the source file of the command
// line ("Scinc zx.cpp" gives "zx"), else "Scinc".
static std::string ProgramName()
{
	std::string name = "Scinc";
	FILE* f = fopen("/proc/self/cmdline", "rb");
	if (!f) return name;
	std::string all;
	int c;
	while ((c = fgetc(f)) != EOF) all += (char)c;
	fclose(f);
	size_t p = 0;
	while (p < all.size()) {
		std::string arg = all.c_str() + p;
		p += arg.size() + 1;
		size_t n = arg.size();
		if (n > 4 && arg.compare(n - 4, 4, ".cpp") == 0) {
			size_t sl = arg.rfind('/');
			name = arg.substr(sl == std::string::npos ? 0 : sl + 1);
			name.resize(name.size() - 4);
			break;
		}
	}
	return name;
}

// Chrome and other Chromium programs drop only on a window that has a name
// (WM_NAME): over a nameless window they test the window manager's frame
// instead, which takes no drops. The runtime's window has no name, so it
// gets one here (which also titles it in the window manager).
static void NameWindow(Window w)
{
	Atom type;
	int format;
	unsigned long n = 0, after;
	unsigned char* data = nullptr;
	if (XGetWindowProperty(dpy, w, XA_WM_NAME, 0, 1, False, AnyPropertyType,
			&type, &format, &n, &after, &data) == Success && data) {
		XFree(data);
		if (type != None) return;   // it has a name already
	}
	std::string name = ProgramName();
	XChangeProperty(dpy, w, XA_WM_NAME, XA_STRING, 8, PropModeReplace,
		(const unsigned char*)name.c_str(), (int)name.size());
	XChangeProperty(dpy, w, XInternAtom(dpy, "_NET_WM_NAME", False), XInternAtom(dpy, "UTF8_STRING", False),
		8, PropModeReplace, (const unsigned char*)name.c_str(), (int)name.size());
}

// Looks for the program's windows and makes them drop targets. The runtime
// creates its window at the program's first Poll, which may come after
// DropInit, so DropPoll keeps looking (once a second) until there is one;
// windows mapped after that are seen through MapNotify on the root.
static void FindTarget()
{
	haveXRes = true;
	lastLook = time(nullptr);
	Window root = DefaultRootWindow(dpy), r, parent, *kids = nullptr;
	unsigned int n = 0;
	if (XQueryTree(dpy, root, &r, &parent, &kids, &n)) {
		for (unsigned int i = 0; i < n; i++)
			if (MarkOwnSafely(kids[i]) > 0) marked = true;
		if (kids) XFree(kids);
	}
}

static void MarkWindow(Window w)
{
	NameWindow(w);
	long version = 5;
	XChangeProperty(dpy, w, A_XdndAware, XA_ATOM, 32, PropModeReplace, (unsigned char*)&version, 1);
	XChangeProperty(dpy, proxy, A_XdndAware, XA_ATOM, 32, PropModeReplace, (unsigned char*)&version, 1);
	XChangeProperty(dpy, w, A_XdndProxy, XA_WINDOW, 32, PropModeReplace, (unsigned char*)&proxy, 1);
	XChangeProperty(dpy, proxy, A_XdndProxy, XA_WINDOW, 32, PropModeReplace, (unsigned char*)&proxy, 1);
	XFlush(dpy);
}

int drop_init()
{
	if (dpy) return haveXRes;
	dpy = XOpenDisplay(nullptr);
	if (!dpy) return 0;
	Window root = DefaultRootWindow(dpy);
	proxy = XCreateSimpleWindow(dpy, root, -10, -10, 1, 1, 0, 0, 0);   // never mapped
	auto I = [](const char* n) { return XInternAtom(dpy, n, False); };
	A_XdndAware = I("XdndAware"); A_XdndProxy = I("XdndProxy"); A_XdndEnter = I("XdndEnter");
	A_XdndPosition = I("XdndPosition"); A_XdndStatus = I("XdndStatus"); A_XdndLeave = I("XdndLeave");
	A_XdndDrop = I("XdndDrop"); A_XdndFinished = I("XdndFinished"); A_XdndSelection = I("XdndSelection");
	A_XdndActionCopy = I("XdndActionCopy"); A_XdndTypeList = I("XdndTypeList");
	A_UriList = I("text/uri-list"); A_Utf8 = I("UTF8_STRING");
	A_TextPlainUtf8 = I("text/plain;charset=utf-8"); A_TextPlain = I("text/plain");
	A_Clipboard = I("CLIPBOARD"); A_Targets = I("TARGETS"); A_Incr = I("INCR");
	A_DropProp = I("SCINC_DROP"); A_ClipProp = I("SCINC_CLIP");

	if (!LoadXRes()) { fprintf(stderr, "drop_dl: libXRes not found, drag and drop is off\n"); return 0; }
	XSelectInput(dpy, root, SubstructureNotifyMask);   // MapNotify of new windows
	FindTarget();
	return 1;
}

int drop_poll(char* out, int size)
{
	Pump();
	if (items.empty()) { if (size > 0) out[0] = 0; return DROP_NONE; }
	Item it = items.front();
	items.pop_front();
	if (size > 0) {
		int n = (int)it.text.size() < size - 1 ? (int)it.text.size() : size - 1;
		memcpy(out, it.text.data(), n);
		out[n] = 0;
	}
	return it.kind;
}

int drop_data_size() { return (int)lastData.size(); }

int drop_data(char* buf, int size)
{
	if (size > 0) {
		int n = (int)lastData.size() < size - 1 ? (int)lastData.size() : size - 1;
		memcpy(buf, lastData.data(), n);
		buf[n] = 0;
	}
	return (int)lastData.size();
}

int drop_paste()
{
	if (!dpy) drop_init();
	if (!dpy) return 0;
	AskClipboard(A_Clipboard);
	return 1;
}

int drop_pick() { return 0; }

int drop_proxy_url(const char*, char* out, int size)
{
	if (size > 0) out[0] = 0;
	return 0;
}

#include "drop.h"
