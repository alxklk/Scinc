# graph_methods

Every method of `Graph` (graphics.h) in one run, without a window: drawn
into render target 0 (640 x 480) in seven stages, each written to
`gm_<n>.png`; the path measurements and render target numbers are printed,
and three frames go to `gm.mpg`. Two builds that print the same and write
the same files draw the same, byte for byte.

    cd examples/claude/tests
    Scinc graph_methods.cpp                 # the VM, the reference
    ../../b_g.sh graph_methods.cpp          # native (b_g.sh), then
    ./graph_methods.cpp.out                 # the same files and output

It reads `../../graphic/TTF/_decterm.ttf` for the TrueType stage.

## The stages

1. Paths: `M L l m C c Q q A a close`, `pl pm next`, filled (`fill1`, soft
   `fill2`), stroked with `width` and `miterlim`.
2. Direct drawing: `Circle`, `Rect`, `hairline`, both forms of `lineH`,
   `lineV` and `fillrect`, `FillRT`, `Clip` / `UnClip`.
3. Gradients: a linear and a radial one (`graddef gradstop gradtype
   gradmethod gradend graduse`), placed with `g_t`, `g_0 g_x g_y`, used by
   `fill1`, `fill2` and `stroke`.
4. Path transforms: `t_t`, `t_0 t_x t_y`.
5. Render targets: `CreateRT`, `SetActiveRT`, `GetActiveRT`, both forms of
   `BitBlt` (another target; a pixel buffer), `DeleteRT`.
6. TrueType text as paths: `LoadTTFont`, `VSetFont`, `VText`, `VChar`.
7. Measuring: `calclen getlen getnshapes getshapelen getpos getshapepos cut`.

Then `MpegCreate`, `MpegWriteFrame`, `MpegDone`; `WriteImage` after each stage.

## Notes

- `getpos(1.0, ...)` gives about 1e32 for both coordinates, not the path's
  end: what the rasterizer returns past the last segment. `getshapepos` at
  1.0 gives the end point.
- The pixel buffer for `BitBlt(void* buf, ...)` is cast, `(void*)buf`: Scinc
  does not convert an `int` array to `void*` when it picks the overload.
- The interpreter and the native build compile the drawing code
  (`scinc-lang/Graph.cpp`) with the same options (`-O2 -ffast-math
  -funroll-loops`), and their files are identical. Built otherwise, a few
  edge pixels of the rotated squares in `gm_4.png` can differ by 1.
