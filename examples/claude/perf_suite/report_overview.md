# Scinc speed overview: VM, JS, libtcc, gcc and g++ (2026-12-07)

How fast the same programs run in each way Scinc can run them, against the
same source compiled by g++, and the problems known at this date.

## How it was measured

- **Programs:** the 18 programs of this suite that g++ can build
  (`out_music` needs Scinc's sound natives). The `fixed` programs need
  `-include stdio.h` for g++: `fixed_digistream.h` uses `printf` without
  including it.
- **Scinc build:** the working tree of 2026-12-07 (after commit `77aa670`,
  with the uncommitted C backend, stack words as C locals and the condition
  fix), built with `build_opt.sh`: g++-11, computed goto, libtcc.
- **Ways of running:**

  | column | command | what the time includes |
  |---|---|---|
  | VM | `Scinc prog.cpp` | Scinc compiling the program, then the VM |
  | JS | `node prog.cpp.js` (from `Scinc -js`) | Node starting, then the program; not generating the JS |
  | libtcc | `Scinc -native prog.cpp` | Scinc compiling, the C written and compiled in memory by libtcc, then the program |
  | gcc | `Scinc -native-gcc prog.cpp` | as libtcc, but the C compiled by `gcc -O2` (about 0.6 s for the `fixed` programs) |
  | g++ | `g++ -O2 prog.cpp`, then `./prog` | the program only, not compiling it |

- Best of 3 runs each, one at a time, with a 4 GB memory cap and no display.
  Raw times: `report_overview.json`.

So the g++ column starts at no cost and the others don't. On the short
`fixed` programs (g++ 0.02–0.03 s), most of the gap is Scinc's startup.

## Results

Speed against the VM, geometric mean over the 11 programs that take more than
0.2 s in the VM:

| | against the VM |
|---|---|
| VM | 1.0× |
| JS (Node) | 1.0× |
| `-native-gcc` | 2.2× |
| `-native` (libtcc) | 2.4× |
| g++ `-O2` on the same source | 12× |

Per program, against the VM:

| program | libtcc | JS | gcc | g++ |
|---|---|---|---|---|
| `micro_int` | 6.2× | 2.7× | 9.0× | 15× |
| `micro_array` | 5.9× | 1.5× | 8.4× | 23× |
| `micro_float` | 1.2× | 1.6× | 3.5× | 2.6×* |
| `micro_call` | 1.0× | 0.8× | 1.3× | 23× |
| `antiprime` | 2.4× | 1.2× | 4.6× | 5.6× |
| `jm_muller_fixed` | 3.1× | 1.1× | 3.5× | 15× |
| `sqrt_2_ratapprox_fixed` | 2.9× | 1.0× | 2.2× | 14× |
| `pi_fixed` | 2.5× | 1.0× | 0.8× | 17× |
| `fib_fixed` | 2.1× | 0.6× | 0.6× | 22× |
| `factorial_fixed` | 1.9× | 0.7× | 0.9× | 24× |
| `dragon` | 1.3× | 0.3× | 1.0× | 5.2× |

\* g++ computes in a 4-byte `float`; in Scinc every `float` is a double.

Times in seconds; "same as g++" says whether the output matches g++'s (all
four Scinc ways print the same as each other in every program):

| program | VM | JS | libtcc | gcc | g++ | same as g++ |
|---|---|---|---|---|---|---|
| `antiprime` | 2.153 | 1.792 | 0.914 | 0.466 | 0.387 | yes |
| `dragon` | 0.373 | 1.101 | 0.283 | 0.373 | 0.072 | no |
| `factorial_fixed` | 0.697 | 0.938 | 0.361 | 0.743 | 0.030 | yes |
| `fib_fixed` | 0.440 | 0.680 | 0.210 | 0.691 | 0.020 | yes |
| `jm_muller_fixed` | 3.953 | 3.647 | 1.262 | 1.120 | 0.271 | yes |
| `micro_array` | 0.817 | 0.562 | 0.139 | 0.097 | 0.035 | yes |
| `micro_call` | 0.461 | 0.548 | 0.459 | 0.346 | 0.020 | yes |
| `micro_float` | 0.793 | 0.490 | 0.654 | 0.229 | 0.304 | no |
| `micro_int` | 1.239 | 0.467 | 0.199 | 0.138 | 0.081 | yes |
| `pi_c` | 0.014 | 0.222 | 0.010 | 0.078 | 0.005 | yes |
| `pi_fixed` | 0.538 | 0.566 | 0.211 | 0.670 | 0.032 | yes |
| `pi_naive` | 0.004 | 0.148 | 0.006 | 0.079 | 0.002 | no |
| `primes` | 0.098 | 0.258 | 0.061 | 0.102 | 0.023 | yes |
| `primes_modulo` | 0.005 | 0.184 | 0.006 | 0.073 | 0.003 | yes |
| `sierpinski` | 0.004 | 0.149 | 0.006 | 0.081 | 0.002 | yes |
| `simple_fractal` | 0.005 | 0.200 | 0.007 | 0.081 | 0.002 | yes |
| `sqrt_2_ratapprox_fixed` | 2.015 | 2.029 | 0.690 | 0.905 | 0.141 | yes |
| `sqrt_fixed` | 0.181 | 0.402 | 0.078 | 0.638 | 0.014 | yes |

## What the numbers say

- **libtcc** is the fastest way to run Scinc that needs no external tools.
  It is 2.5–4× behind g++ on loops, and much further behind on calls
  (`micro_call`), because g++ inlines small functions and TinyCC doesn't
  optimize.
- **gcc** wins on long programs, but its compile time makes it lose on
  short ones.
- **JS** is now level with the VM. It was 1.5× the VM before the VM work of
  2026-12-05 to 12-06 (computed goto, the peephole steps, constants inside
  instructions). It still wins on tight loops, and loses on short programs,
  where Node's startup and warm-up count most.
- **Output:** three programs differ from g++, for known reasons.
  `micro_float` and `pi_naive` use `float`, which is 8 bytes in Scinc.
  `dragon` has one pixel value off by 1 (216 against 217), most likely
  from Scinc being built with `-ffast-math`.

## Known problems at this date

All are described in `scinc-lang/INTERPRETER_RECOMMENDATIONS.md`; the
numbers in brackets are its sections. The current list is kept in
`scinc-lang/TODOFIX.md`.

**Wrong results with no message:**
1. ~~`printf` and `fprintf` treat backslashes in their output as escapes~~
   (2.15). Found while writing this report, and fixed the same day
   (test: `claude/tests/printf_backslash.cpp`):

   | code | g++ | Scinc VM and `-native` |
   |---|---|---|
   | `printf("back\\slash\n")` | `back\slash` | `backslash` |
   | `printf("%s\n", "c:\\dir/file")` | `c:\dir/file` | `c:dir/file` |
   | `printf("x\\ny\n")` | `x\ny` | `x`, then `y` on the next line |

   The string itself is right, so `puts`, `snprintf` and JS print
   correctly. The cause was `str=UnEscape(str);` on the formatted text, in
   `Scrip.h` (`printf`) and `Scinc.cpp` (`fprintf`).
2. ~~`?:` with a function call in a branch ends the program silently~~
   (2.2). Fixed the same day, with calls in initializer lists (test:
   `claude/tests/cond_call.cpp`).
3. ~~A pointer member of a struct-array element doesn't write through~~
   (2.3). Fixed the same day (test: `claude/tests/ptr_member_store.cpp`).
4. ~~Duplicate string literals in global initialisers point at the wrong
   text~~ (2.4). Fixed the same day (test: `claude/tests/dup_strings.cpp`).
5. ~~Globals aren't zeroed; memory starts filled with 0x12~~ (2.6).
   Fixed on 2026-12-07.
6. ~~Preprocessor: a nested `#ifdef` inside a skipped block~~ (2.7).
   Already fixed on 2026-12-06 (`df04b0f`).
7. ~~With `-noopt`, `?:` of two array elements can write through a stale
   pointer~~ (2.11). `-noopt` was removed on 2026-12-07.
8. Some float literals are one bit off from C, mostly those with an
   exponent (2.12).
9. Numbers below about 2.2e-308 become 0, because Scinc is built with
   `-ffast-math` (2.14).
10. `float` is 8 bytes, so results differ from g++'s `float` (the
    `sizeof` test).

**Missing or refused:**
- comma declarations, `const int` array sizes, `unsigned` and 64-bit
  integers, `long`, `enum`, `do…while`, `static` locals, constructors,
  2D arrays, `char**`;
- several type conversions;
- stdlib gaps (`strlen`, `rand`, `abs`, `floor`, `atoi`, `strcmp` and
  others);
- `!` on a `char`: "! operates only on bool/int values" (2.5).

**Tooling:**
- Compile errors and silent stops exit with status 0.
- `-asm` also runs the program, and `-asm -stdout asters.cpp` segfaults.
- `-cnt` reports 0 instructions, except in `Scinc_prof`.
- `-jit` does nothing.
- `graphic/fract` segfaults without a display. (`hat_tiling` crashed too;
  that was item 3, fixed the same day.)

**JS and native code:**
- `out_music` can't run under Node: `snd_out` is missing there.
- The debugger, `-cnt` and `-hot` don't work with `-native`.
- The Windows and macOS build scripts don't build `-native` with libtcc.
  (Since 2026-12-07 libtcc is a separate `libtcc.so` next to Scinc, loaded
  at run time, which keeps TinyCC's LGPL licence simple.)

**Regression suite** (`examples/tests`): 75 pass, 5 fail:
- `macro`: a stray "Replacement is zero" line;
- `seqpoint`: C leaves the evaluation order unspecified;
- `sizeof`: `float` is 8 bytes;
- `bignum` and `comp_asgn`: they expect g++'s 4-byte `float` results,
  which matched Scinc's old 32-bit literal rounding by accident.
