# checkers_rules

The rules of `claude/checkers` (`checkers.h`, which the game includes too)
without a window, with the VM, under Node and in a page.

    cd examples/claude/tests
    Scinc checkers_rules.cpp
    Scinc -js checkers_rules.cpp        # writes checkers_rules.cpp.html (and .js)
    node checkers_rules.cpp.js

**Perft** counts every sequence of moves from the start position to a given
depth, so one wrong move anywhere in the tree changes the count. The English
counts are compared with the published ones (7, 49, 302, 1469, 7361, 36768,
179740). The Eastern European counts are only printed: 7, 49, 302, 1469, 7482, 37986,
190146.

**Positions** for the rules that differ between Eastern European and English checkers.
Each prints the legal moves, with `:` for a capture and `(K)` when a man
becomes a king:

| Position | Eastern European | English |
|---|---|---|
| White man f6, black e7 and b6 | `f6:d8:a5(K)`: the man is crowned on d8 and goes on as a flying king | `f6:d8(K)`: the move ends on the last row |
| White man d4, black c5 and e3 | `d4:b6 d4:f2`: men capture backwards | `d4:b6` only |
| White king a1, black c3 and f4 | `a1:e5:g3 a1:e5:h2`: of the squares behind c3, the king must land on e5, the only one it can capture again from | `a1-b2`: the king moves one square |
| White king d4 alone | 13 moves: the king flies | 4 moves |

A king going round a closed square (Eastern European: white king h2, black g3 e5 c5 c3
e3) shows that a captured piece stays on the board until the move ends: the
king can't jump g3 a second time, so each way round the square ends where it
gets back to the start: `h2:f4:d6:b4:d2:f4` (or `g5`, `h6`) and
`h2:f4:d2:b4:d6:f4`.

Then the computer's move at Medium (search depth 6) from the start, with its
random seed fixed; Node chooses the same.

**Giveaway**, where the side that can't move wins:

- White man e3, black man c5, White to move: in the normal game the computer
  plays `e3-f4`, away from c5; in giveaway it plays `e3-d4`, which c5 must
  take, and reports a forced win, since White is then out of pieces.
- White man h4 blocked by black g5 and f6: White has no move, which the
  search scores as -99999 (a loss) in the normal game and 99999 (a win) in
  giveaway.

The VM and Node print the same lines (checked with `diff`); the run takes
about 2 s in the VM and 3 s under Node. The page is generated but was not
compared line by line.
