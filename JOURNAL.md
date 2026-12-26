# Journal

What was done, what was decided and why, and mistakes found along the way. Newest entries at the bottom.
Cut content, cheats, bugs and curiosities go in [docs/tcrf.md](docs/tcrf.md). The plan is in [PLAN.md](PLAN.md).

## Decisions

| # | Decision | Why | Alternatives |
| --- | --- | --- | --- |
| D1 | Base the game on the decompiled full version, not on the old remake's logic | Owner's request. The old logic was made by eye from the demo | Extend the old remake |
| D2 | One game core, with separate Windows and N64 layers | The same tested rules run on both | Two ports |
| D3 | NuSystem for N64; ignore libdragon | Owner's request | |
| D4 | Match behaviour, not machine code | Goal is a game that plays the same on two new systems | Byte-for-byte rebuild |
| D5 | Original files, raw decompiler output and extracted art stay outside the repository | The repository is public and the licence forbids redistribution | Commit them |
| D6 | Work on the branch `decompiled-remake` | Keeps the finished 2018 version on `master` intact | Work on `master` |
| D7 | 60 fps drawing, with game logic at its own speed | Owner wants 60 fps; the original logic runs slower than that | Speed up the logic, which changes the game |

Open questions for the owner are listed at the end of the plan.

## Timeline

### 2026-12-26
- **Archive extracted.** The game is version 1.03 "Unabridged". Beside it is a `GamesLite` folder from an
  Android DOSBox app, not part of the game. SHA-256 of `B&ARROW.EXE` starts `ede4b944`, of `B&AMUSIC.DLL` `59cb0879`.
- **It is the full version.** 22 levels plus an ending are present in both the text and the level code.
  The 2018 remake has levels 1 to 12.
- **Program examined** with `tools/re/ne_info.py`: 16-bit Windows program, two code sections, not packed.
- **First decompilation** with headless Ghidra 12.2 (`tools/re/DumpAll.java`). About 50 game functions. Found the
  object table (20 slots of 30 bytes), the main tick, the level setup, the random generator and the save format.
- **Art extracted** with `tools/re/extract_bitmaps.py`: 82 bitmaps, all 16-colour, 247 KB as N64 textures.
- **Help file read** with `tools/re/help_text.py`. The author describes a bug he kept on purpose.
- **N64 logo examined** with `tools/re/check_logo_mesh.py`. The model is sound; lighting directions are being
  shown as colours.
- **Speed problems in the N64 code** found by reading it. Not measured yet.
- **Difference found in the 2018 remake:** the losing messages for the vulture level and the whirlwind level are
  swapped compared with version 1.03. The demo has not been checked, so it may have had them that way.
- **Toolchain:** the N64 SDK with NuSystem is already installed in WSL from Pickle Wars.

### Mistakes and corrections
- Ghidra prints wrong names for many constants in this program (pieces of error messages instead of segment
  numbers) and shows Windows call arguments in reverse order. Findings that matter were re-checked in the
  disassembly.
