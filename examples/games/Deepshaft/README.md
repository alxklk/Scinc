# Deepshaft

A first-person shooter on a grid raycaster. The mining station at the top of
the shaft went silent; go down through three levels (Intake, Processing, The
Shaft) and clear them out.

    Scinc deepshaft.cpp          a window (480x300, scaled x2)
    Scinc -js deepshaft.cpp      a page

**Keys:**

| Keys | Action |
|---|---|
| W S, Up Down | move |
| A D, or Alt with Left Right | strafe |
| Left Right | turn |
| the mouse | turn, and look up and down (at most 12°). It is captured while you play: pause (P or Esc) to free it, click to go on. Where it can't be captured, held at the left or right edge of the window it keeps turning |
| Shift | run |
| Space, F, or the mouse button | fire |
| E, Enter | open doors, press switches, find secret walls |
| 1 2 3 | pistol, shotgun, rifle |
| Tab or M | map (in the page Tab moves the focus, so use M) |
| P, Esc | pause |

The game has:

- Textured walls, floors and ceilings, darker with distance. The muzzle flash
  lights the room.
- Sliding doors that close by themselves. Red and blue doors need their key.
- Secret walls that open when you press Use on them.
- An exit switch.
- Three creatures:
  - the husk, a miner with a bolt gun;
  - the crawler, which bites;
  - the brute, with two cannons that fire a spread.

  Each creature sleeps until it sees you or hears a shot, then hunts you
  along the shortest path, opening doors on the way.
- Barrels that explode.
- Pickups: health, armour, ammo, keys and weapons.
- After each level, the kills, items, secrets and time.

| File | |
|---|---|
| `deepshaft.cpp` | the game |
| `art.h` | every picture, painted by code at start (textures, creatures in seven frames each, items, weapons) |
| `sfx.h` | the sounds, synthesised as they play, placed left/right and quieter with distance |
| `font.h` | a 5x7 pixel font |
| `levels.h` | the three maps as text (the legend is at the top of `deepshaft.cpp`) |
| `maps.py` | writes `levels.h` from room rectangles and checks the maps: closed border, everything reachable, every key before its door: `python3 maps.py > levels.h` |
| `autotest.cpp`, `autotest.h` | a bot that plays the game through: `Scinc autotest.cpp` |

## The bot test

`autotest.cpp` plays all three levels without a person:

- It goes the shortest way to the weapons, the keys, useful items and the exit
  switch, opens the doors on the way, and shoots every creature it sees.
- Time runs in fixed 1/60 s steps, as fast as the machine allows (about a
  minute for the whole game).
- In `autotest.cpp`, uncomment `#define GOD` to make the bot unkillable, or
  add `#define BOTWATCH` to watch it play in real time, with sound.

The bot never finds the secrets. A level it can't finish in 10 minutes is a
failure. A run on 2026-12-03:

    Intake: done in 1:36, kills 10/10, items 9/13, secrets 0/1, damage taken 12, deaths 0; ...
    Processing: done in 1:41, kills 18/18, items 8/15, secrets 0/1, damage taken 43, deaths 0; ...
    The Shaft: done in 2:40, kills 19/19, items 19/26, secrets 0/1, damage taken 117, deaths 0; ...
    all 3 levels in 5:57, kills 47/47, items 36/54, secrets 0/3
