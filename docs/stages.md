# The restored stages

Four stages come back to stage select (R2 on the character select screen in
modes other than Arcade): MONOLITH OF DELIA and MONOLITH OF ARGUS from
Konquest, and NEXUS ARENA and THE PIT from Mortal Kombat: Deception.

## Stage select

Stage select's list (`0x005A2A20`, 12 bytes a stage: stage number, picture
name, icon bits) has 34 stages and the count is baked into a lot of places.
`Restored_StageSelectList` in `src/stages.c` is the same list with the three
new ones, and the exe patch points the 8 places that build its
address at it and fixes the counts and the wrap-around. The patcher checks the
new list is the game's 34 in the same order plus the three.

`IsStageLocked` (`0x00141770`) jumps to `Restored_IsStageLocked`, which keeps
the new ones always open. The game's check treats anything from 57 up as
locked and uses two 64-bit unlock masks.

The pictures (`BGS_<stage>`, 256x128) go into `pselart.ssf` group 0.
The game finds them by name.

## The Monoliths (stages 29 and 35)

Both are full stages on the PS2 disc already: entries 29 and 35 of the
stage table (`0x005A09FC`, 0x18 bytes a stage), with scripts, names and
loading screens. Konquest uses them, stage select never offered them.

- **Arena.** Their scripts ask for the arena from the Konquest level
  (`obelisk_01.sec` / `obelisk_02.sec`). In Konquest that's already loaded.
  Anywhere else the loader looks in the stage's own file and finds nothing.
  The arena load (`0x00151FC0`) goes through `Restored_LoadStageGroup`, which
  loads the group from the level's file when the normal lookup fails.
- **Pictures.** Made from their Konquest loading screens
  (`scr_kqoblst1.sec` / `scr_kqoblst2.sec` in `screen_engine.ssf`, six pieces
  making 896x320), cropped to 2:1 and scaled down.
- **Delia's loading screen.** The game's path is `kqoblst1/kq_obelisk2`, but
  the `kq_obelisk2` screen is in `scr_kqoblst2.sec`. A typo in the game, so it
  never had one. It points at `kqoblst2/kq_obelisk2` now.

## Nexus Arena (stage 55)

ermaccer's MKAHook got Nexus loading in Armageddon first (`stage.c` there),
this works the same way. Credit to him.

The PS2 disc still has `art/nexus_arena.ssf`, compiled for Armageddon, but
nothing refers to it. Stage table entry 55 was `kart_track_straightaway`, a
Motor Kombat test track nothing reaches, and that's the one it takes over.
Deception's own copy of the stage couldn't be used, its scripts are from a
different compiler.

- **The file.** Every `.ssf` needs a table of contents in the exe. Nexus's is
  in `src/nexus.c`, with the group names Deception's table uses
  (`SLUS_208.81`, `0x005A5F00`). The patcher checks it against the file.
- **Name.** Stage table word 4 is an index into the `permanent_strings`
  string lists in `gameart.ssf`. NEXUS ARENA gets added (index 78)
  to all five languages.
- **Picture.** Deception's own `BGS_NEXUS` from its `pselect.ssf`. Its
  texture header is 4 bytes shorter than Armageddon's, otherwise the same.
- **Death traps.** Knocking someone into a pillar or the outer wall puts
  them in a danger zone (pillars `0x12C-0x137`, wall `0x138-0x143`). The zone
  script gives them the reaction that runs `do_pillar_hit` / `do_wall_hit`,
  and those expect the zone number in local 8. Nothing in Armageddon ever
  fills that in, so they always took the "out of range" path: fade out and
  put both fighters back in the middle. `src/nexus.c` remembers the last zone
  the script asked about (native 2:214) and hands it to those two when they
  start (native 3:542).
- **Music.** Deception's `music_tune_8`. Armageddon's `shell_jukebox` has the
  Deception stage tunes it kept, but not that one. Its
  five streams go into `MSLASSET.MS4`, `shell_jukebox` gets rebuilt with them,
  and the ids go in the stage's descriptor.
- **Stage sounds.** Deception's `bg_nexus` (the crumble and the ambient
  loop) go into a Konquest bank since the bank registry
  can't grow.
- **Screams and the crumble.** Armageddon's copy of the stage script lost
  Deception's scream and crumble sound calls. `src/nexus.c` adds them back by
  watching two natives on the lines where Deception played them. The scream
  is each fighter's own fall scream with Deception's fade on it.
- **Loading screen.** Built on Tekunin Prison's scene (`scr_prison.sec`,
  which stands still) with a shot of the arena's flame pillars in it.
  It's added at the end of `screen_engine.ssf`. The
  scene lookup (`0x002F7FC8`) knows it through `Restored_FindScreenGroup`, and
  the load request (`0x002F7FE4`) has to select Nexus's own table while it's
  made, because the reader looks the group up in whatever table was selected
  when the request was made.

## The Pit (stage 54)

Armageddon never had the Pit, so this one comes straight out of Deception's
`MKDA.PAK` (`thepit.ssf`) and gets converted. It takes over stage table entry
54, `kart_test_derby`, another Motor Kombat leftover nothing reaches.

- **The file.** Same as Nexus, a table of contents in the exe
  (`src/pit.c`) naming its groups: the arena, its two scripts and the
  animations.
- **Models.** Deception's models are nearly Armageddon's, with two catches.
  The material kind numbers moved up one between the games (Deception's
  `0x88` is Armageddon's `0x89`, `0x8C` is `0x8D`), and the shiny pieces use
  a 5 qword vertex layout for the environment map that Armageddon's renderer
  doesn't have. Getting either wrong gave a black screen or a screen full of
  stretched triangles. The kinds get renumbered and the shine gets dropped,
  the rest of the vertex data stays as is.
- **Scripts.** Deception's script machine is close to Armageddon's (same
  basic ops) but the built in functions ("natives") are numbered
  differently. Each native the Pit uses was matched to Armageddon's by
  comparing the code behind it, and the scripts get rewritten with
  Armageddon's numbers. The chess setup at the start gets left out, it hands
  data to a native Armageddon doesn't have.
- **Collision.** Deception's walls only stop you walking (flags `0x29`).
  Deception lets pushes and knockback carry you over so you fall in, but
  Armageddon never makes anyone fall just for crossing a wall, so fighters
  just stood outside. They're solid now (`0x3F`, what Falling Cliffs uses)
  and tall enough that nobody gets launched over. Armageddon's wall slide can
  still spit a fighter out where two wall pieces meet, so `src/pit.c` also
  puts anyone who ends up past Deception's octagon back on the inside every
  frame, until the death trap starts.
- **Death trap.** Knock someone off the bridge onto the spikes. The script
  has a version for each end of the bridge. Deception's impale sound is a
  number that means something else in Armageddon, so it's added to the stage
  bank Nexus uses and played from there, and the trap ends with a fade like
  Deception. In Endurance that fade is skipped so Endurance's own one runs.
  The trap also asks for its blood by a bitmask of effect names, and
  Deception's list has one more name (`bltrin`) than Armageddon's, so its top
  bit is off the end of Armageddon's list. PCSX2 doesn't care, a real PS2 locks
  up right as they hit the spikes. The bits get moved down one to match.
- **Music.** Deception's `music_tune_pit`, added to `shell_jukebox` after
  Nexus's.
- **Loading screen.** Same as Nexus's, Tekunin Prison's scene with a shot of
  the Pit at night (the temple, the moon and the bridge) in it, found the
  same way.
