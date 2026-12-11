# include_path

How `#include` finds its file (TODOFIX #78).

Scinc opened `#include "name"` relative to the folder it was started in,
so a program run from another folder (`Scinc games/X/x.cpp`) didn't find
its headers, and a header's own `#include "..."` was looked for next to
the program, not next to the header. A file that wasn't found was skipped
without a message, so the program failed later with "'V' was not
recognized". The file name ran to the last `"` on the line, so a comment
with quotes after the `#include` changed it.

Now, as in C, `#include "name"` is looked for in:

1. the folder of the file holding the `#include`;
2. the folder of the main program (programs that wrote a header's
   includes relative to the program still work);
3. the `-I` folders: `-I dir` or `-Idir` on the command line, several
   allowed;
4. the current folder.

A name that is found nowhere is an error, "Cannot find include file", at
the `#include` line, unless it is a standard header (`"stdio.h"` is
`<stdio.h>`, built in). `#include <name>` is looked for only in the `-I`
folders and is ignored when it isn't there, as before. A path like
`../tui/../tui/term.h` is shortened to `../tui/term.h` in messages.

Files: `include_path.cpp` includes `include_path/ip_a.h`, which includes
`ip_b.h` and `sub/ip_c.h` from its own folder; `sub/ip_c.h` includes
`../ip_b.h`; `ip_b.h` is included again as `include_path/sub/../ip_b.h`
and skipped by its guard. The second line has a quoted name in its comment.

Run:

    Scinc include_path.cpp
    Scinc claude/tests/include_path.cpp                  (from examples/)
    Scinc -DWITH_I -I include_path/sub include_path.cpp  (<ip_c.h> through -I)

Expected output (the last line is `build -I` with `-DWITH_I`):

    A=1 B=20 C=300
    sum 321
    b included 1 time(s)
    build plain

The VM, `-native`, `-native-gcc`, Node (`js_check.py`) and g++ (with
`-Iinclude_path/sub` for `WITH_I`) print the same. Before the fix every
command failed with "'A' was not recognized" (no message about the
include): from this folder too, since `ip_a.h`'s includes are relative to
`include_path/`.
