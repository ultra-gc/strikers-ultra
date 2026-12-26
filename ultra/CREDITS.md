# Ultra credits

This file is the source for the credits. The in-game credits (`src/features/credits.c`, shown before the game's own)
and the Credits section of the site's `strikers/index.html` are kept in line with it by hand. As in Double Dash Ultra
(mkdd-ultra's `ultra/CREDITS.md`), everyone whose work or code is in the game is credited, and research and tools a
part depends on get a thanks.

Not credited:
- ideas for game modes taken from other games;
- general tools: devkitPPC, Pillow, LagoLunatic's `bti.py`;
- Spleen, the crash screen font by Frederic Cambus, whose BSD 2-clause licence ships with the site as
  `strikers/spleen-license.txt`, as in Double Dash Ultra;
- the Impact font (rendered into images, fetched from Microsoft's installer), and our pictures for the title screen,
  banner, buttons and lost stadium, made with an image generator or from the game's logo (`title_screen.py`,
  `banner.py`, `buttons.py`, `lost_stadium.py`).

## The list

**Made by** AsmGecko

**Thanks**
Double Dash Deluxe, for the ideas behind boot.dol
Next Level Games, for the beta content on the disc
RenolY2 for gc-c-kit
cristian64 for MKDD Extender

**Decompilation**
yannicksuter and the smstrikers-decomp team

**Debug codes**
Ralf

Thank you for playing!

## Sources

| Who | What | Where |
|---|---|---|
| yannicksuter and the smstrikers-decomp team | the decompilation that every hook and struct comes from, 100% matched for the USA disc | `src/game.ld`, `src/game.h`, `strikers.sh decomp` |
| Ralf | his debug codes on gc-forever pointed us to the game's debug switches (the DEBUG page) | `src/ultra.h`, `src/ultra.c` (`apply_debug`) |
| RenolY2, cristian64 | gc-c-kit, as shipped with the Extender, built our code before `geckokit.code` replaced it | `geckokit/geckokit/code/` |
| Next Level Games | the content left on the disc that the mod switches back on | `src/features/stadium.c`, `src/features/music.c`, `src/features/teams.c` |
| Double Dash Deluxe | the ideas behind boot.dol: booting the retail disc ourselves and a page that waits for the disc. Our version is written from the game's own code and the SDK (Deluxe is AGPL; none of its code is here) | `geckokit/geckokit/loader/`, `ultra/loader/` |
| ChaN | FatFs R0.16, which boot.dol uses to find the game's image on a card (its own BSD-style licence; fetched through `third-party.json`, not in git) | `geckokit/geckokit/loader/fat.c` |
