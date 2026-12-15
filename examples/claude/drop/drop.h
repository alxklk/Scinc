// drop.h - files, links and text dropped on or pasted into a Scinc window.
//
// One list of WRAP(...) entries serves both sides, as in ../net/http.h:
//  - included from a Scinc program (__SCINC__ defined) every entry becomes a
//    [[scinc::dynlink]] declaration resolved from drop_dl.so;
//  - included from drop_dl.cpp (native build) every entry becomes an exported
//    "<name>_wrapper" that unpacks the Scinc arguments via ScincBoundCall,
//    and the exported function itself;
//  - included from a program built natively by b_g.sh (__SCINC_NATIVE__)
//    every entry is a plain declaration (g++ ignores the attribute), which
//    links against the function in drop_dl.so.
//
//   DropInit();                       // once, after the window exists
//   ... every frame:
//   char what[1024];
//   int k = DropPoll(what, 1024);
//   if (k == DROP_FILE) OpenFile(what);          // a local path
//   if (k == DROP_URL)  StartDownload(what);     // http:// or https://
//   if (k == DROP_TEXT) ...                      // anything else pasted
//   if (k == DROP_DATA) {                        // the bytes themselves
//       int n = DropDataSize();                  // (what = the file's name)
//       char* b = (char*)malloc(n + 1);
//       DropData(b, n + 1);
//   }
//
// Native (X11): DropInit finds the program's own window (the X Resource
// extension tells which process owns a window) and makes it a drop target
// by proxy (XDND's XdndProxy): the drag-and-drop messages go to a hidden
// window of this library, so the runtime does not need to know about them.
// Dropped files arrive as DROP_FILE paths, links dragged from a browser as
// DROP_URL. DropPaste reads the clipboard (CLIPBOARD, else PRIMARY).
// Build the library first: ./build_so.sh (needs libX11; libXRes is loaded
// at run time).
//
// 'Scinc -js' takes drop_dl.js instead: in a page a dropped file arrives as
// DROP_DATA (a page cannot see paths), a dragged link as DROP_URL, and Ctrl+V
// pastes through the page's paste event. DropPick opens the browser's file
// picker. DropProxyUrl gives the address of a download through the page's
// own server (html_server.py's /fetch), for sites that do not allow
// cross-origin requests.
#ifndef DROP_H
#define DROP_H
#if defined(__SCINC__) || defined(__SCINC_NATIVE__)
// The library is looked up relative to the Scinc program's folder; a program
// elsewhere names it before including this file, e.g.
//   #define DROP_DL "../drop/drop_dl"
#ifndef DROP_DL
#define DROP_DL "drop_dl"
#endif
#define DROP_NAME(name) #name"_wrapper"
#define WRAP(rettype, name, args, ...) [[scinc::dynlink(DROP_DL, DROP_NAME(name) )]]rettype name args;
#define DROP_NONE 0
#define DROP_FILE 1
#define DROP_URL  2
#define DROP_TEXT 3
#define DROP_DATA 4
#else  // native side (compiled into drop_dl.so by drop_dl.cpp)
#define WRAP(rettype, name, args, ...) EXPORT rettype name args __VA_ARGS__ \
    extern "C" EXPORT int name##_wrapper(ScincVM* s, void*){ScincBoundCall(s,+[]args ->rettype __VA_ARGS__);return 0;}
#endif
// Makes the program's window a drop target; 1 if drops can arrive.
WRAP(int, DropInit,     (), {return drop_init();})
// The next dropped or pasted item: its kind (DROP_...), and its path, URL,
// text or file name copied to out (NUL-terminated, cut to size-1 bytes).
// DROP_NONE (0) when nothing is waiting.
WRAP(int, DropPoll,     (char* out, int size), {return drop_poll(out, size);})
// The bytes of the last DROP_DATA item: their number, and a copy (at most
// size-1 bytes, NUL-terminated, the full size returned).
WRAP(int, DropDataSize, (), {return drop_data_size();})
WRAP(int, DropData,     (char* buf, int size), {return drop_data(buf, size);})
// Asks for the clipboard's text; it arrives through DropPoll. 1 if asked.
WRAP(int, DropPaste,    (), {return drop_paste();})
// Opens a file picker (pages only; 0 elsewhere). The file arrives through
// DropPoll as DROP_DATA.
WRAP(int, DropPick,     (), {return drop_pick();})
// Where to download url through the page's server (pages served over
// http(s) only): the address is copied to out, its length returned; 0 when
// there is no such way.
WRAP(int, DropProxyUrl, (const char* url, char* out, int size), {return drop_proxy_url(url, out, size);})
#undef WRAP
#endif
