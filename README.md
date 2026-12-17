# MKA Endurance PS2 

Source code for the Endurance mode mod for Mortal Kombat: Armageddon (PS2, NTSC-U, SLUS-21410).

Endurance was only in the Wii version. This brings it to the PS2: 14 random opponents back to back on one health bar, then Blaze. Rejuvenate, koins, the announcer lines, drop-in opponents, the loading screen, the results screen and Blaze's ending all work like they do on the Wii.

It also brings back content the PS2 never had or never used:

- **Khameleon**, the Wii's extra fighter, with her own model, moves, voice, loading screen and arcade ending. She's in the left Kreate-A-Fighter spot on the select screen, like on the Wii.
- **Nexus Arena** from Mortal Kombat: Deception, with its death traps, music and loading screen.
- **Monolith of Delia** and **Monolith of Argus**, two Konquest arenas the PS2 never let you pick.

Plus palette select. Press Circle on character select to swap the fighter you're on to their other palette (the one the game only used for mirror matches), and hold Start when you pick for their alternate costume like normal. It works for the dummy in practice too.

And some fixes for the game itself:

- Endurance's CPU goes by the Kombat difficulty in Options, from barely fighting back on novice up to max. Impossible is still there for when you want to suffer.
- No more CPU fighters standing frozen in place for a few seconds, in Endurance or Arcade.
- No more blood footprints all over the arcade endings.
- Works with ermaccer's MKAHook (free cam, random ladders) in the PCSX2 plugin fork. The patched game keeps the original's CRC so the plugin still loads. Random ladders won't pick Khameleon.

If you just want to play it, grab the repacker from the [releases](../../releases) page. It patches your own ISO. Game files aren't included here or in the release.

## Screenshots

| | |
| --- | --- |
| ![Title card](screenshots/title_card.jpg) | ![Loading screen](screenshots/loading_screen.jpg) |
| ![Opponents defeated](screenshots/opponents_defeated.jpg) | ![Outstanding](screenshots/outstanding.jpg) |

Khameleon, on the select screen, her loading screen, and in Endurance:

| | |
| --- | --- |
| ![Khameleon on the select screen](screenshots/khameleon_select.jpg) | ![Khameleon's loading screen](screenshots/khameleon_loading_screen.jpg) |
| ![Khameleon in Endurance](screenshots/khameleon_rejuvenate.jpg) | |

The Wii's main menu scenes come along too (Cyrax, Raiden and Shao Kahn):

| | | |
| --- | --- | --- |
| ![Main menu, Cyrax](screenshots/main_menu_cyrax.jpg) | ![Main menu, Raiden](screenshots/main_menu_raiden.jpg) | ![Main menu, Shao Kahn](screenshots/main_menu_shao_kahn.jpg) |

## What's in here

- `src/` the code that runs inside the game, C and MIPS assembly against the game's own functions
- `build/` the scripts that compile the code
- `repacker/` the program players use to patch their ISO
- `docs/` how the harder parts work

The game file changes (art, models, scripts, sounds) were made with ermaccer's and Allen's tools and ship as the patch in the releases, they aren't in here. The addresses all come from reversing SLUS_214.10, with the Wii version (mk7.dol) as the reference for Endurance and Khameleon.

### The code

| File | What it does |
| --- | --- |
| `endurance_run.c` | Starting a run, the opponent list, ending the run |
| `endurance_swap.c` | Bringing in the next opponent mid-round, death traps, Rejuvenate |
| `endurance_drop_in.c` | The opponent dropping in from above |
| `endurance_win.c` | What happens after each win (the explosion, Rejuvenate), CPU difficulty, koins |
| `endurance_banners.c` | Title card, opponents defeated counter, results screen |
| `endurance_loading.c` | The ENDURANCE loading screen and title, the loading screen table |
| `endurance_menu.c` | The Endurance entry in the main menu and its scenes |
| `endurance_sounds.c` | Playing the Wii's Endurance sounds |
| `endurance_timer.c` | Round timer |
| `endurance_ai.c`, `endurance_impossible.c` | CPU difficulty and the secret mode |
| `endurance_trace.c` | A small log in memory, handy for debugging with PCSX2 |
| `khameleon.c` | Khameleon's file, the bigger character table |
| `specials.c` | Her special moves |
| `stages.c` | The bigger stage select list, the Monoliths |
| `nexus.c` | Nexus Arena's file, death traps, screams and crumble |
| `screens.c` | Loading scenes for the new stages |
| `music.c` | Every new sound (Nexus, Khameleon) |
| `endings.c` | Clears blood footprints before an arcade ending |
| `palettes.c` | Palette select on character select |
| `hooks.S` | Entry points the game jumps to from patched instructions |
| `game_calls.S` | Wrappers for game functions that take floats |
| `game.h`, `game_addresses.h`, `restored.h`, `endurance.h` | Game functions, structures and addresses |
| `endurance.ld` | Linker script (loads at 0x009C4A00) |

### Docs

- [docs/khameleon.md](docs/khameleon.md) how Khameleon got onto the PS2: her model, textures, scripts, animations, sounds and everything in the exe
- [docs/stages.md](docs/stages.md) the Monoliths and Nexus Arena
- [docs/building.md](docs/building.md) building it yourself

## Building

You need the [ps2dev](https://github.com/ps2dev/ps2dev) toolchain (`mips64r5900el-ps2-elf-gcc`) on your PATH. On Windows, WSL works fine.

```
make
```

That gives you `out/endurance.bin`. `make TEST=1` makes a test build where CPU opponents have almost no health and Endurance ones don't fight back, so you can get through a run or the arcade ladder quickly.

The exe patch in the releases loads it into the game, see [docs/building.md](docs/building.md).

## License

[CC BY-NC-SA 4.0](LICENSE). Share it and change it all you want, as long as you give credit, keep it under the same license, and don't make money from it. **Selling this mod, or discs and ISOs with it on them, isn't allowed.** Mortal Kombat and everything from the game belong to their owners.

## Credits

- Midway for Mortal Kombat: Armageddon, the Wii's Endurance mode and Khameleon, and Mortal Kombat: Deception's Nexus
- The ps2dev team for the toolchain
- PCSX2 and Dolphin, used for testing and comparing against the Wii version
- Allen, for his Blender script that comes with ermaccer's [mkmodeltool](https://github.com/ermaccer/mkmodeltool).
- Ermaccer, this wouldn't have been possible without his tools. The game's PAK archives and MKO scripts were worked out with his [PAKTool and mkoasm](https://github.com/ermaccer). A lot of this also follows his [MKAHook](https://github.com/ermaccer/MKAHook) and [MKDHook](https://github.com/ermaccer/MKDHook)/UMKD work, so credit to him for:
  - Nexus Arena in Armageddon. MKAHook already loaded it with the same file table (`stage.c`), mine does it the same way.
  - The character table layout at 0x59FE60 and swapping in a bigger copy of it (MKAHook `character.c`), which is how Khameleon gets her slot.
  - The character and stage lists (MKAHook `mkarmageddon.h`) and a bunch of addresses he found first: play sound, set process, text, random, select archive, frame counter, match winner and the two player slots.
  - Loading new code right where the program ends as its own segment and moving the heap up, his UMKD/MKDHook trick.
  - The naming style of the asm hooks (`..._check`), from MKDHook's `generic_asm.s`.
  - The PS2 skinned model format Khameleon's model is written in, which his [mkmodeltool](https://github.com/ermaccer/mkmodeltool) already reads and writes. Her model packets follow the same layout.
- MegaMike, for helping out with main menu renders
- A few 3D MK Nexus members for helping out with testing
- BOBCAMO, for letting me use his PC for most of this
