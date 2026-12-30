# MKA Endurance PS2

Source code for my Mortal Kombat: Armageddon mod (PS2, NTSC-U, SLUS-21410).

It started as a port of the Wii's Endurance mode and grew from there. Endurance is 14 random opponents back to back on one health bar, then Blaze. Rejuvenate, koins, the announcer lines, opponents dropping in, the loading screen, the results screen and Blaze's ending all work like they do on the Wii.

What else is in it:

- Khameleon, the Wii's extra fighter. Her own model, moves, voice, loading screen and arcade ending. She's in the left Kreate-A-Fighter spot on the select screen like on the Wii.
- Two stages from Mortal Kombat: Deception. Nexus Arena with its death traps, and the Pit, where you can knock your opponent off the bridge onto the spikes. Both have their music and their own loading screens.
- Monolith of Delia and Monolith of Argus, two Konquest arenas the PS2 never let you pick.
- Palette select. Circle on character select swaps the fighter you're on to their other palette, hold Start when you pick for the alternate costume like normal. Works for the practice dummy and online.
- Other costumes. Press L2 on character select, Circle does their palettes too.
- More palettes on Circle for some fighters.
- The CPU can show up in the other costumes in Arcade and Endurance.
- Impossible Arcade. Put the difficulty on max while holding L1 + R1. You slowly bleed out while the CPU heals, it never runs out of breakers, punishes what you miss, and parries the strings you keep repeating. If you lose it t-bags you and most of the time does a fatality on you, even full ultimates.
- Fighters blink now, on character select too. Everyone except Moloch and the ones with masks or covered eyes, like Blaze and the cyborgs.
- Arcade ladders on Options > Gameplay. LADDER picks the PS2's ladders, the Wii's (two the PS2 never had, and Khameleon shows up on three), or random, where the fighters, stages and their costumes and palettes are all rolled. STAGES (all, arenas or Konquest only) rerolls the stages on any of them, Endurance too.
- The Xbox button layout. Pick PS2 or Xbox in the controller settings, each player gets their own, and the button prompts and move list follow it. It uses the Xbox version's own button art.
- Languages. LANGUAGE in Options > Video has English, Spanish, German, French, Italian and Brazilian Portuguese, and it saves with your profile.
- Widescreen actually stays on now. Your setting gets saved with your profile instead of resetting every boot. Your memory card still works with the regular game.

And fixes for the game itself:

- Endurance's CPU goes by the Kombat difficulty in Options, from barely fighting back on novice up to max. Impossible is still there if you want to suffer.
- No more CPU fighters standing frozen for a few seconds, in Endurance or Arcade.
- No more blood footprints all over the arcade endings.
- Every Arcade run gets a new ladder, not the same one every boot.
- Random ladders don't give you the same stage over and over.
- Sub-Zero's face, Daegon and Noob's face damage, Onaga's shoulder, Kung Lao's cloth and a few misspelled fighting styles.
- Motaro and Sheeva bleed green, and Raiden's lightning is red.

Runs on a real PS2, a backwards compatible PS3 and PCSX2. ermaccer's MKAHook still works with it for the free cam (the patched game keeps the original's CRC so the plugin loads). The mod's ladders win over MKAHook's.

If you just want to play it, grab the repacker from the [releases](../../releases) page. There's one for Windows, Linux, Mac and Android. It patches your own ISO. Game files aren't included here or in the release.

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

A few of the other costumes (L2 on character select):

| | |
| --- | --- |
| ![Another costume](screenshots/monster.jpg) | ![Another costume](screenshots/ghost_liu_kang.jpg) |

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
| `endurance_parry.c` | The CPU learning your strings, parrying and breaking combos in Impossible Arcade |
| `endurance_taunt.c` | The CPU's t-bag and fatality in Impossible Arcade |
| `endurance_trace.c` | A small log in memory, handy for debugging with PCSX2 |
| `khameleon.c` | Khameleon's file, the bigger character table |
| `specials.c` | Her special moves |
| `stages.c` | The bigger stage select list, the Monoliths |
| `nexus.c` | Nexus Arena's file, death traps, screams and crumble |
| `pit.c` | The Pit's file, keeping fighters inside its walls, the fade after the death trap |
| `screens.c` | Loading scenes for the new stages |
| `music.c` | Every new sound (Nexus, the Pit, Khameleon) |
| `endings.c` | Clears blood footprints before an arcade ending |
| `palettes.c` | Palette select on character select |
| `looks.c` | The other costumes and palettes (L2 and Circle on character select) |
| `faces.c` | Blinking, and the faces fighters make when they attack or get hit |
| `select_blinks.c` | Blinking on character select |
| `ladder.c` | PS2, Wii and random arcade ladders, the STAGES setting |
| `settings.c` | Widescreen that stays on, the Xbox button layout, the mod's saved settings |
| `hooks.S` | Entry points the game jumps to from patched instructions |
| `game_calls.S` | Wrappers for game functions that take floats |
| `game.h`, `game_addresses.h`, `restored.h`, `endurance.h`, `shared.h` | Game functions, structures and addresses |
| `cpu_brain.h`, `select_screen.h` | The same for the game's AI and for character select |
| `endurance.ld` | Linker script (loads at 0x009C4A00) |

### Docs

- [docs/khameleon.md](docs/khameleon.md) how Khameleon got onto the PS2: her model, textures, scripts, animations, sounds and everything in the exe
- [docs/stages.md](docs/stages.md) the Monoliths, Nexus Arena and the Pit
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

Please don't port this into recompilations. It's made for real PS2 hardware and PCSX2 only, and I don't want it causing errors or getting blamed for them somewhere else.

## Credits

- Midway for Mortal Kombat: Armageddon, the Wii's Endurance mode and Khameleon, Mortal Kombat: Deadly Alliance's fighters, and Mortal Kombat: Deception's Nexus, the Pit, Monster, Ghost Liu Kang and Smoke's colors
- The ps2dev team for the toolchain
- PCSX2 and Dolphin, used for testing and comparing against the Wii version
- Allen, for his Blender script that comes with ermaccer's [mkmodeltool](https://github.com/ermaccer/mkmodeltool).
- Ermaccer, this wouldn't have been possible without his tools. I used his [PAKTool, mkoasm](https://github.com/ermaccer) and [mkmodeltool](https://github.com/ermaccer/mkmodeltool) to work with the game's files, and used [MKAHook](https://github.com/ermaccer/MKAHook), [MKDHook](https://github.com/ermaccer/MKDHook) and UMKD as reference to better understand how the game works. He had Nexus in Armageddon, random ladders, Circle for alternate palettes and the bigger character and stage tables working before I did, and a bunch of the game's addresses were found by him first. None of his code is in here. He also made the fix for Sub-Zero's face.
- MegaMike, for helping out with main menu renders, fixing the misspelled fighting style names, and letting me put stuff from his Armageddon mod pack in here. The fixes for Noob, Smoke and Onaga come from it too
- Froster, for all the Light Raidens, Dark Raiden's colors, Raiden's red lightning and Mavado's hooksword trail
- 972oTev, for Human-Ghost Liu Kang
- X-9, for Motaro and Sheeva's green blood and textures
- JayohJay, for Daegon's face damage fix and Monster's announcer clip
- TeriosKrim, for Monster's green palette
- Gledson999 (Canal Retro Jogos) and Brazilian Warriors, for the Brazilian Portuguese translation, made with Swuforce's tool, and thanks to gdkchan
- NCU, for Nexus and The Pit loading screen pictures
- A few 3D MK Nexus members for helping out with testing
- BOBCAMO, for letting me use his PC for most of this
