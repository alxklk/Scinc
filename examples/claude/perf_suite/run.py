#!/usr/bin/env python3
"""Scinc performance suite runner.

Runs every program of this folder with one or more Scinc builds, several
times each, and prints a markdown table of the best and median wall times.
Variants are run in turn (round robin), so a slow spell of the machine hits
all of them alike. The output of each program (stdout, and out.raw for
out_music) must be the same for all variants, or the row is marked.

    ./run.py [-n RUNS] [-p PROGRAM ...] [--json FILE] NAME=PATH [NAME=PATH ...]

Example:
    ./run.py -n 5 base=~/bin/Scinc new=/path/to/Scinc

With --js, each build writes the JS of each program (Scinc -js) once,
before the timing, and the times are of `node prog.js` (the JS backend);
the files go to the folder given with --jsdir (default js_out here).

Programs run from this folder (Scinc looks for "..." includes in the
current folder). out_music writes out.raw (about 40 MB), which is deleted
after each run.
"""
import argparse
import hashlib
import json
import os
import statistics
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))

# name, description; in report order
PROGRAMS = [
    ("micro_int", "integer loop, 100M iterations"),
    ("micro_float", "float loop with branch, 30M iterations"),
    ("micro_call", "function calls, 20M"),
    ("micro_array", "global array, 41M element updates"),
    ("out_music", "asteroids music synthesis, 5M stereo samples"),
    ("dragon", "dragon curve rendered to a PPM on stdout"),
    ("primes", "primes in 99900..100900 by float division"),
    ("primes_modulo", "primes below 1000 by %"),
    ("antiprime", "first 24 anti-primes (divisor counting)"),
    ("jm_muller_fixed", "Muller's recurrence, double and fixed point"),
    ("sqrt_2_ratapprox_fixed", "sqrt(2) rational approximation, fixed point"),
    ("factorial_fixed", "factorials, fixed point"),
    ("pi_fixed", "pi, fixed point"),
    ("fib_fixed", "Fibonacci, fixed point"),
    ("sqrt_fixed", "square roots, fixed point"),
    ("pi_c", "pi digits, spigot"),
    ("simple_fractal", "ASCII Mandelbrot"),
    ("sierpinski", "ASCII Sierpinski triangle"),
    ("pi_naive", "pi by series"),
]

TIMEOUT = 300


def make_js(binary, prog, jsfile):
    """Scinc -js writes prog.cpp.js, prog.cpp.html and code.js here."""
    made = os.path.join(HERE, prog + ".cpp.js")
    subprocess.run([binary, "-js", prog + ".cpp"], cwd=HERE, stdin=subprocess.DEVNULL,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=TIMEOUT)
    for f in (os.path.join(HERE, prog + ".cpp.html"), os.path.join(HERE, "code.js")):
        if os.path.exists(f):
            os.remove(f)
    os.replace(made, jsfile)


def run_once(binary, prog, jsfile=None):
    raw = os.path.join(HERE, "out.raw")
    if os.path.exists(raw):
        os.remove(raw)
    cmd = ["node", jsfile] if jsfile else [binary, prog + ".cpp"]
    t0 = time.perf_counter()
    p = subprocess.run(cmd, cwd=HERE, stdin=subprocess.DEVNULL,
                       stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=TIMEOUT)
    t = time.perf_counter() - t0
    h = hashlib.sha1(p.stdout)
    if os.path.exists(raw):
        with open(raw, "rb") as f:
            h.update(f.read())
        os.remove(raw)
    return t, p.returncode, h.hexdigest()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("-n", "--runs", type=int, default=5)
    ap.add_argument("-p", "--program", action="append", help="run only these programs")
    ap.add_argument("--json", help="also write the raw times here")
    ap.add_argument("--js", action="store_true", help="time the JS backend under Node")
    ap.add_argument("--jsdir", default=os.path.join(HERE, "js_out"))
    ap.add_argument("variants", nargs="+", help="NAME=PATH of a Scinc binary")
    a = ap.parse_args()

    variants = []
    for v in a.variants:
        name, _, path = v.partition("=")
        variants.append((name, os.path.abspath(os.path.expanduser(path))))
    progs = [p for p in PROGRAMS if not a.program or p[0] in a.program]

    results = {}
    jsfiles = {}
    if a.js:
        os.makedirs(a.jsdir, exist_ok=True)
        for prog, _ in progs:
            for name, path in variants:
                jsfiles[(name, prog)] = os.path.join(os.path.abspath(a.jsdir), f"{prog}.{name}.js")
                make_js(path, prog, jsfiles[(name, prog)])

    for prog, _ in progs:
        times = {n: [] for n, _ in variants}
        outs = {}
        rcs = {}
        for _ in range(a.runs):
            for name, path in variants:
                t, rc, h = run_once(path, prog, jsfiles.get((name, prog)))
                times[name].append(t)
                outs.setdefault(name, set()).add(h)
                rcs.setdefault(name, set()).add(rc)
        same = len(set().union(*outs.values())) == 1
        results[prog] = {"times": times, "same_output": same,
                         "rc": {n: sorted(r) for n, r in rcs.items()}}
        line = "  ".join(f"{n} {min(times[n]):.3f}" for n, _ in variants)
        print(f"{prog:24s} {line}{'' if same else '  OUTPUT DIFFERS'}", file=sys.stderr)

    base = variants[0][0]
    head = "| program | " + " | ".join(f"{n} best (median), s" for n, _ in variants)
    head += " | " + " | ".join(f"{n} vs {base}" for n, _ in variants[1:]) + " | same output |"
    print(head)
    print("|---" * (2 + len(variants) + len(variants) - 1) + "|")
    for prog, desc in progs:
        r = results[prog]
        tb = min(r["times"][base])
        cells = [f"{min(r['times'][n]):.3f} ({statistics.median(r['times'][n]):.3f})" for n, _ in variants]
        rel = [f"{tb / min(r['times'][n]):.2f}x" for n, _ in variants[1:]]
        print(f"| `{prog}` | " + " | ".join(cells) + " | " + " | ".join(rel)
              + f" | {'yes' if r['same_output'] else '**no**'} |")

    if a.json:
        with open(a.json, "w") as f:
            json.dump({"variants": variants, "runs": a.runs, "results": results}, f, indent=1)


if __name__ == "__main__":
    main()
