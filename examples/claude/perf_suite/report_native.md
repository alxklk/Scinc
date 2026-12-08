# Native code through C: libtcc and gcc (2026-12-06)

**Result:** `Scinc -native` translates the VM code to C and compiles it in
memory with libtcc (TinyCC); `-native-gcc` compiles the same C with
`gcc -O2`. Over the 19 suite programs, libtcc is **1.53×** faster than the
VM (**1.90×** over the 12 longer than 0.2 s), gcc **2.08×** over the long
ones. All 118 checked programs print the same as with the VM, and window
programs work, event callbacks included.

## How it works

```
prog.cpp → compiler → VM code → CGen.h → C text → libtcc, in memory → run
```

- **`CGen.h`** writes one C function per Scinc function (`fn<address>`).
  A VM jump is a `goto`, `CALL` a C call, `RET` a `return`, `SWITCH` a C
  `switch`. Each instruction does what its handler in `Interpret.h` does, on
  the VM's own memory.
- **VM registers** (`sp`, `this`, `sa0`–`sa2`) and the memory pointer are
  locals of each C function; stack operands are read through a frame pointer
  `fp=m+sp`. They are written back to the VM before calls, natives, `INT`,
  `FIN` and `RET`, and read again after calls and natives. So natives see the
  VM exactly as when the VM calls them, and a native may resize the memory.
- **`ScincNative.h`** compiles the C (libtcc with `-nostdlib`: the code gets
  `memcpy`, `memset` and the host functions from Scinc, nothing else), then
  runs `$init$` as the VM's run loop would. `FIN` leaves through `longjmp`.
  Function pointers (`ICALL`) go through a table indexed by code address.
- **Window programs:** their natives (`Poll`, `GetScincEvent`, `Present`)
  let the window system deliver events, as with the VM. The event callback
  (`SetEventCallback`, also set by `ws.h`) is called by `EventHandler`
  directly as compiled C, through `g.nativeCall`.
- **Fallback:** if a program can't be translated, or libtcc isn't built in,
  the VM runs it, with a message on stderr.
- **Options:** `-native` (libtcc), `-native-gcc` (gcc into a shared object,
  loaded with `dlopen`; needs gcc at run time), `-native-c` (writes
  `<file>.c` and runs the VM).

## Timings

One `build_opt.sh` build (g++-11, computed goto, libtcc), `./run.py -n 5`,
ratios of medians; raw times in `report_native.json`. Times include
compilation: about 1 ms for libtcc, 70–600 ms for gcc.

| program | VM, s | tcc, s | gcc, s | tcc vs VM | gcc vs VM |
|---|---|---|---|---|---|
| `micro_int` | 1.248 | 0.353 | 0.137 | 3.53× | 9.11× |
| `micro_float` | 0.792 | 0.767 | 0.444 | 1.03× | 1.78× |
| `micro_call` | 0.495 | 0.420 | 0.347 | 1.18× | 1.43× |
| `micro_array` | 0.830 | 0.266 | 0.110 | 3.12× | 7.54× |
| `out_music` | 5.284 | 4.822 | 2.492 | 1.10× | 2.12× |
| `dragon` | 0.375 | 0.306 | 0.414 | 1.23× | 0.91× |
| `primes` | 0.096 | 0.061 | 0.101 | 1.58× | 0.95× |
| `primes_modulo` | 0.004 | 0.005 | 0.070 | 0.86× | 0.06× |
| `antiprime` | 2.235 | 1.006 | 0.464 | 2.22× | 4.82× |
| `jm_muller_fixed` | 4.162 | 1.626 | 1.134 | 2.56× | 3.67× |
| `sqrt_2_ratapprox_fixed` | 2.252 | 0.918 | 0.932 | 2.45× | 2.42× |
| `factorial_fixed` | 0.714 | 0.393 | 0.755 | 1.82× | 0.95× |
| `pi_fixed` | 0.536 | 0.228 | 0.685 | 2.35× | 0.78× |
| `fib_fixed` | 0.445 | 0.219 | 0.701 | 2.03× | 0.63× |
| `sqrt_fixed` | 0.182 | 0.079 | 0.639 | 2.30× | 0.28× |
| `pi_c` | 0.014 | 0.009 | 0.076 | 1.47× | 0.18× |
| `simple_fractal` | 0.004 | 0.006 | 0.075 | 0.75× | 0.06× |
| `sierpinski` | 0.003 | 0.005 | 0.076 | 0.64× | 0.04× |
| `pi_naive` | 0.003 | 0.005 | 0.075 | 0.65× | 0.04× |

Geometric means:

| | all 19 | 12 longer than 0.2 s |
|---|---|---|
| libtcc vs VM | 1.53× | 1.90× |
| gcc vs VM | 0.72× | 2.08× |

- **Integer loops** gain most: `micro_int` 3.2× with libtcc, 8.2× with gcc;
  `antiprime`, the fixed-point programs 2.2–2.6× with libtcc.
- **Float code gains little with libtcc:** `micro_float` 1.03×,
  `out_music` 1.10×. Its loop is a chain of dependent float operations whose
  intermediate results go through memory; TinyCC keeps every value in memory,
  so it waits on the same store-and-reload latency as the VM. gcc keeps more
  in registers (1.79×, 2.10×).
- **Short programs:** gcc's compile time (70 ms and more) outweighs the run;
  libtcc's millisecond doesn't, but programs under 10 ms don't gain either.
- **Stack slots as C locals:** done 2026-12-07, see below.

## Checks

- **Output, 118 programs** (the 117 of `js_check.py` and `const_operands`):
  VM, `-native` and `-native-gcc` print the same and return the same exit
  code. None falls back to the VM.
- **Regression suite** with `-native`: 75 pass, the same five fail as with
  the VM (`macro`, `seqpoint`, `sizeof`, and `bignum`, `comp_asgn` from the
  float-literal fix).
- **Window programs**, 8 s each in a virtual display (Xvfb), VM and
  `-native`: Tetris, Pac, 2048, Game of Life, Pool, asteroids, `fract`,
  `doiley`, `circles`, `soft_fill`, `sound/filter` run without errors;
  `graphic/hat_tiling` crashes the same way with the VM (exit 139); the cause
  was the lost pointer store fixed on 2026-12-07 (`claude/tests/ptr_member_store.cpp`).
  Screenshots at 6 s are pixel-identical for the static ones (`fract`,
  `circles`, `soft_fill`, `filter`, Game of Life); animated ones differ, as
  their frame depends on timing.
- **Event callbacks:** `claude/tests/native_events.cpp`, typed into with
  `xdotool` (`native_events.sh`): VM, `-native` and `-native-gcc` all
  receive `scinc` through the callback.

## Not done

- The debugger, `-cnt` and the profile build count VM instructions: with
  `-native` they see none.
- `-hot` (hot reload) with `-native`: the program runs once.
- Windows and macOS builds: only `build_opt.sh` (Linux) builds `-native`
  with libtcc. Since 2026-12-07 libtcc is no longer linked into Scinc but
  loaded at run time from `libtcc.so` next to the executable, so users can
  replace it, as TinyCC's licence (LGPL 2.1) asks.

## Stack words as C locals (2026-12-07)

A stack word used only as one aligned int, or only as one double, is now a
C local (`int iN`, `double dN`) instead of a memory access through the frame
pointer. `JSAnalyzeFrame` (`JSGen.h`) chooses them, the analysis the JS
backend uses; it now also knows the opcodes with a constant inside. Words
whose address is taken, arrays, char bytes and words copied as raw bytes
stay in memory. Locals go to memory before calls, natives, `RET`, `INT` and
`FIN`, and are read again after calls and natives; for a direct call only
the words the callee can reach (from its lowest offset up). At function
entry only the arguments and result are read. If an instruction has a stack
operand the analysis doesn't list, the function keeps all its words in
memory. `SCINC_C_NOLOCALS=1` turns the locals off.

Same build, 5 runs, medians in seconds; raw times in
`report_native_locals.json`:

| program | VM, s | tcc memory | tcc locals | gcc memory | gcc locals | tcc gain | gcc gain |
|---|---|---|---|---|---|---|---|
| `micro_int` | 1.248 | 0.354 | 0.198 | 0.136 | 0.138 | 1.78× | 0.99× |
| `micro_float` | 0.791 | 0.794 | 0.653 | 0.444 | 0.230 | 1.22× | 1.93× |
| `micro_call` | 0.499 | 0.449 | 0.462 | 0.347 | 0.345 | 0.97× | 1.01× |
| `micro_array` | 0.830 | 0.268 | 0.140 | 0.111 | 0.096 | 1.92× | 1.15× |
| `out_music` | 5.273 | 4.849 | 4.969 | 2.501 | 2.496 | 0.98× | 1.00× |
| `dragon` | 0.374 | 0.302 | 0.281 | 0.409 | 0.409 | 1.08× | 1.00× |
| `primes` | 0.097 | 0.061 | 0.061 | 0.094 | 0.101 | 1.00× | 0.94× |
| `primes_modulo` | 0.004 | 0.005 | 0.005 | 0.070 | 0.073 | 0.96× | 0.96× |
| `antiprime` | 2.230 | 0.934 | 0.930 | 0.472 | 0.465 | 1.00× | 1.01× |
| `jm_muller_fixed` | 4.166 | 1.665 | 1.582 | 1.149 | 1.143 | 1.05× | 1.01× |
| `sqrt_2_ratapprox_fixed` | 2.251 | 0.904 | 0.840 | 0.924 | 0.939 | 1.08× | 0.98× |
| `factorial_fixed` | 0.697 | 0.394 | 0.361 | 0.756 | 0.742 | 1.09× | 1.02× |
| `pi_fixed` | 0.538 | 0.232 | 0.210 | 0.674 | 0.671 | 1.11× | 1.01× |
| `fib_fixed` | 0.440 | 0.231 | 0.210 | 0.696 | 0.691 | 1.10× | 1.01× |
| `sqrt_fixed` | 0.181 | 0.081 | 0.077 | 0.641 | 0.638 | 1.05× | 1.00× |
| `pi_c` | 0.015 | 0.010 | 0.009 | 0.076 | 0.076 | 1.05× | 0.99× |
| `simple_fractal` | 0.004 | 0.006 | 0.006 | 0.075 | 0.079 | 0.94× | 0.96× |
| `sierpinski` | 0.003 | 0.005 | 0.005 | 0.075 | 0.082 | 0.98× | 0.92× |
| `pi_naive` | 0.003 | 0.004 | 0.005 | 0.076 | 0.076 | 0.91× | 1.00× |

Geometric means over the 12 programs longer than 0.2 s:

| | locals vs memory | vs VM, memory | vs VM, locals |
|---|---|---|---|
| libtcc (`-native`) | 1.17× | 1.88× | **2.19×** |
| gcc (`-native-gcc`) | 1.07× | 2.08× | **2.23×** |

- **Tight loops on locals gain most:** with libtcc `micro_int` 1.78×,
  `micro_array` 1.92×, `micro_float` 1.22×; with gcc `micro_float` 1.93×
  (its chain of dependent float operations now stays in registers),
  `micro_array` 1.15×. gcc already handled `micro_int` well through memory.
- **Most real programs gain little:** their hot data is in globals, arrays
  and structs, which stay in memory. The fixed-point programs gain 5–11% with
  libtcc; `out_music` and `antiprime` stay the same.
- **Calls:** about level (`micro_call` 0.97× with libtcc): arguments are
  written to memory before the call and read by the callee, as before, plus
  a copy into the local.

Checks:

- 118 programs plus the two new tests: the VM, `-native` and `-native-gcc`
  print the same, none falls back to the VM.
- Regression suite: 75 pass with the VM and with `-native`, the same five
  known failures.
- `claude/tests/native_locals.cpp`: g++, the VM, both compilers with and
  without locals, and Node print the same.
- `claude/tests/native_events.sh`: event callbacks still arrive.

Writing `native_locals.cpp` found a compiler bug, fixed in the same change:
`if`/`while`/`for` conditions that are a `double` or a `char` were tested as
a 4-byte int (`if(0.5)` false; `while(s[n])` past the `'\0'`). See
`claude/tests/cond_types.md` and `INTERPRETER_RECOMMENDATIONS.md` §2.13.
