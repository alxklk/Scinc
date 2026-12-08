# printf_backslash

Backslashes in the output of `printf` and `fprintf`.

The lexer turns escapes in string literals into characters: `"a\\b"` is
3 characters, with a backslash in the middle. Until 2026-12-07 `printf` (in
`Scrip.h`) and `fprintf` (in `Scinc.cpp`) then ran `UnEscape` over the
formatted text, so every backslash in the output was taken as the start of
an escape a second time:

| line | g++ | Scinc before |
|---|---|---|
| `printf("back\\slash\n")` | `back\slash` | `backslash` |
| `printf("%s\n", "c:\\dir/file")` | `c:\dir/file` | `c:dir/file` |
| `printf("%s\n", "a\\b")` | `a\b` | `a`, then a backspace |
| `printf("x\\ny\n")` | `x\ny` | `x` and `y` on two lines |
| `printf("%c%c", '\\', 'n')` | `\n` | a newline |

`puts`, `snprintf` and the JS backend were right. The second `UnEscape` is
gone from both; the window console of the GUI `printf` gets the text as it
is too (`addlinemeta`).

    cd examples/claude/tests
    Scinc printf_backslash.cpp
    g++ -o /tmp/pb printf_backslash.cpp && /tmp/pb

g++, the VM, `-native`, `-native-gcc` and Node print the same 14
lines.
