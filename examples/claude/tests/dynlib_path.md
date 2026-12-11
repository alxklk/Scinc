# dynlib_path

Where a `[[scinc::dynlink("lib","func")]]` library is looked for
(TODOFIX #79).

The VM (and `-native`, `-native-gcc`) opened only `./lib.so`, in the
current folder, so a program in another folder couldn't use a header's
library: `claude/tui/term.h` needed `#define TERM_DL "../tui/term_dl"` in
each program outside `claude/tui/`, and every program failed when run from
another folder ("Could not load dynamic lib term_dl").

Now `lib.so` (`lib.dll` on Windows) is looked for as `#include "..."` is
(#78):

1. next to the file that holds the declaration;
2. next to the main program;
3. in the current folder.

An absolute name is used as it is. The JS backend looks for `lib.js` in the
same places, in the same order (before, the current folder came first). A
library that isn't found gives "Could not load dynamic lib term_dl: not
found (looked for '...', '...')"; one that is found but doesn't load gives
`dlerror()`'s reason.

The test includes `../tui/term.h` with no `TERM_DL` and calls two of
term_dl's functions. Build `../tui/term_dl.so` first (`../tui/build_so.sh`).

    Scinc dynlib_path.cpp
    Scinc claude/tests/dynlib_path.cpp     (from examples/)

Expected output:

    term_ms works: 1
    year after 2000: 1

The VM, `-native`, `-native-gcc` and Node (`js_check.py`, which embeds
`../tui/term_dl.js`) print the same; the old build stopped with "Could not
load dynamic lib term_dl". The `#define TERM_DL` lines in other programs
still work: a path that isn't found next to `term.h` is found next to the
program.
