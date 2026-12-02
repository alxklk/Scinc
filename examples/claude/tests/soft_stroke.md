# soft_stroke

A table of soft strokes, `g.width(w, h)` then `g.stroke()`: `w` by rows
(0.5 … 12), `h` by columns (0.25 … 32). Each cell strokes a sloped line, a
curve and a closed ring in white. Its pair for fills is `soft_fill`.

    cd examples/claude/tests
    Scinc soft_stroke.cpp           # the VM, the reference
    Scinc -js soft_stroke.cpp       # writes soft_stroke.cpp.html

## What width(w, h) draws

From the VM's rasterizer (`StrokeRT` in `ground/Rasterizer.h`, called
with `2w` and `2h`): at distance `d` from the line the opacity is
`min(1, h·(1-d/w))`, zero from `d = w` on.

- `w` is how far the line reaches from its middle (the line is `2w` wide
  at most).
- `h` scales the opacity, so it sets the edge: for `h > 1` the line is
  solid in the middle and fades over the last `w/h` pixels of each side
  (larger `h`, sharper edge); `h = 1` fades over all of `w`; for `h < 1`
  the line never gets opaque (its peak is `h`).

`width()` also gives `fill2` its soft edge (see `soft_fill`); `fill1`
ignores it.

## The note in each cell

How many canvas strokes the browser page (`SC_SoftStroke` in
`ScincCRT0.html`) uses for one line of that cell; the program works it
out with the page's rule (`Strokes()`), the VM always draws the exact
profile.

- **1 line** (grey) when `w < 2` or the fade `w/max(1, h) < 1` px. The one
  stroke carries the same ink across the line as the profile: width `w`
  at opacity `h` for `h ≤ 1`, width `w·(2-1/h)` opaque for `h > 1`. It
  looks the same and costs half or less. Thresholds: `SC_softWidth = 2`,
  `SC_softFade = 1`.
- **n lines** (blue) otherwise: the fade is built from nested strokes, from
  the widest and faintest in, about one per 1.5 px, fewer when the line is
  faint, stopping where it becomes solid.

## What to look for

Each cell should be as bright on the page as in the VM: measured per cell
they agree to about 1%. The VM draws the thinnest lines (`w = 0.5`) a bit
dotted, the page smoother. The background is `rgb(.12, .1, .2)`, which the
VM shows reddish (its `rgb()` swaps red and blue); the page does the same.
