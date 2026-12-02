# argv_js

`main`'s `argc` and `argv` with the VM, under Node and in a page. `argv[0]`
is the program's name (`argv_js.cpp`), then come the arguments, and
`argv[argc]` is 0. The program returns `argc`, so that is also the exit
code.

    cd examples/claude/tests
    Scinc argv_js.cpp one "two words" ünï
    Scinc -js argv_js.cpp               # writes argv_js.cpp.html (and .js)
    node argv_js.cpp.js one "two words" ünï

In a page the arguments come from the page's address, separated by `&`
and URL-decoded (`+` is a space):

    argv_js.cpp.html?one&two+words&%C3%BCn%C3%AF

All three print the same lines:

    argc: 4
    argv[0]: [argv_js.cpp]
    argv[1]: [one]
    argv[2]: [two words]
    argv[3]: [ünï]
    argv[argc] is 0: 1

As in the VM, the strings share a buffer of 512 bytes, and at most 31 are
passed; arguments that don't fit are dropped with a message on stderr.

The JS runtime fills them in at start (`SC_SetArgs` in `ScincCRT0.js`), at
the addresses `Scinc -js` writes into the page as `SC_argAddrs`.
