# this_fold

Folding `this` away in inlined method bodies (2026-12-12). A method call is
wrapped in `IAM obj` / `NOTME`: `IAM` saves `this` and sets it to the
object's address, and the body reaches the fields as `this[0]`, `this[8]`,
.... When the body is inlined, the object is often a local or a global, so
`this[N]` is a known place: the object's own place plus N. The compiler
writes that place instead and drops the pair.

`float2.cpp` (`y=x*1.5`, with `operator*` inlined):

```
before                              after
IAM rsp[-72]
FMUL rsp[-16], this[0], rsp[-24]    FMUL rsp[-16], rsp[-72], rsp[-24]
FMUL rsp[-8], this[8], rsp[-24]     FMUL rsp[-8], rsp[-64], rsp[-24]
MOV rsp[-56], rsp[-16], 16          MOV rsp[-56], rsp[-16], 16
NOTME
```

How it works and when it holds back: [OPTIMIZATIONS.md](../../../OPTIMIZATIONS.md),
stage 2, "this folding".

The test checks the cases where folding could go wrong. The VM (all
optimizations, `-inline=0`, `-rvo=0`), `-native`, Node and g++ print
`1: ... ok` to `24: ... ok` (and two `V(...)` lines), then `all ok`.

Run it:

    cd examples/claude/tests
    Scinc this_fold.cpp
    Scinc -inline=0 this_fold.cpp
    Scinc -js this_fold.cpp && node this_fold.cpp.js
    g++ -o this_fold this_fold.cpp && ./this_fold

## What the lines check

- **1–2**: a method and an operator returning a new object.
- **3–5**: methods writing through `this` (`Scale`, `Swap`) and reading it
  (`Sum`).
- **6**: `a=a.Add(a)`: the object is also the argument and the destination.
- **7–8**: the address of the object (`THAT`, which becomes `LEA`):
  `this==&a`, and `*this` returned as a reference that is then written
  through.
- **9–10**: a `?:` (jumps inside the body) and a loop inside the body.
- **11**: chained calls, `a.Add(b).Add(c)`.
- **12–14**: methods of a struct whose fields are objects, calling methods
  on those fields: nested `IAM this[16]` blocks. The outer body keeps its
  frame (`ADDSP 32 ... ADDSP -32`), so inside it the object's offset moves
  by 32.
- **15–17**: a global object (`IAM glob[...]`), the same nesting.
- **18–19**: through an array index and a pointer (`p->Scale(2)`): `this`
  is a pointer register there, so these stay as they are.
- **20**: a method calling a free function (a `CALL`): stays as it is.
- **21**: a method in a loop.
- **22–24**: native calls inside the body (`sqrt`, `printf`), on a local
  and on a global object: folded.

## Test results

Measured against the compiler before this change (with inlining, copy
removal and the join rewrite):

- **Output:** this test matches g++ in every mode and option; so do
  `dest_passing.cpp` and `return_copies.cpp`.
- **Everything else:** the same output for the test programs in the VM,
  with `-native` and in Node (only `files_js` and `switch_bench` differ,
  as always: they list files and print timings). The ZX Spectrum, C64,
  PC/XT, AT 286 and AT 386 emulators give identical screens, sound and
  registers. The t2fc/tvdemo builds give pixel-identical screenshots and 26
  identical tmux screens.
- **Size:** over the 138 test programs, 299 of 496 `IAM`/`NOTME` pairs go,
  22,489 → 21,879 instructions (−2.7%). 29 programs are smaller, none
  bigger. The pairs left are calls that aren't inlined (a `CALL` inside)
  and calls through a pointer.
- **Run time:** of the 19 `perf_suite` programs, 7 change (the `fixed`
  ones and `out_music`), by 2–6 instructions; their medians are the same
  within noise in the VM, with `-native` and in Node (median of 7 runs;
  raw times in `perf_suite/report_this_vm.json`, `report_this_native.json`,
  `report_this_js.json`).

## Found on the way

A bare `this` used as a value (`this==p`, `V* q=this;`, `return this;`)
read the object's first field instead of its address, in every mode and
with or without these optimizations. Fixed the same day (TODOFIX #86, test
`this_value.cpp`); check 7 here uses `this==p`.
