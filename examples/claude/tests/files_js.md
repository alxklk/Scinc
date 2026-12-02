# files_js

The stdio file functions with the VM, under Node and in a page:
- `fopen`, `fclose`, `fgets`, `fgetc`, `fread`, `fwrite`, `fputs`,
  `fprintf`, `fseek`, `ftell`;
- `stdout` used as a `FILE*`.

The three give the same output, run after run.

    cd examples/claude/tests
    Scinc files_js.cpp              # the VM, the reference
    Scinc -js files_js.cpp          # writes files_js.cpp.html (and .js)
    node files_js.cpp.js

What the program does:
1. Reads `files_js.txt` line by line with `fgets`. The last line has no
   `'\n'`.
2. Seeks in the same file: `ftell` at the end, `fgetc` at byte 6, `fread` of
   the last 7 bytes, and `fgets` into a buffer that is too small.
3. Checks that opening a missing file gives `NULL`.
4. Counts its runs in `files_js.sav`: 1, 2, 3 on the next runs.
5. Writes `files_js_out.txt` with `"w"`, appends to it with `"a"`,
   overwrites its first bytes with `"r+"`, and reads it back.

Running it creates `files_js.sav` and `files_js_out.txt` next to it (with
the VM or Node). Delete `files_js.sav` to count from 1 again.

## How the page does files

A page can't open files, so `Scinc -js` and the runtime stand in for them.

- **Files the program only reads** are embedded in the page. `Scinc -js`
  embeds every string literal of the program that names an existing file in
  its folder or below it, and prints which ones ("Files embedded in the page
  for fopen: files_js.txt"). It skips:
  - `.sav` and `.cfg` files, which hold the user's own state;
  - the program's sources;
  - absolute paths, and paths with `..`;
  - files over 32 MB.

  `files_js_out.txt` is a literal too, so once a VM run has created it, it
  is embedded as well. That makes no difference to the output, because the
  program empties it with `"w"`.
- **Files the program writes** are kept in the browser (`localStorage`), so
  they are still there on the next visit. The key is
  `scinc:<program>:<path>`; an absolute path (`/...`) is shared by all
  programs, as on a disk.
  - `fopen` for reading looks in the browser's store first, then in the
    embedded files.
  - A file is stored at `fflush` and `fclose`, at the end of the program,
    and when the page is closed.
  - If the browser refuses the store (it is full, or blocked), the file is
    kept only while the page is open, and the program gets a warning on
    stderr.
- **The Files button** in the bar appears when there are stored files. It
  lists them with Download and Delete.

Under Node the files are real ones, as with the VM.

## Checked

- **VM, Node and the page give the same output** on the first and the
  second run, in a fresh browser profile.
- **Saves survive in the page.** The run counter carries on after a reload
  and after closing and restarting the browser.
- **Node writes the same bytes as the VM** to `files_js.sav` and
  `files_js_out.txt`.
- **Stdin still works.** `fgets`, `fgetc` and `fread` on `stdin` give the
  same as the VM under Node.
