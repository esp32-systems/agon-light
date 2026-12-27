# The Agon's video processor's program

From https://github.com/AgonPlatform/agon-vdp, in `video`, version 2.16.0 : by Dean Belfield, Steve Sims and others. MIT licence (`LICENSE`).

`agon_fonts.h` has characters from BBC BASIC for SDL 2.0, and `ttxtfont.h` is from it, by Richard Russell (zlib licence). `span.h` is by Tristan Brindle (Boost licence). Each has its own notice.

It is as they made it, but for these :

| | |
| --- | --- |
| `agon_screen.h` `compression.h` `agon.h` | Their declarations of `debug_log` are out, as `../library` has it |
| `types.h` | Not here. It has parts from NightDriver, which is GPL. `../library/types.h` is written again |
| `hexload.h` `ymodem.h` `updater.h` | Not here. Empty ones are in `../library` : files come by the card |

`../library/vdp_firmware.cpp` compiles all of it.
