# morris_rules

The rules of `claude/morris` (`morris.h`, which the game includes too)
without a window, with the VM, under Node and in a page.

    cd examples/claude/tests
    Scinc morris_rules.cpp
    Scinc -js morris_rules.cpp        # writes morris_rules.cpp.html (and .js)
    node morris_rules.cpp.js

**Move counts** from the start, every sequence of moves to a given depth. No
mill can close before White's third man (the 5th ply), so the first four
counts are exact products: 24, 24·23 = 552, 24·23·22 = 12144 and
24·23·22·21 = 255024, and all four match. Depth 5 is printed: 5140800, which
is 24·23·22·21·20 = 5100480 plus one for each placement that closes a mill,
since Black then has two men to choose from.

**Mills**, with the moves listed by name (`d6` placed, `a4-a7` moved,
`g7xb6` with the man removed):

| Position | Moves |
|---|---|
| White a7 d7 to place, Black a1 d1 g1 (a mill) and b6 | `g7xb6` only: men in a mill are safe |
| The same without b6 | `g7xa1 g7xd1 g7xg1`: when all are in mills, any may go |
| White a4 d7 g7 b6 moving | `a4-a7` closes a7 d7 g7, with one move per black man it may take |

**Flying**: White with three men (a7 d7 b4) and nothing to place may move
any man to any of the 17 free points, and b4 to g7 closes a mill with four
men to choose from: 54 moves. With Flying off, only the 7 steps.

**Losing**: Black's `g4-g1xa4` closes a1 d1 g1 and leaves White two men, and
White has lost. White's four corner men shut in by black d7 a4 g4 d1 have no
move, White has lost, and the search scores it -100000. With men still to
place a side always has a move (the 16 free points).

**The computer** at Medium (4 plies), with its random seed fixed: when both
sides threaten a mill, White closes a7 d7 g7 and takes d1, a man of Black's
threat (`g7xd1`); with no mill of its own to close, it blocks Black's a1 d1
on g1; and its first move from the start, `d6`, a crossing point.

The VM and Node print the same lines (checked with `diff`); the run takes
about 4.5 s in the VM and 5 s under Node, most of it in the depth-5 count.
The page is generated but was not compared line by line.
