# The JS backend: where the time goes, and what would help (2026-12-05)

*Steps 1–3 below are now done in the generator: see
[`report_js_steps.md`](report_js_steps.md).*

**Result:** under Node, Scinc programs translated to JavaScript (`Scinc -js`)
run **1.5× slower than the VM** (geometric mean over 13 programs), even
though the JS has no instruction decoding. Roughly half of the time goes
to calling each basic block through `code[reg_ip]()` and to keeping all
state in memory. A mechanical rewrite with no analysis, tried here as a
post-processor, makes the JS **1.74× faster** and puts it ahead of today's
VM. With analysis (stack slots as JS locals, direct calls), prototypes by
hand gain a further 2–4× on the loops they cover.

## How the generated code works

`DoJS` (`scinc-lang/JSGen.h`) splits the VM code into basic blocks and
writes each one as a JS function. The runtime (`ScincCRT0.js`, and the page
in `ScincCRT0.html`) runs them in a loop:

```js
while(!quit){ code[reg_ip](); interrupt=false; }
```

`micro_int.cpp` (`for(i...) s+=i^(i>>3);`) becomes:

```js
code[7]=function(){
/*+11:LS*/memint32[reg_sp4-6]=memint32[reg_sp4-7] <100000000
/*+12:JMPZ*/if(memint32[reg_sp4-6]==0){reg_ip=9;}else{reg_ip=8;}
}
code[8]=function(){
/*+13:SHR*/memint32[reg_sp4-6]=memint32[reg_sp4-7]>>3
/*+14:XOR*/memint32[reg_sp4-5]=memint32[reg_sp4-7]^memint32[reg_sp4-6]
/*+15:ADD*/memint32[reg_sp4-8]=memint32[reg_sp4-8]+memint32[reg_sp4-5]
/*+16:MOV*//*4*/memint32[(reg_sp4-4)]=memint32[(reg_sp4-8)];
/*+17:MOV*//*4*/memint32[(reg_sp4-6)]=memint32[(reg_sp4-7)];
/*+18:INC*/memint32[reg_sp4-7]=memint32[reg_sp4-7]+1
/*+19:JMP*/reg_ip=7;
}
```

Operands are already resolved (`memint32[reg_sp4-7]`, constants as
literals), so nothing is decoded. What costs:

1. **A call per block.** Every jump, taken or not, returns to the runtime
   loop, which calls the next block through an array of hundreds of
   different closures. V8 can't inline such a call. One iteration of
   `micro_int` is two such calls, and costs about 35 ns.
2. **State in module variables.** `reg_ip`, `reg_sp4` and `memint32` are
   variables of the module, shared by all the closures. Each block loads
   them again, and `reg_ip` is written and read for every block.
3. **Every variable in memory.** Scinc locals, loop counters and
   temporaries are all `Int32Array` or `DataView` elements: each
   operation loads and stores, and V8 cannot keep a value in a register
   across blocks.
4. **Calls through the runtime.** `CALL` pushes the return block and
   returns to the loop; `RET` pops it. A call to a small function costs
   four block calls.

The `DataView` used for doubles is not a problem: in V8 `getFloat64` and
`setFloat64` cost the same as `Float64Array` elements (1.16 s and 1.18 s
for the same loop of 10⁸ iterations). Doubles kept in JS locals took
0.47 s.

## Prototypes on `micro_int` (by hand, same output)

Each step keeps the previous ones. Node 18.19.1, best of 3.

| | What changes | Time | vs now |
|---|---|---|---|
| now | one function per block | 3.77 s | 1.0× |
| B | one function per Scinc function: `do{switch(reg_ip){case 7:...}}while(reg_ip in this function)` | 2.62 s | 1.44× |
| C | `memint32` and `reg_sp4` in locals of that function | 1.80 s | 2.1× |
| C2 | `reg_ip` and the time budget in locals too | 1.37 s | 2.8× |
| D2 | stack slots whose address is never taken as JS locals (`s7=(s7+1)\|0`), written to memory only before leaving | 0.70 s | 5.4× |
| D3 | a block with one predecessor merged into it (no `switch` for the loop body) | 0.38 s | 9.9× |
| E | the loop as a JS `for` loop | 0.24 s | 16× |

For comparison: the VM takes 2.08 s (switch) and 1.87 s (goto+locals).

Calls, on `micro_call` (20M calls of `int f(int a,int b){return a+b;}`):

| | What changes | Time | vs now |
|---|---|---|---|
| now | | 1.62 s | 1.0× |
| F1 | C2 for both functions, the call still through the runtime loop | 1.17 s | 1.38× |
| F2 | F1, and `f` called as a JS function (`F_f()`) | 0.58 s | 2.8× |

## The mechanical part on the whole suite

`js_regions_proto.py` rewrites a generated `.js` file into C2 form:
- one function per Scinc function, with a `for(;;) switch(ip)` loop;
- `ip`, `memint32` and `reg_sp4` in locals;
- a block that just continues to the next one falls through into its
  `case`;
- the function returns to the runtime when control leaves it, when a
  native call needs `reg_ip` (suspend) or may have grown memory, on
  `FIN`/`INT`/`NRET`, and after 1024 jumps (so that the page can still
  give the browser its time).

It needs no analysis.

Node 18.19.1, best of 3 runs; VM times from `report_vm_locals.md`.

| Program | VM switch (now) | VM goto+locals | Node now | Node regions | regions vs now | same output |
|---|---|---|---|---|---|---|
| `micro_int` | 2.08 | 1.87 | 3.56 | 1.50 | 2.37× | yes |
| `micro_float` | 1.67 | 0.80 | 2.02 | 1.24 | 1.63× | yes |
| `micro_call` | 0.78 | 0.52 | 1.62 | 1.09 | 1.48× | yes |
| `micro_array` | 1.39 | 0.93 | 1.71 | 0.62 | 2.75× | yes |
| `dragon` | 0.52 | 0.40 | 0.91 | 0.92 | 0.98× | yes |
| `primes` | 0.18 | 0.11 | 0.39 | 0.31 | 1.26× | yes |
| `antiprime` | 3.91 | 2.96 | 6.82 | 3.77 | 1.81× | yes |
| `jm_muller_fixed` | 7.76 | 5.26 | 8.23 | 4.41 | 1.87× | yes |
| `sqrt_2_ratapprox_fixed` | 4.18 | 2.72 | 4.89 | 2.42 | 2.02× | yes |
| `factorial_fixed` | 1.17 | 0.84 | 1.79 | 1.15 | 1.56× | yes |
| `pi_fixed` | 1.07 | 0.69 | 1.31 | 0.57 | 2.31× | yes |
| `fib_fixed` | 0.78 | 0.52 | 1.21 | 0.75 | 1.61× | yes |
| `sqrt_fixed` | 0.36 | 0.23 | 0.55 | 0.33 | 1.68× | yes |

Geometric means:

| | |
|---|---|
| Node now against the VM (switch) | 1.50× slower |
| Node regions against Node now | **1.74× faster** |
| Node regions against the VM (switch) | 1.16× faster |
| Node regions against the VM (goto+locals) | 1.28× slower |

`out_music` is left out: it stops at once under Node (the console runtime
has no `CSound::snd_out_buf`).

`dragon` gains nothing. Its profile: 20% in the runtime loop itself,
because it calls many small functions, each a return to the loop; 20% in
`printf` (`SC_Format`, `GetString`), which prints the whole picture. Direct
calls (F2) are what would help it.

## What to do, in order

### 1. One JS function per Scinc function (C2 above)

Measured 1.74× on the suite, with no analysis. In `DoJS`:

- Group the blocks by the Scinc function they belong to; `ctx` knows where
  functions start, so this is exact, unlike the prototype's guess.
- Emit each group as one function with local `ip`, `m` (`memint32`) and
  `sp4`, a `for(;;) switch(ip)`, and `code[b]=R` for each of its blocks, so
  that the runtime, returns and function pointers can still enter any
  block.
- `ADDSP` writes `reg_sp`, `reg_sp4` and the local.
- Before a native call: `reg_ip=ip`. After it: `m=memint32` (memory may
  have grown).
- A jump to the next block falls through; any other jump `continue`s; a
  jump out of the function returns.
- Count backward jumps and return after a budget. `SC_Continue` in the
  page counts 4096 calls per time check: with whole functions per call
  that count should drop, or the page should check the time itself.
- Functions too big for V8 to optimize (`--max-optimized-bytecode-size`,
  about 60 KB of bytecode) gain nothing from this and slow V8 down. Keep
  today's one-function-per-block form for them. In the asteroids, chess
  and sectorly programs only three functions are that big: `MakeLetters`,
  `MakeSymbols` and `MakeUkrainian` (2,300–4,000 instructions each,
  building the font once at startup).

### 2. Direct calls (F2)

2× more on calls, also for `dragon`-like programs. A Scinc function can be
a JS function, called directly, when nothing it calls, directly or not,
can suspend:
- no `Wait`, `fgets`/`fgetc`/`fread` of stdin, `Present`,
  `WaitForScincEvent` or dynlink function (the ones that start a block in
  `DoJS`);
- no call through a pointer.

A suspend throws `SC_SUSPEND` and loses the JS stack. Under Node nothing
suspends (input is read synchronously), so there every function
qualifies.

Things to handle:
- Deep recursion: the JS stack holds about 10k frames, the VM's stack is
  in its memory. Recursive functions should keep going through the
  runtime loop, or catch `RangeError` and fall back.
- In the page, a long computation in a directly called function no longer
  gives the browser its time slices.

### 3. Stack slots as JS locals (D2)

2× on loops, and 2.5× for float code. A slot of a function's frame can be
a JS local when:
- every access to it is a 4-byte int, or every access an 8-byte double, at
  the same offset from the frame;
- no `LEA` takes its address;
- no `MOV`, `MOV1`, `FILL` or char access covers it.

The generated code then needs `|0` after `+`, `-`, `INC`, `DEC` and
division, since stores to `Int32Array` wrap but JS locals don't (`MUL`
already uses `Math.imul`). Live slots are written to memory before a
call, a native call or leaving the function, and read again when the
function is entered at a block. Merging single-predecessor blocks into
their predecessor (D3) comes almost free with it: another 1.8× on the
loop.

### 4. Real loops (E)

Writing loops and `if`s as JS structures (a "relooper") gives V8 its best
case: 1.6× over D3 on `micro_int`. This is the most work: either rebuild
the structure from the jumps, or emit JS from the syntax tree in
`Process.h`.

### Small things found on the way

- `DoJS` always starts a block at instruction 10 (`jdest.push_back(10)`,
  `JSGen.h`). Whatever function is there is split for nothing; in
  `micro_call` it splits `f`.
- Dead moves and compare-then-branch pairs (`LS` + `JMPZ` through a
  temporary) come from the compiler. Removing them in `Process.h` would
  help the VM and the JS alike.

## Other findings

- `out_music.cpp` can't run under Node: `CSound::snd_out_buf` is missing
  from the console runtime.
- `dragon.cpp` prints one value differently under Node: 208 instead of
  207, once in the picture, probably because the VM is built with
  `-ffast-math`.
- `Scinc -asm -stdout asters.cpp` crashes (segmentation fault) after
  writing `asters.cpp.asm`.

## Method

The generated files came from the repository's `Scinc` (`17db409`)
with `Scinc -js prog.cpp`. They ran with `node prog.cpp.js` (Node 18.19.1)
on the i7-1355U of `report_vm_locals.md`, best of 3 runs, while other
programs ran too. "Same output" compares stdout and the exit code of the
rewritten file with the original.

To repeat:

    Scinc -js antiprime.cpp
    ./js_regions_proto.py antiprime.cpp.js antiprime.R.js
    time node antiprime.cpp.js; time node antiprime.R.js
