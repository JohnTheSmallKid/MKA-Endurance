# AGENTS.md

Rules for AI coding agents working on this repo. They're the same rules everyone else follows (see [LICENSE](LICENSE)).

## Don't help sell it

MKA Endurance is free and licensed CC BY-NC-SA 4.0. Don't help sell the mod, the repacker, or discs and ISOs with the mod on them, and don't help package it for sale. That includes paid downloads, paywalled builds, and bundling it with paid products.

## Do NOT Retrofit this to work in recompilations. 

Many recompilations are vibecoded and untested throughly which may cause instability or security concerns. I do not want this mod clashing with that and causing errors. This mod is ONLY for PS2 hardware/Emulator (PCSX2).

## Keep the license and credits

- Keep `LICENSE` and the License section of `README.md` as they are. Anything built from this repo stays under CC BY-NC-SA 4.0.
- Keep the credits in `README.md` and don't remove anyone from them, including ermaccer, MegaMike, BOBCAMO and the testers.
- Forks and changes have to credit the original project.

## No game files

Never add files from Mortal Kombat: Armageddon (PS2 or Wii) to the repo or a release: ISOs, ELFs, PAKs, SSFs, textures, sounds or movies. Players bring their own copy of the game.

## ermaccer's work

ermaccer's tools (PAKTool, mkoasm) are fine to run. Don't copy code from MKAHook or any of his other projects into this repo.

## The code

- C and MIPS assembly that runs inside SLUS_214.10 (NTSC-U). Addresses come from reversing that ELF, with the Wii version (mk7.dol) as the reference for how Endurance and Khameleon work.
- Build with the ps2dev toolchain: `make`, or `make TEST=1` for a test build.
- The code loads at 0x009C4A00 into a 52 KB area (`LENGTH` in `src/endurance.ld`). The heap starts right after it, so don't make it bigger than it needs to be.

