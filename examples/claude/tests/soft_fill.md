# soft_fill

A table of soft-edged fills, `g.width(w, h)` then `g.fill2()`: `w` by rows
(0.5 … 12), `h` by columns (0.25 … 32). Each cell fills a triangle and a
ring in white; the ring is two circles in one path, and `fill2` uses the
even-odd rule, so the inner circle is a hole. The left column fills the
same shapes with `fill1()` after the same `width()`: it is the same in
every row, as `fill1` ignores `width()`. Its pair for strokes is
`soft_stroke`.

    cd examples/claude/tests
    Scinc soft_fill.cpp             # the VM, the reference
    Scinc -js soft_fill.cpp         # writes soft_fill.cpp.html
    # soft_fill.cpp.html?fill2flat shows the old, flat inside (see below)

## What fill2 draws

The VM's `fill2` is the soft stroke rasterizer with filling on (`StrokeRT`
in `ground/Rasterizer.h`). At distance `d` from the edge the opacity is

- outside: `min(1, h·(1-d/w))`, the same edge as a stroke (see
  `soft_stroke`), zero from `d = w` on;
- inside: `min(1, h·(1+d/w))`, from `h` at the edge up to `2h` at depth
  `w` and beyond.

So with `h ≥ 1` the shape is solid with a soft rim `w/h` px wide outside;
with `h ≥ .5` it is solid from depth `w` in; with `h < .5` it never gets
opaque (at most `2h`), and the inside visibly fades in from the edge over
`w` px.

## The note in each cell

What the browser page draws for one `fill2`: the outside fade as strokes
(the same rule as for strokes: **1 line** when `w < 2` or the fade
`w/max(1, h) < 1` px, else **n lines**) plus the inside.

For `h ≥ 1` the inside is solid, one fill. For `h < 1` it fades in from
`h` at the edge to `2h` at depth `w`, which drawing over the picture
cannot do, so the page builds the whole profile on a layer first (the
shape at `2h`, eroded towards the edge by nested `destination-out`
strokes, plus the outside strokes) and draws that: every cell agrees with
the VM to about 1% of its brightness. It costs more: this sheet runs at
about 33 fps in software rendering against 57 with a flat inside.
`?fill2flat` (or `SC_fill2Fade=false`) draws the inside flat at
`min(1, 2h)`, as the page used to: wrong for `h < 1`, up to about 20% too
bright near the edge at `w = 12`.

## What to look for

- The left column (`fill1`) has hard edges in every row.
- The rim grows down the rows and gets sharper to the right.
- In the `h = .25` and `.5` columns the shapes are translucent and, for
  wide `w`, darker near the edge, brighter deeper in (the inner fade).
- Known difference: at `w = 12, h = 32` the ring's hole (10 px radius) is
  filled by the VM, but the page leaves a dark dot in its middle: the
  canvas strokes a circle with a line wider than the circle that way.
