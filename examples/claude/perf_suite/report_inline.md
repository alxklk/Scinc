# Function inlining (2026-12-11)

`ProcessInline` (`Process.h`, scinc-lang, uncommitted at this date) copies
the body of a small function into each place that calls it, before the code
is linked. TODOFIX #83.

## What it does

- **Which calls:** a `CALL` to a function, method, constructor, destructor
  or operator whose body is at most `-inline=N` instructions, not counting
  its final `RET`. The default is 14; `-inline=0` turns inlining off.
  `ICALL` (function pointers) and native calls stay calls.
- **The copy:** `CALL` doesn't move SP, so the body runs in the same frame
  as it would after the call. A `RET` in the middle becomes a `JMP` to the
  end of the copy, and the final `RET` goes. For a method the caller's
  `IAM`/`NOTME` stay around the copy.
- **Leaves:** a body with no calls, natives or interrupts in it also loses
  its `ADDSP` pair. Its stack operands are moved up by its frame size, so it
  works in the space above the caller's SP.
- **Rounds:** the pass repeats, up to 4 times, until nothing more is
  copied. A body that got its own small calls inlined is copied with them,
  and the size limit applies to that expanded size. A function is never
  copied into itself, and `main` is never copied.
- **Kept:** the original bodies stay, for function pointers and the calls
  not inlined. Jumps, `SWITCH` tables, links, functions' addresses,
  `startAddr` and the source map are all moved to the new positions.
- `Scinc -v` prints how many calls were inlined.

## Checks

The new build against the build before it (`base`), stdout and exit code:

- **Tests:** the 80 programs of `examples/tests` and the 55 of
  `examples/claude/tests`, run in the VM, with `-native` and with `-js`
  under Node. 133 of 135 the same in each mode; the other two print
  timings (`switch_bench`) or depend on the files present (`files_js`).
  Calls were inlined in 67 of them.
- **Big programs:** `claude/t2fc` and `claude/tui/tvdemo` driven by keys in
  tmux give the same screens, and so do the static tvdemo apps. The ten
  graphic builds (gfx, raster, small, OpenGL) give pixel-identical
  screenshots, and the `-js` pages print the same.

## Instructions executed

A profiling build (`SCINC_PROF`), `-inline=0` against the default 14 and 48:

| program | off | 14 | 48 |
|---|---|---|---|
| `micro_call` | 260,000,015 | 180,000,015 (−31%) | 180,000,015 |
| `out_music` | 1,705,940,862 | 1,545,876,858 (−9.4%) | 1,531,869,337 (−10.2%) |
| `dragon` | 90,789,981 | 83,974,549 (−7.5%) | 83,974,549 |
| `fib_fixed` | 198,827,542 | 197,974,564 | 197,958,560 |
| `pi_fixed` | 265,570,282 | 265,519,194 | 265,370,200 |
| `micro_int` | 600,000,015 | 600,000,015 | 600,000,015 |

The `fixed` programs spend their time in operators longer than 48
instructions, so little changes there.

## Times

`run.py -n 5`, best of 5 in seconds (median in brackets). Each variant runs
through the same small shell wrapper, so start-up costs are equal.

**VM:**

| program | base | `-inline=0` | 14 (default) | 48 |
|---|---|---|---|---|
| `micro_call` | 0.493 (0.498) | 0.492 (0.498) | 0.334 (0.334) **1.48×** | 0.334 (0.335) **1.48×** |
| `dragon` | 0.356 (0.361) | 0.357 (0.359) | 0.344 (0.345) 1.03× | 0.342 (0.343) 1.04× |
| `out_music` | 5.253 (5.280) | 5.277 (5.285) | 5.233 (5.255) 1.00× | 5.233 (5.241) 1.00× |

The other 16 programs: 0.97–1.01× (noise). With `-inline=0` the new build
runs as fast as the old one. `out_music` executes 9% fewer instructions but
isn't faster: the instructions inlining removes (`CALL`, `RET`, `ADDSP`) are
the VM's cheapest, and its time goes to the sound natives and float maths.

**`-native` (libtcc):** libtcc doesn't inline, so the copies help most here.

| program | base | inlined |
|---|---|---|
| `micro_call` | 0.459 (0.463) | 0.060 (0.060) **7.7×** |
| `out_music` | 4.882 (4.937) | 4.391 (4.398) **1.11×** |
| `dragon` | 0.267 (0.268) | 0.246 (0.246) **1.09×** |

The others: 0.96–1.03×.

**JS under Node:** `micro_call` 2.5×. The rest are within V8's run-to-run
noise: over 9 runs, medians of `dragon`, `fib_fixed` and
`sqrt_2_ratapprox_fixed` are within ±3%. `pi_fixed` may be slower, about
0.88×. V8 inlines small functions itself, so there is little to gain.

Raw times: `report_inline_vm.json`, `report_inline_native.json`,
`report_inline_js.json`.

## Left over

After inlining, `micro_call`'s loop is 9 instructions where 4–5 would do:

```
0017 MOV4 rsp[-12], rsp[-24]     ; the arguments, copied in
0018 MOV4 rsp[-8], rsp[-28]
0019 ADD rsp[0], rsp[-8], rsp[-12]
0020 MOV4 rsp[-4], rsp[0]        ; the result, through the return slot
0021 MOV4 rsp[-20], rsp[-4]
0022 ANDC rsp[-28], rsp[-20], 65535
```

Copy propagation around the inlined body (TODOFIX #82) would remove the
`MOV4`s.
