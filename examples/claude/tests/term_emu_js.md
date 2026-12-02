# term_emu_js

The terminal emulator of `../tui/term_dl.js` against a real terminal. In a
page, `term_open` puts a terminal on the page, a grid of cells on a canvas;
with the VM (`term_dl.so`) and under Node (`term_dl.js`) the program uses
the terminal it runs in.

The program sends escape sequences and asks the terminal where the cursor
is (CSI 6n, answered as `ESC [ row ; col R`), and checks the answer:
- `CSI H`, `A`, `B`, `C`, `D`, `G`, `d`, held at the screen's edges;
- text, tab, BS, CR and LF, also LF on the last row;
- `ESC 7` and `ESC 8`, which save and restore the cursor;
- autowrap on and off (`?7h`, `?7l`);
- a scrolling region (`CSI r`), and LF at its bottom;
- UTF-8: a Cyrillic letter is one cell;
- SGR with 24-bit and 256 colours, bold and underline, which doesn't move
  the cursor.
It also asks what the terminal is (DA1, `CSI c`, answered as
`ESC [ ? ... c`). The terminal is closed again, and the results are
printed after that, so they show as text: in the shell, or in the page's
text area.

    cd examples/claude/tests
    Scinc term_emu_js.cpp           # the VM, in a terminal (build ../tui/term_dl.so first)
    Scinc -js term_emu_js.cpp       # writes term_emu_js.cpp.html (and .js)
    node term_emu_js.cpp.js         # in a terminal

The VM and Node in xterm and the page print the same lines, all "ok".
Without a terminal (output to a file or a pipe) the program prints "no
terminal here".

Nothing is checked about how the cells look: that is what `tvdemo.cpp`
shows in the page (`Scinc -js ../tui/tvdemo.cpp`).
