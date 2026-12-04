# MKA Endurance PS2 

Source code for the Endurance mode mod for Mortal Kombat: Armageddon (PS2, NTSC-U, SLUS-21410).

Endurance was only in the Wii version. This brings it to the PS2: 14 random opponents back to back on one health bar, then Blaze. Rejuvenate, koins, the announcer lines, drop-in opponents, the loading screen, the results screen and Blaze's ending all work like they do on the Wii.

If you just want to play it, grab the repacker from the [releases](../../releases) page. It patches your own ISO. Game files aren't included here or in the release.

## Screenshots

| | |
| --- | --- |
| ![Title card](screenshots/title_card.jpg) | ![Loading screen](screenshots/loading_screen.jpg) |
| ![Opponents defeated](screenshots/opponents_defeated.jpg) | ![Outstanding](screenshots/outstanding.jpg) |

The Wii's main menu scenes come along too (Cyrax, Raiden and Shao Kahn):

| | | |
| --- | --- | --- |
| ![Main menu, Cyrax](screenshots/main_menu_cyrax.jpg) | ![Main menu, Raiden](screenshots/main_menu_raiden.jpg) | ![Main menu, Shao Kahn](screenshots/main_menu_shao_kahn.jpg) |

## What's in here

Only the code that runs inside the game. It's written in C and MIPS assembly against the game's own functions. The addresses all come from reversing SLUS_214.10, with the Wii version (mk7.dol) as the reference for how Endurance works.

| File | What it does |
| --- | --- |
| `endurance_run.c` | Starting a run, the opponent list, ending the run |
| `endurance_swap.c` | Bringing in the next opponent mid-round, death traps, Rejuvenate |
| `endurance_drop_in.c` | The opponent dropping in from above |
| `endurance_win.c` | What happens after each win (the explosion, Rejuvenate), CPU difficulty, koins |
| `endurance_banners.c` | Title card, opponents defeated counter, results screen |
| `endurance_loading.c` | The ENDURANCE loading screen and title |
| `endurance_menu.c` | The Endurance entry in the main menu |
| `endurance_sounds.c` | Playing the Wii's Endurance sounds |
| `endurance_timer.c` | Round timer |
| `endurance_trace.c` | A small log in memory, handy for debugging with PCSX2 |
| `hooks.S` | Entry points the game jumps to from patched instructions |
| `game_calls.S` | Wrappers for game functions that take floats |
| `game.h`, `game_addresses.h` | Game functions, structures and addresses |
| `endurance.ld` | Linker script (loads at 0x009C4A00) |

The game itself still has to be patched to load this code, jump into the hooks, and hold the Wii's Endurance art, sounds and scenes. The repacker in the releases does that. The scripts that build those patches aren't part of this repo.

## Building

You need the [ps2dev](https://github.com/ps2dev/ps2dev) toolchain (`mips64r5900el-ps2-elf-gcc`) on your PATH. On Windows, WSL works fine.

```
make
```

That gives you `out/endurance.bin`. `make TEST=1` makes a test build where opponents have almost no health and don't fight back, so you can get through a run quickly.

## License

[CC BY-NC-SA 4.0](LICENSE). Share it and change it all you want, as long as you give credit, keep it under the same license, and don't make money from it. **Selling this mod, or discs and ISOs with it on them, isn't allowed.** Mortal Kombat and everything from the game belong to their owners.

## Credits

- Midway for Mortal Kombat: Armageddon and the Wii's Endurance mode
- The ps2dev team for the toolchain
- PCSX2 and Dolphin, used for testing and comparing against the Wii version
- Ermaccer, this wouldn't have been possible without his tools. The game's PAK archives and MKO scripts were worked out with his [PAKTool and mkoasm](https://github.com/ermaccer).
- MegaMike, for helping out with main menu renders
- A few 3D MK Nexus members for helping out with testing
- BOBCAMO, for letting me use his PC for most of this
