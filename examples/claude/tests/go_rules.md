# go_rules

The rules of `claude/go` (`go.h`, which the game includes too) without a
window, with the VM, under Node and in a page.

    cd examples/claude/tests
    Scinc go_rules.cpp
    Scinc -js go_rules.cpp        # writes go_rules.cpp.html (and .js)
    node go_rules.cpp.js

The positions are written as rows of `X` (black), `O` (white) and `.`, on
5×5 boards for the rules and 9×9 for the computer.

**Captures**: a single stone, and a string of two taken together by
filling its last liberty.

**Suicide**: Black may not play into a point surrounded by white stones
when that takes nothing, but may when it takes the white stones whose last
liberty it is (two stones taken).

**Ko**: Black takes a single stone (B4) with a stone that then has one
liberty, so B4 becomes the ko point: White may not take back at once, may
after a move each elsewhere, and then Black may not take back at once.

**Eyes**, which the random playouts never fill: an own point in the corner
surrounded by one colour is an eye; a point between the colours is not.

**Area scoring** (komi 7.5): a board split down the middle with a lone
black stone, E5, on White's side. Counted alive, E5 makes White's empty
points touch both colours, so they count for nobody (Black 11, White 6).
The playouts (`GuessDead`) find E5 dead and no other stone; with E5 dead
White has its 6 stones and 9 points (Black 10, White 15). Clicking E5
(`ToggleDead`) makes it alive again.

**The computer**, with 2000 simulations and its random seed fixed:

- Black takes three white stones in atari (E5).
- White, in the same position, extends at E5, though F5 still takes the
  stones (its chances are rated about 30%).
- On a settled board where White is ahead, after Black passes White passes
  too, ending the game: it scores the board with the dead stones as the
  scoring would guess them, and passing wins.
- Black, far behind on that board, plays on instead of passing.

Every rule check is compared with the expected value and the run ends with
"all as expected". The VM and Node print the same lines (checked with
`diff`); the run takes about 8 s in the VM.
