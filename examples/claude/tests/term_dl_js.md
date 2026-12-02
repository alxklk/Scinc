# term_dl_js

The functions of `../tui/term.h` that work without a terminal, with the VM
(`term_dl.so`), under Node and in a page (`term_dl.js`):
- the clock (`term_time`, `term_ms`);
- saving through `fs_save_begin`/`fs_save_write`/`fs_save_end`, also a
  cancelled save, which keeps the old file;
- `fs_load`, `fs_size`, `fs_stamp`, `fs_error`, `fs_isdir`, `fs_abspath`;
- `fs_list` with `fs_name`, `fs_info`, `fs_index` and `fs_find`;
- `run_env`.

The three print the same lines, run after run.

    cd examples/claude/tests
    Scinc term_dl_js.cpp            # the VM (build ../tui/term_dl.so first)
    Scinc -js term_dl_js.cpp        # writes term_dl_js.cpp.html (and .js)
    node term_dl_js.cpp.js

Running it writes `term_dl_js_out.txt` next to it (with the VM or Node).

Only what is the same everywhere is printed. Paths and file times differ:
the page has no file times, so `fs_info` is printed up to "bytes". The
program also reads its file back with `fopen`, to show that `term_dl.js` and
the runtime's `fopen` see the same file.

## Files in the page

`term_dl.js` keeps files in the browser, as `fopen` does (see
`files_js.md`):
- The program's folder is the directory `/home/<program>`, here
  `/home/term_dl_js`. It is the current directory and the home directory.
- A file there, named as `x` or as `/home/<program>/x`, is the program's
  own stored file or, if none is stored, a file embedded in the page.
- A file elsewhere, such as `/tmp/x`, is shared by all programs in this
  browser.
- `fs_list` shows the directories that hold a file, and `/home/<program>`
  and its parents.

Under Node the files are real ones, as with the VM.

## Node and the page

Under Node `term_dl.js` does all of `term.h` as `term_dl.so` does: the
terminal is the real one, and t2fc's copy, move, delete and trash jobs,
running programs, the clipboard and directory scans work (see the t2fc
section of `../README.md`).

In a page the terminal is an emulator on a canvas (see `term_emu_js.md`).
t2fc's jobs, running programs and directory scans report failure there.
