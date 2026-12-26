# Loading times

Measured in Dolphin in fields (1/60 s). Dolphin emulates the disc like the hardware (2.1 to 3.3 MB/s, seeks of 35 to
75 ms or more), the CPU only roughly. Addresses are USA (G4QE01).

## A match load

From A on the stadium screen to the kickoff, The Palace:

| | Retail | Ultra |
|---|---|---|
| Stadium screen to kickoff | 18.5 s | 10.2 s |
| Boot to the title, pressing through | 24.3 s | 13.6 s |

Before packing ("Compression" below), the VS loading screen took about 11.0 s:

| Step | Time |
|---|---|
| Building the VS screen | 0.4 s |
| Menu teardown and setup | 0.75 s |
| Effects (`templates.fx`, `scripts.fx`, `effects.glt`) | 1.25 s |
| Stadium | 2.1 s |
| Sound groups into ARAM | 1.4 s |
| Physics and NPCs | 0.5 s |
| Ball and the 10 players | 2.95 s |
| Cameras | 0.1 s |
| Texts, fonts, HUD | 0.9 s |

The other 1.9 s is the match intro: the flyby until A and the glass wipe. The tests press A on scene 77; a player who
doesn't press sees 25.4 s of intro.

About 80 % of the load is the disc. With an instant disc the load takes 1.9 s, of which 0.9 s is still read overhead.
The CPU part was 1.15 s, and 0.5 s of that was `atof` on the numbers in `templates.fx`, which `features/loading.c`
speeds up.

To see where a load spends its time, a copy of `tests/dolphin_script.py` can read r1 every field
(`registers.read_gpr(1)`), follow the back chain and name the functions with `symbols.txt`.

The stadium select opens `StadiumsUI.Res` once for each of its seven pictures and reads the header and the directory
each time, so a directory at the end of the file costs a seek per picture. That made the team select freeze a second
longer.

## Memory

ARAM is full: the primary sound stack is about 4.3 MB, the secondary 2.7 MB and the virtual memory 9 MB. Main RAM has
410 to 575 KB free at the worst moment of a load, about 20 KB less than at the kickoff.

`VMInit` puts its page table of 64 KB on the first 64 KB boundary past the arena (`__VMBASEInitPageTable`
0x8025FEA8), and the gap before it is lost unless it fits the two small tables (0x5000 bytes). Our code is at the start
of the arena, so the heap lost up to 44 KB as our code grew. `ultra_page_table` in `ultra.c` takes the table from
whichever end of the arena loses less; the top loses about 20 KB, so a debug build got 21 KB back.

## Tried and left out

| Idea | Gain | Why not |
|---|---|---|
| Not pushing the loading screen's way out at all | 0.28 s | kept as it is |
| Skipping the match intro, a shorter ball intro, no loading music | 0.4 s | kept as it is |
| Keeping the match sound groups in ARAM over the menu | the next match with the same groups | the first match after a boot gets 0.5 s slower; a rematch or series never reloads them |
| Reading only a group's samples from `sebring.samp` | 0.05 to 0.12 s | the drive reads ahead, so the tail of a chunk is nearly free |

## Compression

`ultra/pack.py` deflates 212 of the files a match reads (53.5 MB to 26.1 MB) and `features/unpack.c` inflates them
while the next 32 KB is read ("Packed files" in `docs/ultra.md`). Four of the game's readers do it:

| Reader | Hook | Files |
|---|---|---|
| `glplatLoadTextureBundle` 0x801B7CB0 | its `bl nlOpen`, three `bl nlRead` and `bl nlClose` | `.glt`, a stream per read |
| `nlLoadEntireFileToVirtualMemory` 0x801CF04C | entry | `.glg`, `.sanim` |
| `nlLoadEntireFile` 0x801CEB90 | entry | `.wld`, `.cam`, `english.loc` |
| `fxLoadEntireFileHigh` 0x801F7B78 | entry | `.fx` |

These are read by other paths and stay unpacked: the cup trophies, crowd and jumbotron (`nlLoadEntireFileAsync`),
`art/nis`, `.res`, `.Dmn`, `.fen`, audio and movies. The small text files (`.ini`, `.trg`, `.shier`, `.cph`) are
not packed either: at a few KB each, reading them takes no longer than inflating them.

From the loading screen to the kickoff, The Palace, with the current disc layout (560 MB before, 532 MB packed):

| | Before | Packed |
|---|---|---|
| Dolphin | 13.5 s | 10.4 s |
| Dolphin with the CPU at half speed | 13.8 s | 10.8 s |

In Dolphin the unpacked load barely depends on the CPU, the packed one a little more. Dolphin inflates about 13 MB/s
where a GameCube does 4 to 8 (a 2.5 MB course in Double Dash Ultra loads in 0.62 s zipped against 0.88 s raw), so the
half speed row is the closer one. A match unpacks about 12 MB from 5.6 MB in 64 files. Chunks of 8, 16 and 32 KB gave
10.8, 10.7 and 10.6 s on the earlier disc layout (11.9, 11.6 and 11.1 s at half speed): every read costs about a
millisecond.

An unpack takes 71 KB of the heap while it runs, at moments with over 560 KB free, so the worst moment of a load is
still the end: 401 to 562 KB free against 406 to 565 KB, the difference being the 6 KB our code grew. Models and
animations skip the game's 512 KB bounce buffer.

All the files a match can read are 57.7 MB: 28.2 MB with deflate at level 9, 31.7 MB with LZ4HC and 35.5 MB with
the fastest LZ4, which unpacks about 4 times faster.
