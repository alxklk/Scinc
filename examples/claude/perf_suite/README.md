# perf_suite

Programs to time the Scinc VM and its JS backend (`Scinc -js`). Run them
with one or more builds of Scinc, to compare the builds:

    cd examples/claude/perf_suite
    ./run.py -n 5 base=~/bin/Scinc new=/path/to/other/Scinc

`run.py` runs each program with each build in turn, `-n` times, and prints
a markdown table with the best and median wall time of each build, the
speedup of each against the first one, and whether all builds printed the
same thing. `-p NAME` runs only some programs, `--json FILE` keeps the raw
times. The programs run from this folder, since Scinc looks for `"..."`
includes in the current folder.

With `--js`, each build writes the JS of each program once (into `--jsdir`,
`js_out` by default) and `run.py` times `node prog.js` instead of the VM:

    ./run.py --js -n 7 base=/path/to/Scinc new=/path/to/other/Scinc

Two more tools check changes to the JS backend for correctness. Run them on
a copy of the examples, since the programs write files into their folders:
- `js_check.py` writes the JS of each given program with each build, runs it
  under Node, and compares stdout and the exit code between the builds and
  with the VM;
- `page_check.py` opens each program's page (`.cpp.html`) in headless
  Chrome and compares the page's output, status and a screenshot between
  the builds.

Reports:

- [`report_vm_locals.md`](report_vm_locals.md) (2026-12-05): VM state in
  local variables of `Step`, and switch against computed-goto dispatch.
- [`report_js_backend.md`](report_js_backend.md) (2026-12-05): where the
  JS backend (`Scinc -js`, under Node) spends its time, prototypes of the
  fixes, and `js_regions_proto.py`, which rewrites a generated `.js` file
  into one function per Scinc function to measure the first of them.
- [`report_js_steps.md`](report_js_steps.md) (2026-12-05): three of those
  fixes made in the JS backend (one JS function per Scinc function, direct
  calls, stack words as JS locals), with the checks and times after each.
- [`report_vm_dispatch.md`](report_vm_dispatch.md) (2026-12-05):
  computed-goto dispatch (`USE_DISPATCH`) made the default in the builds.
- [`report_unused_values.md`](report_unused_values.md) (2026-12-06): the
  compiler no longer copies out values nobody reads (`i++;`, `s+=x;`).
- [`report_cond_jump.md`](report_cond_jump.md) (2026-12-06): a comparison
  that ends a condition becomes the jump (`LS` + `JMPZ` → `JGE`), and both
  peephole steps measured against the build before them.
- [`report_loop_end_test.md`](report_loop_end_test.md) (2026-12-06): loops
  testing their condition at the end, tried and rolled back; the three
  peephole steps against each other, with code sizes.
- [`report_const_operands.md`](report_const_operands.md) (2026-12-06):
  which instructions read constants from the literal pool, and how often;
  then the fifteen instructions with the constant inside: VM 1.045×.
- [`report_native.md`](report_native.md) (2026-12-06): `-native`, VM code
  translated to C and compiled by libtcc (1.53×, 1.90× on long programs) or
  gcc (2.08× on long programs). Stack words as C locals (2026-12-07): libtcc 2.19×, gcc 2.23× on
  long programs (raw times in `report_native_locals.json`).
- [`report_overview.md`](report_overview.md) (2026-12-07): the VM, JS,
  libtcc, gcc and g++ on the same programs (libtcc 2.4×, g++ 12× the VM on
  long programs), and the problems known at that date.

## Programs

Copies of other examples, so that the suite stays the same when they change.

| File | From | What it does | Time (switch VM, i7-1355U) |
|---|---|---|---|
| `micro_int.cpp` | new | integer loop, 100M iterations, 9 VM instructions each | 2.1 s |
| `micro_float.cpp` | new | float arithmetic and a branch, 30M iterations | 1.7 s |
| `micro_call.cpp` | new | calls of a two-argument function, 20M | 0.8 s |
| `micro_array.cpp` | new | global array reads and writes, 41M | 1.4 s |
| `out_music.cpp` | `asteroids/` (with `asters_music.h`) | synthesizes the asteroids music, 5M stereo samples, to `out.raw` (40 MB; `run.py` deletes it) | 7.8 s |
| `dragon.cpp` | `math/` | dragon curve drawn into a 768×512 PPM printed to stdout | 0.5 s |
| `primes.cpp` | `tests/` | primes between 99900 and 100900, tested by float division | 0.18 s |
| `primes_modulo.cpp` | `tests/` | primes below 1000 by `%` | startup only |
| `antiprime.cpp` | `math/` | the first **24** anti-primes (the original's 40 take hours) | 3.9 s |
| `jm_muller_fixed.cpp` | `math/` (with `fixed.h`, `fixed_digistream.h`) | Muller's recurrence in double and in fixed point | 7.8 s |
| `sqrt_2_ratapprox_fixed.cpp` | `math/` | sqrt(2) by rational approximation, fixed point | 4.2 s |
| `factorial_fixed.cpp` | `math/` | factorials, fixed point | 1.2 s |
| `pi_fixed.cpp` | `math/` | pi, fixed point | 1.1 s |
| `fib_fixed.cpp` | `math/` | Fibonacci numbers, fixed point | 0.8 s |
| `sqrt_fixed.cpp` | `math/` | square roots, fixed point | 0.36 s |
| `pi_c.cpp` | `math/` | pi digits by a spigot | startup only |
| `simple_fractal.cpp` | `math/` | ASCII Mandelbrot | startup only |
| `sierpinski.cpp` | `math/` | ASCII Sierpinski triangle | startup only |
| `pi_naive.cpp` | `math/` | pi by series | startup only |

"Startup only": the program runs in less than about 25 ms, which is mostly
starting Scinc and compiling (the shortest programs take about 3 ms). These programs
show if a change slows down the start, not the VM.

`examples/claude/simple/primes.cpp` (a sieve below 100) runs in microseconds,
so `tests/primes.cpp` stands for primes here.
