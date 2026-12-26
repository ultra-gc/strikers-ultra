# Ideas not built yet

Ultra is meant for 2 to 4 humans of mixed skill on one TV, and the ideas are ranked with that in mind. Addresses are USA
(G4QE01).

## Game modes, best first

Building blocks that exist already: what a goal is worth (`modes_goal_value`) and whether it counts (`modes_in_net`),
the bob-omb blast (`modes_explode`), the bench (`cards_bench`), the foul the cards read and the Super Strike judging
(`rules_sts_judge`).

1. In Heatseeker every touch sends the ball toward the goal it attacks, a little faster each time
   (`cBall::SetVelocity`), with items off and first to 7. It needs weak or benched goalies (the Weak Goalies cheat drops
   two save types in `GoalieSave::FindBestSave` 0x800553E0).
2. Big hits count: a hit on a player without the ball (the foul the cards use) is a point for the hitter's side.
3. Team tackle: a hit on a teammate launches him forward instead of knocking him over.
4. Small sides plays 3v3 or 2v2 plus the goalies, with the rest benched for the whole match.
5. A setting that draws a new random mode after every goal.
6. Star player gives one random fielder per side the glow of the captain powers (`captain_sts_button` in `powers.c`).
   His goals count double through `modes_goal_value`, and the glow moves to another player after every goal. Based on
   Sega Soccer Slam's spotlight shots. A test would need to force the star at the kickoff.
7. Strike orb, from Battle League. Super Strikes only work for 20 seconds after a side wins a golden ball that shows up
   at random. The tint and glow of the golden ball in `modes.c` and the check in `rules_sts_judge` are there; a real orb
   on the pitch would be a new object.
8. Clutch time makes goals in the last 30 seconds count double, through `modes_goal_value` and the game clock.
9. Winner stays on, for 3 or 4 humans who would rather play one on one. The loser hands the pad on after a goal or a
   match. Like `rotate.c` it writes `mPadSides` before a kickoff, but one pad has no side, which needs testing.
10. On fire, from NBA Jam. A human who scores twice in a row glows and gets more speed and harder shots until the other
    side scores, like the Daisy mushroom in `powers.c`. It helps whoever is already winning, so it ranks last.

More than one ball (one `g_pBall`, 722 uses), stadium hazards, a giant player (the Giant cheat only makes items giant),
a human in goal, keep-away, friendly fire and a gear draft are not worth the work.

## Rules and settings

- Rule roulette draws a random set of Ultra rules for every friendly and shows it at the kickoff, like Rocket League's
  Mutator Mashup. `tests/stress.py` already plays random settings. It needs a list of rules that don't go together, such
  as strikes only without Super Strikes, or rotating teams with a series.
- Handicap starts one side 1 to 3 goals up, by writing the team's `m_nScore` (+0x3C) at the first kickoff. AUTO gives
  the loser of the last friendly a goal per loss, which `series.c` already knows. Check that the scoreboard and the goal
  limit read the score again. From Smash's handicap.
- A mercy rule ends the match at a lead of 3 or 5 goals, as extra values on GOAL LIMIT with the same check in `rules.c`.
- Moon ball lowers the gravity of the ball, `m_gravity = -14` in the constructor of `PhysicsBall`. The CPU's prediction
  reads the same member. Ground passes hardly change, so it may feel small.
- More POWER UP TYPE values: only freeze shells, only spiny shells, only mushrooms. They're entries in `rules_only` in
  `rules.c`.
- A giant ball. `PhysicsBall::GetRadius` is the collision, but the model, the AI's ranges (`fLooseBallRadius`) and the
  goal net all assume the normal size, so it's a lot of work.

## Other ideas

- STANDINGS over a whole evening won't work, since the save has no room for rankings. Within a session PLAYER AWARDS
  (`player_awards_ig_v3.fen`, `BraggingRightsOverlay`, vtable 0x802ABED8, pushed by `OnSelectQuit` 0x801071FC and
  `OnSelectChangeTeams` 0x8010718C) could show the final standings, with FINAL PLACEMENT (loc 0xD3682EB3) as `Title`.
- The unused `CupCheaterScene` (scene 10, `art/fe/cup_cheater.fen`, `Update` 0x800E8890) wins or loses a match, so
  it could skip a cup match. Nothing pushes it.
- Mixed sidekicks or a captain as a sidekick would need more than the one sidekick class that `CreateCharacters`
  0x80012C3C makes per side, which the sound loader, loading screens and cut scenes also assume. Each extra class costs
  about 0.7 MB of animation. A sidekick as a captain fails on `IsCaptain`.
- Kits per captain could use hue windows per captain, tuned with `research/recolour.py`, through the mirror matches'
  texture swap; a plain hue turn colours skin too. Or a tinted light ramp for the away side at 0x8011AA8C
  (`bl GetGameObjectLightRamp` in `DrawableCharacter::SendToGl`, the character in r26), which the Super Strike bypasses.
- Goal music past `STAD_Goal_4` and win music per captain are free slots for more music (`%%%` in a stream path is
  filled in by `Audio::TrackMgrFileNameParamLookup` 0x8014BB04). The unused jingles in `reference.md` could fill them.
- The Palace's blue sky (0x6F7B165A in `The_Palace.glt`) could replace the green one of The Lost Palace.

## Unused content on the disc

The full list is in "Unused on the disc" in `reference.md`. Ultra already uses `Peach_Toad_Stadium` (The Lost
Palace, `stadium.c`), the Dark_2 music (MENU MUSIC, `music.c`), `DifficultySuperhuman.ini` (SUPERHUMAN CPU, `teams.c`)
and the switched off items (BETA POWER UPS). The rest, most promising first:

| Content | What it takes |
|---|---|
| Super Mario Brothers and Super Mario World stream tests | little: the L/R stems convert to `.idsp` without re-encoding, as a value of MENU MUSIC or for a match |
| FEStadium as a ninth stadium | `lost_stadium.py` converts its old `.glt`. It plays in the Lost Palace's slot with rows in `GoalPostDimensions.ini` (a net width of 0 hangs `GoalieSave::AddToGrid`) and `Stadium.ini`; The Palace's flyby looks past it. A slot swap like `stadium.c` with a second spare on the carousel, or `MAX_STADIUMS`, five tables of 7 (`g_szStadiumName`, `StadiumEntries` 0x8029ADD4, the lighting, the order, the descriptions), `% 7` in the front end and many switches over the stadium id |
| `crowd/mad.glt` | a third crowd mood beside idle and happy, after a foul for one; not looked into |
| Other goal sounds, `Dark_2_Stinger_2b`, chants, hecklers, announcer lines for the sidekicks and Bowser | a hook for each moment they belong to; the free stream slots are above |
| French, German, Italian, Spanish and UK English `.loc` | a LANGUAGE setting that writes `g_Language`, which follows the disc ID; Ultra's own texts stay English and Japanese needs its fonts |
| `veterancup` and `snipercup` models | prizes for cups of our own |
| Killer cameras per captain, test balls | not looked into |
| Training_Stadium | Pipeline Central without crowd, billboards and pipe lift; in the Lost Palace's slot it hangs when the intro starts |

Not worth it: Koopadome and the Peach_Palace of `art/Environment` (they only load with the animated net off, and then
have no net), `art/Peach_Palace`, the screens that never shipped (only their layout is left), the sidekick variants (see
mixed sidekicks above), `LuigiGoalie.glg`, the old sound banks and `.song` files, the Lua scripts and the beta models
(below).

## Left out on purpose

- The Braindead CPU (`DifficultyBraindead.ini`), which does nothing.
- An unlimited goalkeeper, the HUD off, 10 or 25 items, giant items.
- HD texture packs, which only work in Dolphin or are too big for the glx pool. Dolphin looks for `G4QEJ8` or `G4Q`,
  not `G4QE01`.
- The beta models, which have the old `.glt` layout and other UVs and need a disc change per character.
- Project Citrus, whose netplay is plain Dolphin netplay and whose stat files read heap addresses our code moves.
- GameHacking's codes for the USA disc that Ultra covers another way, and "Allow Duplicate Team Captains", which breaks
  the Super Team's lock (`teams.c` does it per call).
