# circles

`g.Circle(x, y, r, w, a, col)`, the VM's soft ring, in a table: `r` by rows
(0 … 26), `(w, a)` by columns; below it translucent circles over each
other at fractional centres, and a row of small soft dots drawn the way
`geometry/ophiura` draws its 2700 a frame.

    cd examples/claude/tests
    Scinc circles.cpp               # the VM, the reference
    Scinc -js circles.cpp           # writes circles.cpp.html

## What Circle draws

Not a stroked circle but a radial profile, like a soft line bent round
(`RTG::circle` in `ground/RTG.h`): at pixel `(j, i)`, `d` its distance from
`(x, y)`, the opacity is `1 - clamp((|d - r| - w) / a)`: full within `w`
of the radius `r`, fading to nothing over `a` more. `r = 0` is a disc of
radius `w` with a soft edge `a` wide. The colour is `0xAARRGGBB`, blended
over what is there. It ignores `width()`, the drawing colour and `t_*`.

## How the page draws it

- Outer radius `r + w + a` under 32 px (`SC_circleBig`): per pixel, the
  same sum as the VM, into a layer of premultiplied floats; the circles
  drawn one after another go over each other there, and the layer goes
  onto the canvas in one `drawImage` before the next other drawing or at
  `Present` (blending 'over' can be grouped that way). Nothing is read
  back from the canvas.
- Bigger: a canvas radial gradient (the profile is linear in `d`, so its
  stops are exact), cheaper there than per pixel.

## What to look for

The page should match the VM pixel for pixel but for rounding: in this
test all circles but the two biggest (`r = 26` with `w = 6` and with
`w = .5, a = 8`) are within 1 level. The gradients are off by up to about
25 levels on single pixels of sharp edges (`a ≤ 1`), where a tenth of a
pixel matters; they used to be off by half a pixel too (the VM takes a
pixel at its corner, the canvas at its middle), which is fixed.

geometry/ophiura went from about 38 to 60 fps (the display's rate) in
headless Chrome with this.
