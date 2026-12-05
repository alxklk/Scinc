# VM state in local variables (2026-12-05)

**Result:** keeping the VM's instruction pointer, segment registers and
memory base in local variables of `CInterpreter::Step` makes Scinc programs
**1.22× faster** with the default switch dispatch and **1.37× faster** with
computed-goto dispatch (geometric means over 14 programs). Computed goto
with locals is **1.47×** faster than the current build. All programs print
the same output with all four builds.

## The change

`Step` (`scinc-lang/Interpret.h`) runs VM instructions until one needs the
outside world (a native call, `FIN`, an interrupt). Before the change every
handler worked on class members:

- `ip`, the instruction pointer (an index into `c` in the switch build, a
  pointer in the goto build);
- `segs[6]`, the segment registers (stack pointer, `this`, globals, the
  scratch address registers), read for every operand;
- `mem`, a `std::vector<unsigned char>` whose buffer pointer is read for
  every memory access;
- `c`, the code vector (switch build).

A store into VM memory through a `char` pointer (`memcpy`, `MOV1`, the
float and char helpers) may, as far as the compiler knows, change any of
these members, so it has to load them from memory again after the store,
and write `ip` back each time it changes.

Now `Step` starts with local copies:

```cpp
auto ip=this->ip;
VM_REG_TYPE segs[6];  memcpy(segs, this->segs, sizeof(segs));
unsigned char* const mem=this->mem.data();
const SCMD* const c=this->c.data();          // switch build only
```

The handlers' macros (`DST`, `SR0`, `LEA`, `GetInt`, `NEXT` ...) pick
these up by name, so the handlers did not change. Every `return` in `Step`
became `VM_RETURN(x)`, which writes `ip` and `segs` back first. In release
builds `GetFloat`, `PutFloat`, `GetChar` and `PutChar` inside `Step` are
macros on the local `mem` (the member functions read `this->mem`); with
`SCINC_DEBUG` the member functions, with their checks, are still used.

This is safe because nothing called from inside `Step` reads `ip` or `segs`
or resizes `mem`: native functions run after `Step` returns
`SR_CALL_NATIVE`, and they and `Call()` see the written-back state. The
diff adds 51 lines and removes 10, all in `Interpret.h`.

## Builds compared

All four from the same source (`17db409` plus this change or without it),
with the flags of `buildscripts/build_opt.sh`: g++ 13.3,
`-O2 -ffast-math -fno-exceptions -funroll-loops`, `GUI_ENABLED`, no
`SCINC_DEBUG`.

| Name | Dispatch | Locals |
|---|---|---|
| switch | `switch(c[ip].cmd)` in a loop (the current default) | no |
| switch+locals | the same | yes |
| goto | `goto *dispatch[ip->cmd]` (`-DUSE_DISPATCH`) | no |
| goto+locals | the same | yes |

Machine: 13th Gen Intel Core i7-1355U, Linux, with other programs running
(load average about 1). Each program ran 5 times with each build, the
builds taking turns. The tables give the **best** time, which is the least
disturbed by the rest of the machine; the median is in parentheses.

## Results

Wall time in seconds, best (median) of 5. Speedup is the best time of
`switch` divided by the best time of the build.

| Program | switch | switch+locals | goto | goto+locals | switch+locals | goto | goto+locals |
|---|---|---|---|---|---|---|---|
| `micro_int` | 2.078 (2.611) | 2.085 (2.284) | 2.099 (2.190) | 1.874 (1.875) | 1.00× | 0.99× | 1.11× |
| `micro_float` | 1.669 (1.706) | 0.951 (1.077) | 1.589 (1.594) | 0.799 (0.991) | 1.75× | 1.05× | 2.09× |
| `micro_call` | 0.783 (0.817) | 0.730 (0.731) | 0.607 (0.739) | 0.518 (0.593) | 1.07× | 1.29× | 1.51× |
| `micro_array` | 1.390 (1.478) | 1.302 (1.302) | 1.217 (1.253) | 0.931 (0.998) | 1.07× | 1.14× | 1.49× |
| `out_music` | 7.836 (7.967) | 5.828 (5.876) | 7.538 (7.575) | 5.443 (5.474) | 1.34× | 1.04× | 1.44× |
| `dragon` | 0.519 (0.527) | 0.453 (0.456) | 0.495 (0.502) | 0.402 (0.402) | 1.15× | 1.05× | 1.29× |
| `primes` | 0.176 (0.181) | 0.140 (0.140) | 0.156 (0.171) | 0.114 (0.114) | 1.26× | 1.13× | 1.55× |
| `antiprime` | 3.914 (4.302) | 3.330 (3.332) | 3.311 (3.615) | 2.962 (3.113) | 1.18× | 1.18× | 1.32× |
| `jm_muller_fixed` | 7.765 (8.446) | 6.416 (6.421) | 7.724 (8.386) | 5.256 (5.466) | 1.21× | 1.01× | 1.48× |
| `sqrt_2_ratapprox_fixed` | 4.177 (4.587) | 3.121 (3.467) | 4.151 (4.624) | 2.723 (2.880) | 1.34× | 1.01× | 1.53× |
| `factorial_fixed` | 1.174 (1.198) | 1.005 (1.006) | 1.109 (1.158) | 0.835 (0.841) | 1.17× | 1.06× | 1.41× |
| `pi_fixed` | 1.069 (1.088) | 0.829 (0.830) | 1.095 (1.107) | 0.686 (0.700) | 1.29× | 0.98× | 1.56× |
| `fib_fixed` | 0.776 (0.805) | 0.654 (0.655) | 0.708 (0.738) | 0.524 (0.528) | 1.19× | 1.10× | 1.48× |
| `sqrt_fixed` | 0.356 (0.356) | 0.275 (0.276) | 0.327 (0.339) | 0.229 (0.230) | 1.29× | 1.09× | 1.55× |

Programs that are mostly startup (under 25 ms); they show the start isn't
slower, nothing about the VM:

| Program | switch | switch+locals | goto | goto+locals |
|---|---|---|---|---|
| `pi_c` | 0.023 | 0.018 | 0.018 | 0.016 |
| `primes_modulo` | 0.005 | 0.005 | 0.005 | 0.005 |
| `simple_fractal` | 0.005 | 0.005 | 0.005 | 0.004 |
| `sierpinski` | 0.003 | 0.003 | 0.003 | 0.003 |
| `pi_naive` | 0.003 | 0.003 | 0.003 | 0.003 |

### Summary

Geometric mean of the speedups of the 14 programs above 0.1 s:

| | over switch | over goto |
|---|---|---|
| switch+locals | **1.22×** | 1.14× |
| goto | 1.08× | 1.00× |
| goto+locals | **1.47×** | **1.37×** |

Split by kind, over switch:

| | 4 micro-benchmarks | 10 real programs |
|---|---|---|
| switch+locals | 1.19× | 1.24× |
| goto | 1.11× | 1.06× |
| goto+locals | 1.51× | 1.46× |

The raw times are in `report_vm_locals.json`.

## What the numbers say

- **Locals help everywhere.** No program got slower, and the gain is larger
  in real programs than in the micro-benchmarks.
- **Float code gains most** (`micro_float` 1.75×, `out_music` 1.34×, the
  fixed-point programs 1.2–1.3× with switch). The float helpers copy with
  `memcpy`, a `char` access, after which the compiler had to reload every
  member; integer handlers store through `int*`, which the compiler may
  assume does not change a pointer member. This is probably why
  `micro_int`, which is pure integer code, gains nothing with switch
  dispatch.
- **The two changes add up.** Computed goto alone gives only 1.08×, but
  1.37× once the state is in locals: with members, every handler spent
  its time reloading them, whichever way it was reached.
- **Still about 2 ns per VM instruction.** `micro_int` runs 9 VM
  instructions per iteration: 2.3 ns per instruction with switch, 2.1 ns
  with goto+locals. Native code does the whole iteration in well under
  1 ns. Most of the rest is decoding operands (`segs[seg]+offset` per
  operand) and the number of instructions (two of the nine are dead
  `MOV4`s); see `INTERPRETER_RECOMMENDATIONS.md` §6 and the next steps.

## Checks

- `examples/tests/test.py` (the g++-compared regression suite) with all
  four builds: 77 OK, 3 failed, the known three (`macro`, `seqpoint`,
  `sizeof`), the same with each build.
- `run.py` compares output across builds: every program printed the same
  bytes with all four (for `out_music` also the same `out.raw`), with exit
  code 0.
- The `SCINC_DEBUG` build (as `CMakeLists.txt` builds it) compiles, and
  prints the same as the release build for `primes_modulo`, `dragon` and
  `fib_fixed`.
- `games/Tetris/tetris.cpp`, `asteroids/asters.cpp`, `sound/filter.cpp`
  and `graphic/fract.cpp` ran for 8 s each under Xvfb with switch,
  switch+locals and goto+locals without a crash (natives calling back into
  the VM go through `Call()` and `Step`). Their output was not compared.
- No new compiler warnings (14 before and after, all elsewhere).

## Next steps

1. Build with `USE_DISPATCH` (computed goto) by default: with locals it adds
   1.2× on top. It is commented out in `CMakeLists.txt` and
   `buildscripts/build_opt.sh`. Compilers without computed goto (MSVC)
   would still use the switch.
2. Translate the code at load time into pre-decoded instructions: stack
   operands as offsets from a local `sp`, globals as absolute addresses,
   constants as immediates, with handlers specialised by operand kind.
   Expected about 1.5× more.
3. In the compiler: drop dead moves, fold compare-and-branch pairs
   (`LS` + `JMPZ`), put small constants in instructions.

Run `./run.py` with the old and the new build after each step.
