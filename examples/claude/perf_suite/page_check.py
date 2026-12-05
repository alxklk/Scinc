#!/usr/bin/env python3
"""Checks changes to the JS backend in the browser page (Scinc -js, the
.html): for each program, writes the page with every given Scinc build,
opens it in headless Chrome (its own profile in the output folder), and
compares the text of the page's output (#out) and status (#status), and a
screenshot, between the builds.

    ./page_check.py [--budget MS] [--out DIR] base=/path/Scinc new=/path/Scinc FILE.cpp ...

--budget is Chrome's --virtual-time-budget: timers (the page's slices,
frames, Wait) run in virtual time until it is used up or the page is idle.
Animated programs give different screenshots from run to run: compare
their text only (they are marked "shot differs" and not counted).
Run it on a copy of the examples: Scinc -js writes into their folders.
"""
import argparse
import hashlib
import html.parser
import os
import subprocess
import sys


class Grab(html.parser.HTMLParser):
    """The text inside the elements with the given ids."""

    def __init__(self, ids):
        super().__init__()
        self.ids = ids
        self.depth = {}
        self.text = {i: [] for i in ids}

    def handle_starttag(self, tag, attrs):
        a = dict(attrs)
        for i in self.depth:
            if self.depth[i] > 0:
                self.depth[i] += 1
        if a.get("id") in self.ids:
            self.depth[a["id"]] = 1

    def handle_endtag(self, tag):
        for i in self.depth:
            if self.depth[i] > 0:
                self.depth[i] -= 1

    def handle_data(self, data):
        for i, d in self.depth.items():
            if d > 0:
                self.text[i].append(data)


def chrome(args, page, extra):
    cmd = ["google-chrome", "--headless=new", "--disable-gpu", "--no-first-run", "--hide-scrollbars",
           "--user-data-dir=" + os.path.join(args.out, "chrome-profile"),
           f"--virtual-time-budget={args.budget}", "--window-size=1280,1024"] + extra + ["file://" + page]
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, timeout=args.timeout)


def check(prog, variants, args):
    d, name = os.path.split(os.path.abspath(prog))
    tag = os.path.relpath(os.path.abspath(prog), args.root).replace(os.sep, "__")[:-4]
    res = {}
    for vname, gen in variants:
        page = os.path.join(d, name + ".html")
        for f in (page, os.path.join(d, name + ".js")):
            if os.path.exists(f):
                os.remove(f)
        subprocess.run([gen, "-js", name], cwd=d, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                       stderr=subprocess.DEVNULL, timeout=args.timeout)
        for f in (os.path.join(d, name + ".js"), os.path.join(d, "code.js")):
            if os.path.exists(f):
                os.remove(f)
        if not os.path.exists(page):
            res[vname] = ("nogen", "", "")
            continue
        mine = os.path.join(args.out, f"{tag}.{vname}.html")
        os.replace(page, mine)
        try:
            dom = chrome(args, mine, ["--dump-dom"]).stdout.decode(errors="replace")
            shot = os.path.join(args.out, f"{tag}.{vname}.png")
            chrome(args, mine, ["--screenshot=" + shot])
            with open(shot, "rb") as f:
                shot_hash = hashlib.sha1(f.read()).hexdigest()
        except subprocess.TimeoutExpired:
            res[vname] = ("timeout", "", "")
            continue
        g = Grab(["out", "status"])
        g.feed(dom)
        out = "".join(g.text["out"])
        status = " ".join("".join(g.text["status"]).split())
        with open(os.path.join(args.out, f"{tag}.{vname}.txt"), "w") as f:
            f.write(out + "\n--- status ---\n" + status + "\n")
        res[vname] = (hashlib.sha1(out.encode()).hexdigest(), status, shot_hash)
    return prog, res


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--budget", type=int, default=10000)
    ap.add_argument("--timeout", type=float, default=120)
    ap.add_argument("--out", default="page_check_out")
    ap.add_argument("--root", default=os.getcwd())
    ap.add_argument("items", nargs="+")
    a = ap.parse_args()
    variants = [tuple(x.split("=", 1)) for x in a.items if "=" in x]
    variants = [(n, os.path.abspath(os.path.expanduser(p))) for n, p in variants]
    progs = [x for x in a.items if "=" not in x]
    os.makedirs(a.out, exist_ok=True)
    a.out = os.path.abspath(a.out)
    base = variants[0][0]
    regress = 0
    for prog in progs:
        prog, res = check(prog, variants, a)
        b = res[base]
        marks = []
        for vname, _ in variants[1:]:
            r = res[vname]
            if r[:2] != b[:2]:
                marks.append(f"{vname} TEXT DIFFERS")
                regress += 1
            elif r[2] != b[2]:
                marks.append(f"{vname} shot differs")
        print(f"{os.path.relpath(prog, a.root):50s} status: {b[1][:40]!s:40s} " + ("; ".join(marks) or "ok"), flush=True)
    print(f"\n{len(progs)} pages, {regress} text differences", flush=True)
    sys.exit(1 if regress else 0)


if __name__ == "__main__":
    main()
