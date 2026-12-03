# gomoku_rules

The rules of `claude/gomoku` (`gomoku.h`, which the game includes too)
without a window, with the VM, under Node and in a page.

    cd examples/claude/tests
    Scinc gomoku_rules.cpp
    Scinc -js gomoku_rules.cpp        # writes gomoku_rules.cpp.html (and .js)
    node gomoku_rules.cpp.js

**Five in a row** (freestyle): Black completes five across (h8-k8, then
l8), down, along both diagonals (a1-e5 and k15-o11) and into a gap (d4 e4 _
g4 h4, then f4); each prints the line's two ends. Three plus one more is not
a win, and four stones at the right edge don't continue on the next row.

**Overlines**: c8 d8 e8 g8 h8, then f8, makes six in a row. Freestyle
counts it as a win; Exactly five does not, but still counts a line of
exactly five (c8 d8 e8 g8, then f8), and reports the overline.

**The computer** at Medium (4 plies):

| Position | Its move |
|---|---|
| Both sides have a four, White to move | its own fifth stone (`d7`), not the block |
| Black's four h8-k8, closed at g8 | `l8`, the only block |
| Black's open three g7 h7 i7 | `f7`; after it Black can't make an open four or two fours at once |
| Black's broken three f7 g7 _ i7 | `h7`, the gap; the same check |

**A game**, Black at Medium against White at Easy with the random seed
fixed: Black wins with its 15th stone (29 stones in all), five from k9 to
g9.

The VM and Node print the same lines (checked with `diff`); the run takes
under a second in each. The page is generated but was not compared line by
line.
