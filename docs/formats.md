# File formats

The game's file formats, as far as we needed them. `research/` has scripts that read them. Addresses are USA (G4QE01),
all files big endian.

## .fen (screens)

One package per screen in `art/fe/`; `SceneEntryTable` 0x802A9080 maps a scene id to its file. `research/fen_dump.py`
lists one.

A package is a 16 byte header (`FENL`, version 1, data length, pointer table length), the data, then a table of u32
offsets of pointers. `FEScene::LoadPackage` 0x80209E54 loads the data into one heap block and relocates them (0xFFFFFFFF
becomes NULL):

| Object | Layout |
|---|---|
| `FEPackage` (offset 0) | component list +0, `FEPresentation*` +4, resource ring +8 (textures, one font), object library +0xC |
| `FEPresentation` | slide ring +0, current slide +4, time +8 |
| `TLSlide` | next +0, instance ring +8, animations +0xC, start +0x10, duration +0x14, time +0x18, name[32] +0x20, hash +0x40 |
| `TLInstance` (0x80) | next +0, prev +4, children +8, library object +0xC, name[32] +0x18, hash +0x38, type +0x78 (1 layer, 2 image, 3 text, 4 component, 5 group), visible +0x7E |
| `TLTextInstance` (0x104) | loc id +0x80, flags +0x90 (bit 8: draw the loc string), `m_pFontString` +0xEC, user string `u16*` +0xF4 |
| `TLComponentInstance` (0x84) | local time +0x80; its `TLComponent` has a slide ring +0x68 and the active slide +0x6C |
| library objects | `FELibObject` 0x68 (name, hash, default attributes); `FEText` the font +0x68; `FEImage` the texture +0x68 |

A ring's pointer is the last node, whose `next` is the first. Names match by `nlStringLowerHash` 0x801D27C0
(h = 0xFFFFFFFF, then h = h * 33 + the lowercase byte). Animations rewrite their nodes every update, so change only
nodes that don't animate.

## .loc (strings)

`art/fe/<language>.loc` has a header of 20 bytes (`NLOC`, version 1, the language id, the count, flags), then `count`
pairs (hash, offset in u16 units) sorted by hash, then zero terminated UTF-16. The hash is `nlStringLowerHash` of the
key. The file is reloaded at every match (`g_pLocalization` 0x80374460), so copy a string instead of keeping a pointer.
Useful ids: ON 0x0A7C, OFF 0x1595A, BACK 0x254E70, P1..P4 0xA60..0xA63, VS 0x0B68, STANDINGS 0x42A603D1, FINAL
PLACEMENT 0xD3682EB3, PLAYER 0xE068CA6B, READY! 0x05F2CD14.

The menus' font `FOT-RodinProB18` has A to Z, a to z, the digits and `:/()-`. In a match `fot-rodinprob18` and
`cepoitalic24` (with a built-in black outline) have all of ASCII 0x20 to 0x7E. The colours in `PAD_COLOURS` 0x8029A638
are P1 FAE335, P2 40C4E4, P3 08DD3F and P4 B8494C; scores are FFA800 and the HUD clock FFFFE0.

## .glt (texture bundles)

A retail bundle is `PTLG`, a count and entries of 16 bytes {hash, offset, size}; each texture has a header of 0x20
bytes, then the swizzled GX data with all mips (and a CI8 palette). Names are hashes of the case sensitive
"folder/name". There is no checksum or compression, but one texture must fit the 0x40800 byte read buffer. Avoid I4
(`GCTextureSize` 0x801C2668 looks wrong for it). `research/glt.py` and `gltdump.py` read them.

The old layout (the unused stadiums and prototype characters) has a file header of 0x10 bytes, the dictionary at 0x10
(entries of 16 bytes), texture headers of 0x18 bytes (the retail header up to `numEntries` at 0x14, without its 8 pad
bytes) and the data from 0x10 + count * 16. The retail loader crashes on it; `features/stadium.c` converts the lost
stadium's as it loads.

Textures go into the glx resource pool instead of the heap. The pool is a 12 MB bump allocator (`ResourceMemSize`
0x80373FDC, free `glx_GetFreeMemory` 0x801B7224) released by marks (`glResourceMark`, `glResourceRelease`), and running
out of it hangs the game.
`PlatTexture`: 'PTEX' +0, width +4, height +6 (u16), levels +8, format +0xC (2 CMPR), data +0x14, GXTexObj +0x24.

`gl_ModifyAddMapping(GLMod_DiffuseTex, normal, swap)` 0x801D906C in `DrawableCharacter::SendToGl` swaps any texture of
a model, which is how sidekicks wear their captain's colours (cCharacter +0xC4 normal, +0xC8 swap). A captain's body is
the only coloured texture of its bundle, CMPR 512x512 for most.

## Streams

`audio/data/streams/StreamNames.txt` (lines `Name = path`) is read into a table sorted by `nlStringLowerHash(name)` at
`g_pTrackManager` 0x80373BC0 +0x0C (count +0x10). `StreamTrack::QueueStream` 0x80155E14 looks the path up each time,
so a path can be pointed at another file. Volume and fade come from `FEStreams.txt`. `nlOpen` 0x801D0740 accepts `..`.

The player only plays interleaved stereo `.idsp`. Such a file has `IDSP`, the interleave (0x6B40, or 0xA0E0 for
FE_Main_Options), the byte length per channel (padded to 32), the DSP headers of L at 0x0C and R at 0x6C (0x60 each),
then the data from 0xCC in alternating L and R blocks of the interleave, the last one shorter. A missing file makes
`Open` work on NULL, so check with `nlOpen` first. An `_L.dsp` and `_R.dsp` pair becomes an `.idsp` without re-encoding.

`sebring.samp` holds 787 ADPCM samples in 46 sound groups (listed in `sebring.proj`), `sebring.sdir` has 0x20 bytes
per sample with its offset at 4; `ultra/sort_samples.py` has the details.

## A stadium's files

`WorldManager::LoadWorld(name)` 0x8019ACA4 makes a `BasicStadium(name)`, then loads by the lowercased name:

| Needs | Missing |
|---|---|
| `art/Environment/<N>/<N>.glt`, `<N>.glg` (packets of 0x4A bytes), `<N>.wld` (objects of 0xE0 bytes) | a crash or "Failed to load the game world" |
| the physics chunk 0x8001D000 of the `.wld`, the objects `<n>/NetMesh` and `<n>/NetMesh01` | a crash |
| the helpers `<n>/FieldCorner`, `<n>/PenaltyCorner` | the default field size |
| `<n> net width` ... rows of `GoalPostDimensions.ini` | a goal mouth of size 0 |
| `<n> pitch` of `Stadium.ini`, `PlanarShadow.ini` | grass, default shadow |
| `<n>-GameplayInvisibleModels.bin` | nothing hidden in play (slower) |
| `art/crowd/<n>_idle.glt`, `_happy.glt` | the error texture on the crowd |
| the fog, picked by name in the constructor | the last fog stays |

Everything else is picked by the stadium's number. Object and helper hashes are the lowercase hash of the name with the
folder as a prefix (`research/wldnames.py`).
