# reversi_rules

The rules of `claude/reversi` (`reversi.h`, which the game includes too)
without a window, with the VM, under Node and in a page.

    cd examples/claude/tests
    Scinc reversi_rules.cpp
    Scinc -js reversi_rules.cpp        # writes reversi_rules.cpp.html (and .js)
    node reversi_rules.cpp.js

**Perft** counts every sequence of moves from the start position to a given
depth, so one wrong move anywhere in the tree changes the count. A pass
counts as a move, the usual convention for Othello perft. Depths 1 to 8 are
compared with the published counts (4, 12, 56, 244, 1396, 8200, 55092,
390216); all match. Depth 9 (3005288, also matching) was checked once by hand
but is left out of the test, since it takes 16 s in the VM.

**Positions:**

- Black's first moves: d3, c4, f5, e6.
- Black on d4 closes three lines at once (white e4 f4 against black g4,
  white d5 against d6, white c3 against b2) and turns over those 4 discs;
  white c4, with nothing of Black's behind it, stays white. Taking the move
  back restores them.
- A forced pass: black a1, white b1 and nothing else, White to move. White has
  no move; Black has c1.
- The end: a single black disc. Neither side can move, and the search scores
  it as a loss by one disc for White, the side to move (-100001).

**The computer:**

- With black c3 behind white b2, one move ahead the evaluation scores the
  corner a1 highest (114 against 67 for the next move). Medium, searching 5
  moves ahead, plays c4 first: White can't take the corner from it, so it can
  wait.
- Medium plays itself from the start until 8 squares are empty. Then Hard
  searches the rest of the game to its end, and its final disc difference is
  compared with a plain full search without any pruning. Both say 6.

The test sets `noClock`, so the computer stops only at depth limits and every
machine plays the same moves. The VM and Node print the same lines (checked
with `diff`); the run takes about 21 s in the VM and 28 s under Node. The page
is generated but was not compared line by line.
