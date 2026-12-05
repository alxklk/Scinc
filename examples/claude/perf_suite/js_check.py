#!/usr/bin/env python3
"""Checks changes to the JS backend (Scinc -js) for correctness.

For each program, writes its JS with every given Scinc build
(`Scinc -js`; the .js, .html and code.js it writes
in the program's folder are moved away or deleted), runs each with Node from the program's folder, and
compares stdout and exit code between the builds and with the VM (the
first build, `Scinc prog.cpp`). A program is a regression when the first
build's JS and another build's JS print differently.

    ./js_check.py [-j JOBS] [--timeout S] [--out DIR] base=/path/Scinc new=/path/Scinc FILE.cpp ...

Programs write files into their folders (out.raw, saved files), and so do
the runs: run this on a copy of the examples. Each build must have
ScincCRT0.js and ScincCRT0.html next to it.
"""
import argparse
import concurrent.futures
import hashlib
import os
import subprocess
import sys


def run(cmd, cwd, timeout, stdout_file=None):
    try:
        p = subprocess.run(cmd, cwd=cwd, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                           stderr=subprocess.PIPE, timeout=timeout)
    except subprocess.TimeoutExpired:
        return "timeout", b"", b""
    if stdout_file:
        with open(stdout_file, "wb") as f:
            f.write(p.stdout)
    return p.returncode, p.stdout, p.stderr


def check(prog, variants, args):
    d, name = os.path.split(os.path.abspath(prog))
    tag = os.path.relpath(os.path.abspath(prog), args.root).replace(os.sep, "__")[:-4]
    res = {}
    vm_rc, vm_out, _ = run([variants[0][1], name], d, args.timeout)
    res["vm"] = (vm_rc, hashlib.sha1(vm_out).hexdigest())
    for vname, gen in variants:
        js = os.path.join(args.out, f"{tag}.{vname}.js")
        made = os.path.join(d, name + ".js")
        for f in (made, os.path.join(d, name + ".html")):
            if os.path.exists(f):
                os.remove(f)
        rc, _, err = run([gen, "-js", name], d, args.timeout)
        for f in (os.path.join(d, name + ".html"), os.path.join(d, "code.js")):
            if os.path.exists(f):
                os.remove(f)
        if not os.path.exists(made):
            res[vname] = ("nogen", hashlib.sha1(err).hexdigest())
            continue
        os.replace(made, js)
        rc, out, err = run(["node", js], d, args.timeout)
        with open(js[:-3] + ".out", "wb") as f:
            f.write(out + b"\n--- stderr ---\n" + err)
        res[vname] = (rc, hashlib.sha1(out).hexdigest())
    return prog, res


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("-j", "--jobs", type=int, default=4)
    ap.add_argument("--timeout", type=float, default=120)
    ap.add_argument("--out", default="js_check_out", help="generated .js and outputs go here")
    ap.add_argument("--root", default=os.getcwd(), help="paths in the report are relative to this")
    ap.add_argument("items", nargs="+", help="NAME=SCINC builds, then programs")
    a = ap.parse_args()
    variants = [tuple(x.split("=", 1)) for x in a.items if "=" in x]
    variants = [(n, os.path.abspath(os.path.expanduser(p))) for n, p in variants]
    progs = [x for x in a.items if "=" not in x]
    os.makedirs(a.out, exist_ok=True)
    a.out = os.path.abspath(a.out)

    base = variants[0][0]
    regress = 0
    rows = []
    with concurrent.futures.ThreadPoolExecutor(a.jobs) as ex:
        for prog, res in ex.map(lambda p: check(p, variants, a), progs):
            b = res[base]
            marks = []
            for vname, _ in variants[1:]:
                if res[vname] != b:
                    marks.append(f"{vname} DIFFERS from {base}")
                    regress += 1
            vm_same = "=vm" if res[base] == res["vm"] else "!=vm"
            line = f"{os.path.relpath(prog, a.root):60s} {base}:{b[0]!s:8s} {vm_same:5s} " + ("; ".join(marks) or "ok")
            rows.append(line)
            print(line, flush=True)
    print(f"\n{len(progs)} programs, {regress} regressions", flush=True)
    sys.exit(1 if regress else 0)


if __name__ == "__main__":
    main()
