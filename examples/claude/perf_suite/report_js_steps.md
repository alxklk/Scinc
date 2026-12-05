# The JS backend, made faster step by step (2026-12-05)

**Result:** three changes to the JS backend (`Scinc -js`) make the
generated programs **2.24× faster under Node** than before (geometric mean
of the median times over 13 programs). That is 1.53× faster than the
current VM, where before the JS was slower than the VM (0.68×). On the six game-rule tests,
programs of a few thousand lines each, the gain is **2.2–3.2×**. Each step
was checked against the VM on 116 programs under Node and on 17 pages in
headless Chrome. None prints anything different.

The steps follow [`report_js_backend.md`](report_js_backend.md), which
found where the time goes:
1. **Regions:** one JS function per Scinc function instead of one per
   basic block.
2. **Direct calls:** a Scinc call becomes a JS call.
3. **Locals:** stack words become JS local variables.

The fourth step proposed there, rebuilding real loops from the jumps,
wasn't done: see "Next steps".

The changes are in `scinc-lang`: `JSGen.h` (`DoJS` and the analysis),
`Scinc.cpp` (`WriteJS`), `ScincCRT0.js` and `ScincCRT0.html`. Nothing is
committed.

## Step 1: one JS function per Scinc function

Before, every basic block was a separate JS function, and the runtime
called them one by one: `while(!quit){code[reg_ip]();}`. Now the blocks of
one Scinc function are the cases of a `switch` inside a loop, in one JS
function. Control stays inside while it jumps within the function:

```js
function SC_F5(){
let m=memint32,sp4=reg_sp4,ip=reg_ip,budget=SC_budget;
for(;;){switch(ip){
case 5: ...
case 7: /*11*/
/*+11:LS*/m[sp4-6]=m[sp4-7] <100000000
/*+12:JMPZ*/if(m[sp4-6]==0){ip=9;}else{ip=8;}
if(ip!==8){if((ip<5)||(ip>9)||(--budget<0)){reg_ip=ip;return;}continue;}
case 8: ...
```

- The VM registers (`ip`, the stack pointer, the memory view) are JS
  locals.
- A block that falls through into the next one doesn't go back to the
  `switch`.
- Control goes back to the runtime when the function jumps outside itself
  (a call, a return) or uses up its jump budget (`SC_budget`: 65536 jumps
  under Node, 256 in the page, which must stay responsive).
- `code[k]` still points at the right function for every block, so the
  runtime, callbacks and resuming after a wait work as before.
- A Scinc function of 2000 instructions or more (`JS_FUNC_MAX_INSTR`) stays
  one JS function per block. V8 won't optimize a function that big, and
  the ones that big (the font builders `MakeLetters`, ...) run once.

## Step 2: direct calls

A `CALL` calls the callee's JS function directly:

```js
{const n=regs.push(14);
 if(SC_depth<SC_maxDepth){SC_depth++;reg_ip=5;SC_F5();SC_depth--;
   if(regs.length>=n)return;   // the callee didn't finish: back to the runtime
   m=memint32;ip=14;}
 else{reg_ip=5;return;}}       // too deep: the runtime calls it
```

- `RET` always returns from the JS function. Whether the callee finished is
  read from the return stack (`regs.length`), not from `reg_ip`. With a
  recursive call to the same function, `reg_ip` can't tell the two
  activations apart. The first version did use it, and `fib(25)` gave 75027.
- JS calls nest at most `SC_maxDepth` (1000) deep, so deep recursion doesn't
  overflow the JS stack. Deeper calls go through the runtime, as before.
- Calls through a pointer always go through the runtime.

## Step 3: stack words as JS locals

Before, every operand on the stack was an `Int32Array` load or store, and
V8 can't keep those in registers. Now a stack word becomes a JS local
(`i0`, `d3`, ...) when the function uses it only as itself: an aligned
`int` read and written as a whole, or a `double` used by float
instructions. The loop of `micro_int` becomes:

```js
case 8: /*13*/
/*+13:SHR*/i3=(i2>>3)|0;
/*+14:XOR*/i4=(i2^i3)|0;
/*+15:ADD*/i1=(i1+i4)|0;
...
/*+18:INC*/i2=(i2+1)|0;
/*+19:JMP*/ip=7;
```

**The analysis** (`JSAnalyzeFrame` in `JSGen.h`):
1. It follows the function's jumps to find the stack pointer's offset at
   every instruction. Every operand then gets a fixed offset from the frame
   base, the stack pointer when the function was entered. The function is
   left alone if two paths reach an instruction with different offsets, if
   it jumps outside itself, or if it uses `INT`.
2. A word is not made a local if:
   - its address is taken (`LEA`, `IAM`): that word and every word above
     it may be reached through a pointer;
   - it's used as bytes (`char`, `FILL`, struct copies with `MOV n`);
   - it overlaps a word of another size.

**Keeping memory up to date:** memory still has to hold the value wherever
something else may read it.
- **On entry,** the locals are read from memory. At the function's start
  only the result and the arguments are read; its own words aren't set yet
  and start at 0.
- **When control leaves for the runtime** (budget, a jump out, a call
  through a pointer, `INT`, `FIN`), every local is written back. This
  happens once, after the loop (`break L`), not at every block's exit.
- **At `RET`,** only the result and the arguments are written back. The
  function's own frame is dead after it returns.
- **Around a direct call,** only the words the callee can reach are
  written and read back. The callee's own analysis gives that as its
  lowest offset (`JSFrame::minOffs`). If the callee doesn't finish there,
  the other words are written back before returning to the runtime.
- **A callee that may wait in the page** (it calls `fgets`, `Wait`,
  `Present`, a dynlink function..., directly or through its own direct
  calls: `JSFrame::mayWait`) throws `SC_SUSPEND` through the caller. So
  before calling it, the caller writes everything back.
- **Natives** get everything written back before the call and read back
  after.

Integer results are written as `(x)|0`, which wraps them to 32 bits as the
`Int32Array` store did. `IDX` uses `Math.imul`.

### Problems found on the way

- **The exit code was wrong** (`tests/main.cpp` and others): the startup
  code that calls `main` got locals too, and `FIN` didn't write them back.
  `FIN` now writes back like `RET`.
- **chess_rules got 4× slower** at first. The write-back of all locals was
  copied into every block's exit: `EvalWhite` grew from 43 KB of JS to
  226 KB, past the size V8 optimizes. With one write-back after the loop it
  is 58 KB.
- **A `try`/`catch` around direct calls made chess_rules 2× slower again.**
  It was there to write back locals when `SC_SUSPEND` passed through. With
  it, V8 keeps the caller's variables in a heap context, which costs on
  every recursive call (`FunctionContext[206]` in `--trace-deopt-verbose`).
  It's replaced by the `mayWait` analysis above: 18.2 s with the `catch`,
  4.35 s without it, same output.
- **A table built on every call:** the frame base was found from an array
  literal in the function's preamble, which allocated an array on each
  call. Blocks the analysis never reached (dead code) can take any offset,
  which leaves one cheap `ip===start ? 0 : N` in practice. Where a table is
  still needed, it is a constant outside the function.

## Correctness

Every step was checked the same way, against the generator before the steps
(`base`):
- **`js_check.py`**: 116 programs (`examples/tests`, the `claude/` tests and
  examples, this suite, `math/`, ...) are written with each generator and
  run under Node. Stdout and the exit code are compared, and the VM's are
  shown beside them. **All equal for every step.** The one exception is
  `claude/tests/files_js.cpp`, which counts its runs in a file. Run in fresh
  folders, it prints the same with each generator.
- **`page_check.py`**: 17 pages run in headless Chrome, and the text of the
  page's output and status is compared, plus a screenshot. **All equal**,
  except:
  - `raytrace` prints how long it took (6.40 s for base, 0.22 s for step 3);
  - the animations `lissajous` and `tetris` give different screenshots
    from run to run, with any generator;
  - `sound/filter` sometimes shows a "no microphone" message, with any
    generator.
- **`claude/tests/js_calls.cpp`** (new) goes down every call path: deep
  recursion, mutual recursion, a callee that uses up its budget, function
  pointers, `fib`, and `Wait` inside a callee. In the page, the program
  stops at `Wait` and resumes later. The VM, Node, the page (Chrome) and
  g++ print the same.
- **The game-rule tests with a fixed clock.** The engines search until a
  time limit (`Time()`), so a faster program can search deeper and choose
  other moves: under step 3, `chess_rules` once mated in a different line.
  With `SC_Time` replaced by a counter, the six tests print the same with
  all four generators.
- **The VM suite** (`examples/tests/test.py`) isn't affected: these steps
  change only the JS generator and the JS runtime.

## Speed

Node 18.19, i7-1355U. The machine was noisy during these runs (the same file
varied up to 2× from run to run), so the tables give **medians**. Seven
runs each, round robin:

    ./run.py --js -n 7 -p ... base=... s1=... s2=... s3=...

| program | base, s | step 1, s | step 2, s | step 3, s | step 1 vs base | step 2 vs base | step 3 vs base |
|---|---|---|---|---|---|---|---|
| `micro_int` | 3.565 | 1.246 | 1.249 | 0.452 | 2.86x | 2.85x | **7.89x** |
| `micro_float` | 2.182 | 1.190 | 1.187 | 0.848 | 1.83x | 1.84x | 2.57x |
| `micro_call` | 1.617 | 1.025 | 0.644 | 0.540 | 1.58x | 2.51x | 3.00x |
| `micro_array` | 1.843 | 0.829 | 0.828 | 0.532 | 2.22x | 2.23x | 3.47x |
| `dragon` | 0.946 | 1.181 | 1.286 | 1.160 | 0.80x | 0.74x | 0.82x |
| `primes` | 0.392 | 0.302 | 0.301 | 0.286 | 1.30x | 1.30x | 1.37x |
| `antiprime` | 6.880 | 3.113 | 3.119 | 1.733 | 2.21x | 2.21x | 3.97x |
| `jm_muller_fixed` | 9.345 | 3.836 | 4.039 | 4.057 | 2.44x | 2.31x | 2.30x |
| `sqrt_2_ratapprox_fixed` | 4.892 | 2.219 | 2.319 | 2.307 | 2.21x | 2.11x | 2.12x |
| `factorial_fixed` | 1.806 | 1.079 | 1.076 | 0.985 | 1.67x | 1.68x | 1.83x |
| `pi_fixed` | 1.345 | 0.744 | 0.766 | 0.746 | 1.81x | 1.76x | 1.80x |
| `fib_fixed` | 1.221 | 0.769 | 0.790 | 0.697 | 1.59x | 1.55x | 1.75x |
| `sqrt_fixed` | 0.562 | 0.395 | 0.430 | 0.427 | 1.42x | 1.31x | 1.32x |
| **geometric mean** | | | | | **1.76x** | **1.78x** | **2.24x** |

`out_music` isn't in the table: the console runtime has no
`CSound::snd_out_buf`, so it doesn't run under Node.

Against the VM on the same programs and machine: medians of five runs. The
VM builds are:
- `VM switch`: the current VM;
- `VM goto+locals`: the VM with the state in locals and computed goto, from
  [`report_vm_locals.md`](report_vm_locals.md).

Node also has a fixed startup of about 0.05 s.

| program | VM switch, s | VM goto+locals, s | JS step 3, s | JS vs VM switch | JS vs VM goto+locals |
|---|---|---|---|---|---|
| `micro_int` | 2.547 | 1.875 | 0.452 | 5.63x | 4.15x |
| `micro_float` | 1.706 | 0.991 | 0.848 | 2.01x | 1.17x |
| `micro_call` | 0.829 | 0.587 | 0.540 | 1.53x | 1.09x |
| `micro_array` | 1.466 | 0.996 | 0.532 | 2.76x | 1.87x |
| `dragon` | 0.522 | 0.405 | 1.160 | 0.45x | 0.35x |
| `primes` | 0.189 | 0.114 | 0.286 | 0.66x | 0.40x |
| `antiprime` | 4.271 | 3.063 | 1.733 | 2.46x | 1.77x |
| `jm_muller_fixed` | 8.485 | 5.248 | 4.057 | 2.09x | 1.29x |
| `sqrt_2_ratapprox_fixed` | 4.584 | 2.888 | 2.307 | 1.99x | 1.25x |
| `factorial_fixed` | 1.222 | 0.841 | 0.985 | 1.24x | 0.85x |
| `pi_fixed` | 1.094 | 0.689 | 0.746 | 1.47x | 0.92x |
| `fib_fixed` | 0.791 | 0.530 | 0.697 | 1.13x | 0.76x |
| `sqrt_fixed` | 0.358 | 0.230 | 0.427 | 0.84x | 0.54x |
| **geometric mean** | | | | **1.53x** | **1.02x** |

Before these steps the JS was 0.68× the current VM (slower). Now it is 1.53×
faster than the current VM, and level with the VM that has the state in
locals and computed goto. The JS loses on short programs (`dragon`,
`primes`, `sqrt_fixed`), where V8's warm-up and Node's startup count.

The game-rule tests of `claude/tests`, with the clock replaced by a counter
(see "Correctness"), medians of three runs:

| program | base, s | step 1, s | step 2, s | step 3, s | step 1 vs base | step 2 vs base | step 3 vs base |
|---|---|---|---|---|---|---|---|
| `chess_rules` | 18.38 | 10.80 | 9.80 | 6.52 | 1.70x | 1.88x | **2.82x** |
| `checkers_rules` | 4.04 | 2.34 | 2.41 | 1.64 | 1.73x | 1.68x | **2.47x** |
| `reversi_rules` | 26.65 | 13.99 | 12.98 | 8.25 | 1.90x | 2.05x | **3.23x** |
| `go_rules` | 6.79 | 3.82 | 3.33 | 2.47 | 1.78x | 2.04x | **2.75x** |
| `gomoku_rules` | 1.21 | 0.84 | 0.68 | 0.55 | 1.44x | 1.78x | **2.19x** |
| `morris_rules` | 5.97 | 4.07 | 3.66 | 2.17 | 1.47x | 1.63x | **2.75x** |

What the numbers show:
- **Step 1 gives most of the gain** on everything with loops: about 1.8×.
- **Step 2 helps calls only:** `micro_call` 1.58× → 2.51×, and the game
  engines a little. Elsewhere it changes nothing.
- **Step 3 helps every loop** whose variables are plain `int`s and
  `double`s: `micro_int` 7.9×, `antiprime` 4×, the game engines a further
  1.3–1.7×.
- **The fixed-point programs (`*_fixed`) gain nothing from step 3.** Their
  numbers are a struct (`fixed.h`), passed and returned by value and
  copied with `MOV n`, so its words stay in memory.
- **`dragon` is slower than base with every step** (0.74–0.82×). It runs
  for one second, in phases one after another inside one big function
  (`dragon()`: clear the image, draw, find the maximum, print). Each phase
  reaches code V8 hasn't seen run, so V8 deoptimizes the whole function and
  compiles it again. `--trace-deopt` shows "Insufficient type feedback",
  several times per phase; with one function per block (base), each block
  is compiled once. This is a fixed cost of a few tenths of a second, which
  only matters for short programs.

## Next steps

In order of what they would bring:

1. **Struct words as locals.** This is what the fixed-point programs and
   anything with small structs need. A struct copy (`MOV n`) between two
   frame slots could be split into word moves when both sides are known,
   and then the words could become locals like any other.
2. **Less write-back around natives.** Today every local is written back
   before a native and read back after it, though a native sees only its
   arguments and what pointers reach. Hot loops calling `sqrt` or `Sin` pay
   for every local of the function.
3. **Real loops instead of the `switch`** (step 4 of
   `report_js_backend.md`). With the locals, V8 already runs the
   `switch` loop well (`micro_int` takes 4.5 ns per iteration of 9 VM
   instructions). Real loops would remove the `ip` dispatch on each back
   edge, which is perhaps another 1.2–1.5× on tight loops, and are the most
   work.
4. **Short programs' warm-up** (`dragon`): splitting a very long function
   with several loops one after another into smaller JS functions would
   reduce the recompiling. It's worth doing only if short programs matter.

Not done:
- `DoJS` still starts a block at instruction 10 for no reason
  (`jdest.push_back(10)`). It splits whatever function holds that
  instruction; with locals that costs nothing noticeable.

## Reproducing

Build Scinc from each version of the source, each in its own folder with
`ScincCRT0.js` and `ScincCRT0.html` next to it. Then, on a copy of the
examples (the programs write files into their folders):

    ./js_check.py -j 4 --out /tmp/jsc base=.../Scinc new=.../Scinc FILE.cpp ...
    ./page_check.py --out /tmp/pg base=.../Scinc new=.../Scinc FILE.cpp ...
    ./run.py --js -n 7 base=.../Scinc new=.../Scinc

`js_check.py` and `page_check.py` describe their options in their headers.
To compare the game-rule tests, replace this line in the generated `.js`:

    function SC_Time(){PutFloat(reg_sp-8, performance.now()/1000);}

with:

    var SC_tc=0;function SC_Time(){PutFloat(reg_sp-8, (SC_tc++)*0.0002);}
