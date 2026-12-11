# dynlink_js

`[[scinc::dynlink("lib", "func")]]` functions in the JS backend. The
program declares its functions from the library `dynlink_js`; `Scinc -js`
embeds `dynlink_js.js` in the page in place of a `.so`. Each check prints
`ok` or `FAIL`, and the last line is `all passed`.

    cd examples/claude/tests
    Scinc -js dynlink_js.cpp        # writes dynlink_js.cpp.html (and .js)
    node dynlink_js.cpp.js          # the same checks under Node

The test is for the JS backend only. There is no `dynlink_js.so`, so the VM
run just prints a note (`#ifdef __JS__`, which `-js` defines).

## What it checks

| Check | Library side |
|---|---|
| `init()` ran before `main` | `init()` in the file, called by `SC_Start` |
| `int`, negative `int`, `float`, `char` arguments and results | plain numbers |
| a string in and a string out, also cut to a small buffer | `SC_ReadStr`, `SC_WriteStr` (returns the full length, like `snprintf`) |
| `int*` filling part of an array | the address, written with `PutInt` |
| `struct Vec{int; float; float;}` by value and as the result | the struct's address; the result's address comes as one more argument |
| two `__native__<8>` handles | the handle's address; the result written to the extra argument |
| a counter kept between calls | a `let` in the file, private to it |
| nothing runs twice around `Sleep(100)` | `SC_Suspend('time', ms)`, called again on resume with `SC_resumed` set |

`Sleep` returns 1 in a page, where it really waits. Under Node it returns 0,
because the console runtime can't give control back to Node while the
program runs.

## How a library is embedded

`Scinc -js` looks for `lib.js` in these places, in order:

1. next to the file that holds the declaration;
2. next to the main source file;
3. in the current folder.

The VM looks for `lib.so` in the same places (TODOFIX #79, `dynlib_path.cpp`).

The whole file goes into a closure, followed by a `return` of the declared
functions and `init`:

    const SC_dl0=(function(){
    ...dynlink_js.js...
    ;return {Add: (typeof Add==='function')?Add:undefined, ..., init: ...};
    })();
    SC_lib["dynlink_js:Add"]=SC_dl0.Add;

`SC_Native` then finds the function in `SC_lib` like any other native.
- A missing `lib.js` is a compile error, and no JS is written.
- A declared function the file doesn't seem to define gives a warning, and
  calling it fails at run time ("native ... is not supported").

Every call of a dynlink function starts a block of the generated code, so a
library function can suspend the page, as `Sleep` does here.

The libraries written so far: `dynamic_native/fileio_wrap.js`,
`claude/net/http_dl.js` and `claude/opengl/scgl_dl.js` (OpenGL on WebGL 2,
see `scgl_js.md`).

## Notes

Two compiler limits show up here, and the test works around them:

- A `char` literal can't be passed as an argument (INTERPRETER_RECOMMENDATIONS
  2.9), so the test passes `char` variables.
- `Fill(a+1, ...)` on an array doesn't match the overload, so the test
  passes `&a[1]`.
