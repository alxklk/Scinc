# JVG test suite

Tests of `svg.h` in the browser page that `Scinc -js` writes. The page
cannot read files, so `Scinc -js` embeds every `.svg`, `.ami` and `.cen` of
the program's folder (and up to 3 levels below) into it: an SVG as JVG, the
JSON tree of savagery (`savagery/SVGExportJSON.h`), an animation as its JSON
(`.jami`). Each test is in its own folder with only the files it uses.

Run a test in the VM, then open its page and compare:

    cd drawings && Scinc drawings.cpp
    Scinc -js drawings.cpp          # writes drawings.cpp.html

The `.cpp.html` pages here were made with the current runtime; make them
again after changing `ScincCRT0.html` or `Scinc`.

| Folder | What it shows |
|--------|---------------|
| `drawings/` | Each SVG of `graphic/SVG` once, still and at a fixed time of its animation: gradient fills, the heart's hue track (green at t=1.3), the man's walk |
| `anim_sheet/` | `claude/svganim` without saving the PNG: one animation feature per row (timelines, interpolations, `t`, `<use>` clones, `.cen` offsets and pivot frames, hue, `R*`, `A+`, elements without an id) at t = 0 .. 3, last column live |
| `star_sheet/` | `games/Triplity/sheet.cpp` without saving the PNG: every Triplity sprite through its cycle; round stroke joins (star), a gradient stroke (black hole's front ring), radial glows |
| `bear_board/` | `games/bear_bees` with every kind of piece already on the board, so all sprites and their animations show at once; it still plays as the game |

Known differences from the VM: the canvas draws (not the VM's antialiasing);
style and z tracks, focal points of radial gradients and `SVGSetQuality` are
not done; `WriteImage` is not in the page, which is why the two sheets here
don't save their PNG.
