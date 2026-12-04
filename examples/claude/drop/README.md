# drop: drag and drop, paste and file picking for Scinc programs

A small library that lets a Scinc program take files and links dropped on
its window, text pasted into it, and (in a page) files from the browser's
file picker. The same calls work natively and in pages made with
`Scinc -js`. `drop.h` documents the API.

| Item | Native (Linux, X11) | Page |
|------|---------------------|------|
| file dropped | `DROP_FILE` with its path | `DROP_DATA` with its name and bytes |
| link dropped (from a browser) | `DROP_URL` | `DROP_URL` |
| paste | `DropPaste()` reads the clipboard | Ctrl+V (the page's paste event), or `DropPaste()` |
| file picker | none | `DropPick()` |

Files:

| File | What it is |
|------|------------|
| `drop.h` | the API (one list for both sides, as `../net/http.h`) |
| `drop_dl.cpp` | the native side; `./build_so.sh` builds `drop_dl.so` (needs libx11-dev) |
| `drop_dl.js` | the page side, embedded by `Scinc -js` |
| `drop_demo.cpp` | shows everything that arrives |

## How it works natively

The Scinc runtime owns the window and ignores drag-and-drop messages, and an
X client gets messages only for its own windows. XDND allows a target to
name a proxy window (`XdndProxy`), and drag sources then talk to the proxy.
So the library opens its own X connection with a hidden window and finds the
program's window: it has no name or process id property, but the X Resource
extension (libXRes, loaded at run time) tells which process owns each window.
It then sets `XdndAware` and `XdndProxy` on that window. The runtime creates
its window at the first `Poll`, so `DropPoll` keeps looking until it exists.
Windows the program opens later (a second window, or one made anew at
another size) are found through MapNotify on the root, and take drops too.
Everything runs on that connection when the program calls `DropPoll`, with no
thread.

Chromium-based browsers (Chrome) need two more things. They drop only on a
window that has a name (`WM_NAME`); over a nameless window they test the
window manager's frame instead, which takes no drops. So the library names
the program's window after its source file (`zx.cpp` gives "zx") when it
has no name, which also titles it in the window manager. And they send
their messages to the proxy and ignore replies that name any other window,
so every reply names the window the source wrote to.

Tested under Xvfb, with and without xfwm4, with links dragged from Firefox
and Chrome, a file dragged from a GTK 3 program, and `xclip` for the
clipboard.

## In a page

Dropped files arrive as bytes, since a page never sees paths. A page can
download only from sites that allow cross-origin requests.
`DropProxyUrl(url, ...)` gives the address of the same file through the
page's own server: `../../html_server.py` serves `/fetch?url=...` for public
http(s) addresses.

A Scinc program can't use a native library that hasn't been built: it stops
at compile time with "Could not load dynamic lib". So a program that should
also run without the library needs a way to leave `drop.h` out. See
`../zxspectrum/zx-nodrop.cpp`, which defines `ZX_NODROP` before
including `zx.cpp`.
