# Shatterline

A bat-and-ball brick breaker. Keep the ball up with the bat on the bottom
edge and break every brick of a level. Capsules fall from broken bricks;
drifters come down from the gates in the top wall and knock the ball off
its course.

    Scinc shatterline.cpp          a window (480x360, scaled x2)
    Scinc -js shatterline.cpp      a page

**Controls:**

| Input | Action |
|---|---|
| the mouse | moves the bat. It is captured while you play (pause to free it); where it can't be, the bat follows the cursor |
| the mouse button | launches the ball, lets a held ball go, fires the lasers |
| P, Esc | pause |
| M | sound off and on |

The ball leaves the bat at an angle set by where it hits: the middle sends
it nearly straight up, the ends out to the side. It speeds up slowly as the
level goes on.

**Bricks:**

| Brick | |
|---|---|
| coloured | one hit; higher rows are worth more |
| hard (slate, rivets) | two hits |
| steel (silver) | three hits |
| gold | never breaks |
| bomb (dark red) | breaks the bricks around it, and sets off other bombs |
| capsule (pink, ?) | always drops a capsule |
| invisible | shows at the first hit, breaks at the second |

Other bricks drop a capsule now and then.

**Capsules:**

| | |
|---|---|
| W | a wide bat |
| N | a narrow bat (avoid it) |
| G | glue: the bat holds the ball until you click (or 3 s) |
| M | each ball splits in three |
| L | lasers on the bat's ends: click to fire |
| F | fireball: it goes through every brick but gold |
| S | a slower ball |
| B | a barrier under the bat that saves one ball (up to three) |
| + | an extra life |
| X | warp to the next level |

A drifter that a ball or a laser hits bursts for 150 points; one that
touches the bat stuns it for a moment. Every 20000 points give a life.

There are 16 levels; after the last they come round again with a faster
ball and double points. The high score is kept in `shatterline.sav`.

All sounds are synthesised as they play (`sfx.h`): the brick bells climb a
pentatonic scale while the ball keeps hitting bricks without touching the
bat.

**Files:**

| File | |
|---|---|
| `shatterline.cpp` | the game |
| `levels.h` | the 16 levels as text, with the legend |
| `sfx.h` | the sounds |
| `font.h` | the 5x7 pixel font (Deepshaft's) |

**For tests:** `-a` the computer plays (no high score is saved), `-l N`
starts at level N, `-t` skips the title, `-f` runs a fixed 1/60 s step as
fast as it can, `-S N -o file.png` saves a picture at frame N and stops,
`-q` no sound, `-r N` the random seed, `-v` prints the state every second.

    Scinc shatterline.cpp -a -f -q -l 5 -S 3000 -o shot.png

The game also builds natively with `claude/native/build.sh games/Shatterline/shatterline.cpp`.
