# chess_rules

The rules of `claude/chess` (`chess.h`, which the game includes too) without
a window, with the VM, under Node and in a page.

    cd examples/claude/tests
    Scinc chess_rules.cpp
    Scinc -js chess_rules.cpp        # writes chess_rules.cpp.html (and .js)
    node chess_rules.cpp.js

**Perft** counts every sequence of legal moves from a position to a given
depth, so one wrong move anywhere in the tree changes the count. The counts
are compared with the published ones (Chess Programming Wiki, "Perft
Results") for the start position to depth 4 (197281) and for four positions
made to catch mistakes: "Kiwipete" (castling and en passant everywhere, depth
3: 97862), position 3 (en passant that would expose the king, depth 4:
43238), position 4 (promotions and castling rights, depth 3: 9467) and
position 5 (depth 3: 62379). All 17 counts match.

**Move names**, in standard algebraic notation:

| Position | Names |
|---|---|
| Rooks a1 and h1 can both reach d1 | `Rad1 Rhd1`: by file |
| Rooks a1 and a5 can both reach a3 | `R1a3 R5a3`: by rank |
| Queens a1, a3 and c1 can all reach b2 | `Qa1b2` (file and rank), `Q3b2`, `Qcb2` |
| White e5, black d5 just played | `exd6`: en passant |
| White pawn e7, black king a8 | `e8=Q+ e8=N e8=R+ e8=B`: the four promotions, `+` when it checks |

**Castling**: both ways; not through f1 when a black rook covers it; not
out of check; allowed when only b1 is attacked (the king doesn't cross it);
gone on the king's side after the h1 rook has moved away and back.

**The end of a game**: after 1. f3 e5 2. g4 Black's mating move is named
`Qh4#`, and after it White has no moves while in check: checkmate. A king on
h8 against a queen on f7 and a king on g6, Black to move, has no moves and
is not in check: stalemate. Too little material to mate: a knight alone or
bishops all on squares of one colour (yes); bishops on both colours, two
knights, a pawn (no). Nf3 Nf6 Ng1 Ng8 brings the start position back; after
it twice, the position has been seen twice before, so the game is drawn.

**The computer** at Medium (4 plies), with its random seed fixed: its
first move, `Qxf7#` (mate in 1), a mate in 3 for Black starting `Bc5+`, and
`Bxg5` taking a hanging queen. Then it plays both sides of king and queen
against king (mate on move 14) and of king and rook against king (move 13).

The VM and Node print the same lines (checked with `diff`); the run takes
about 16 s in the VM and 20 s under Node, most of it in the perft counts.
The page is generated but was not compared line by line.
