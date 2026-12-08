# Computed-goto dispatch made the default (2026-12-05)

**Result:** building the VM with `USE_DISPATCH` (computed goto) makes the
suite **1.16× faster** than the switch build (geometric mean of 19
programs; 1.18× over the 13 programs that run longer than 0.2 s). Every
program got faster or stayed the same, and all printed the same output.

This is step 1 of the next steps in [`report_vm_locals.md`](report_vm_locals.md).
The VM state in locals measured there is already in `Interpret.h`, so the
switch build here is that report's "switch+locals" and the goto build is
its "goto+locals".

## The change

`Interpret.h` already has both dispatch forms. `USE_DISPATCH` selects a
table of label addresses (`goto *table[op]`) jumped to at the end of each
handler, in place of one `switch` at the top of the loop. Each handler then
has its own indirect jump, which the branch predictor can learn
separately. It was commented out in the build files; now it's on:

- `buildscripts/build_opt.sh`: `export DEFS="$DEFS -DUSE_DISPATCH"`.
- `CMakeLists.txt`: `add_compile_definitions(USE_DISPATCH)` inside
  `if(NOT MSVC)`, because MSVC has no computed goto. MSVC builds keep the
  switch.

The other scripts in `buildscripts/` (`build_gcc.bat`, `buildMAC.sh`,
`build_mingw_cross.sh`, ...) still name old files (`scrip.cpp`, `../src`)
and were left as they are. `build_mingw_cross.sh` has a commented-out
`-DUSE_GOTO`, an older name of the macro; it does nothing now.

## Builds compared

Both from the same committed source (HEAD `a470200`), with the flags of
`build_opt.sh` (`-O2 -ffast-math -fno-exceptions -funroll-loops`), g++ 13.3,
on an i7-1355U:

| build | defines |
|---|---|
| switch | `-DGUI_ENABLED` |
| goto | `-DGUI_ENABLED -DUSE_DISPATCH` |

## Results

`./run.py -n 7 switch=... goto=...`, best and median of 7 runs, in turn.
`micro_int` was timed again with 11 runs (second table): in the first run
one switch time of 1.44 s was far from all others (median 2.29 s), while
the regression suite was running at the same time.

| program | switch best (median), s | goto best (median), s | goto vs switch | same output |
|---|---|---|---|---|
| `micro_int` | 1.443 (2.288) | 1.756 (1.874) | (0.82×, see below) | yes |
| `micro_float` | 1.076 (1.077) | 0.989 (0.989) | 1.09× | yes |
| `micro_call` | 0.730 (0.731) | 0.590 (0.593) | 1.24× | yes |
| `micro_array` | 1.302 (1.305) | 0.991 (0.992) | 1.31× | yes |
| `out_music` | 5.792 (5.837) | 5.255 (5.413) | 1.10× | yes |
| `dragon` | 0.450 (0.454) | 0.398 (0.402) | 1.13× | yes |
| `primes` | 0.140 (0.140) | 0.113 (0.114) | 1.23× | yes |
| `primes_modulo` | 0.004 (0.005) | 0.004 (0.004) | 1.09× | yes |
| `antiprime` | 3.333 (3.335) | 3.110 (3.116) | 1.07× | yes |
| `jm_muller_fixed` | 6.420 (6.967) | 5.378 (5.461) | 1.19× | yes |
| `sqrt_2_ratapprox_fixed` | 3.469 (3.471) | 2.878 (2.887) | 1.21× | yes |
| `factorial_fixed` | 1.008 (1.015) | 0.832 (0.834) | 1.21× | yes |
| `pi_fixed` | 0.829 (0.855) | 0.684 (0.686) | 1.21× | yes |
| `fib_fixed` | 0.654 (0.655) | 0.527 (0.527) | 1.24× | yes |
| `sqrt_fixed` | 0.275 (0.301) | 0.229 (0.230) | 1.20× | yes |
| `pi_c` | 0.018 (0.019) | 0.016 (0.017) | 1.12× | yes |
| `simple_fractal` | 0.004 (0.004) | 0.004 (0.004) | 1.12× | yes |
| `sierpinski` | 0.003 (0.003) | 0.003 (0.003) | 1.00× | yes |
| `pi_naive` | 0.003 (0.003) | 0.002 (0.003) | 1.09× | yes |

Again, on a quiet machine, 11 runs:

| program | switch best (median), s | goto best (median), s | goto vs switch |
|---|---|---|---|
| `micro_int` | 2.264 (2.291) | 1.873 (1.874) | 1.21× |
| `micro_float` | 1.076 (1.077) | 0.832 (0.996) | 1.29× |

Geometric mean of goto vs switch (best times, `micro_int` from the second
run): **1.16×** over all 19, **1.18×** over the 13 that run longer than
0.2 s. The programs under 25 ms mostly show process startup.

This matches `report_vm_locals.md`, where goto+locals was 1.2× faster than
switch+locals.

## Checks

- `examples/tests/test.py` with the goto build: 77 OK, 3 failed, the known
  three (`macro`, `seqpoint`, `sizeof`).
- `run.py` compared the output of every program between the builds
  (`out_music` with its `out.raw`): all the same, exit code 0.
- Same 14 compiler warnings with both builds, none in `Interpret.h`.

The raw times are in `report_vm_dispatch.json`.

## Next steps

From `report_vm_locals.md`, still open:

1. Pre-decode the code at load time (handlers specialised by operand kind,
   operands as ready offsets, pointers and immediates). Expected about
   1.5× more.
2. Peephole work in the compiler (`Process.h`): fold `LS`+`JMPZ`, constants
   in instructions, drop dead `MOV4`s. This speeds up the VM and the JS
   backend alike.
