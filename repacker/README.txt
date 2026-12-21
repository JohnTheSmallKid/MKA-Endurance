MKA Endurance
=============

This mod is free. If you paid for it, or for a disc or ISO with it on
it, you got scammed. Selling it isn't allowed (license: CC BY-NC-SA 4.0,
https://creativecommons.org/licenses/by-nc-sa/4.0/).

Adds the Wii exclusive Endurance mode to Mortal Kombat: Armageddon on PS2.
Fight 14 random opponents back to back on one health bar, then Blaze.
Rejuvenate, koins, the announcer lines, the drop-ins, all of it.

Also brings back:
- Khameleon, the Wii's extra fighter, in the left Kreate-A-Fighter spot
  on the select screen. Her moves, voice, loading screen and ending too.
- Nexus Arena from Mortal Kombat: Deception, death traps and all.
- The Pit from Mortal Kombat: Deception. Knock them off the bridge onto
  the spikes.
- Monolith of Delia and Monolith of Argus, the two Konquest arenas.

And adds:
- LADDER and STAGES in Options > Gameplay: the PS2's arcade ladders, the
  Wii's, or random ones, and which stages they use.
- The Xbox button layout, in the controller settings. Each player gets
  their own.
- Widescreen that stays on after you save it.


What you need
-------------
- Your own copy of Mortal Kombat: Armageddon for PS2, NTSC-U (SLUS-21410),
  as an .iso file. It has to be unmodified. Premium Edition and PAL copies
  won't work.
- About 5 GB of free space for the new .iso.


Installing
----------
1. Unzip this folder somewhere. Keep MKA_Endurance.patch and the
   _internal folder next to MKA_Endurance_Repacker.exe.
2. Run MKA_Endurance_Repacker.exe.
3. Click Browse and pick your MKA .iso.
4. Pick where to save the new one (it fills in a name for you).
5. Click Repack and wait. It takes a few minutes.

Your original .iso is never changed. If the program says a file isn't the
one the mod needs, your copy is either a different version or already
modded. Grab a clean NTSC-U dump and try again.


Antivirus warnings
------------------
The repacker is a Python program packed with PyInstaller, and it isn't
code-signed (that costs money). Some antivirus programs guess that kind
of exe is a trojan; Windows Defender calls it "Wacatac" with "!ml" on the
end, meaning a machine-learning guess, not a known virus. The program
only reads your ISO and the patch and writes the new ISO. It doesn't use
the internet. The full source is on the GitHub page if you want to check
or run it with Python yourself.


Playing
-------
PCSX2: just boot the new .iso.

Real PS2 with OPL: copy the new .iso over like any other game.

Burning to a disc: it fits on a normal single layer DVD (DVD-5). In ImgBurn
use "Write image file to disc", pick the new .iso and burn it at a low
speed.

In game, Endurance is under Kombat on the main menu. The new stages are in
stage select (R2 on the character select screen, outside Arcade). On
character select, Circle swaps a fighter to their other palette. Hold Start
when you pick for the alternate costume, you can use both.


Known issue
-----------
On a real console the camera can go wrong in an arcade ending. It doesn't
hurt anything and it's being looked at.


Credits
-------
- ermaccer (github.com/ermaccer): the game's PAK archives and MKO scripts
  were worked out with his PAKTool and mkoasm. This wouldn't have been
  possible without them. A lot of this also follows his MKAHook and
  MKDHook/UMKD work: Nexus Arena, the character table, palette select,
  random ladders, a bunch of game
  addresses and the way the new code gets loaded. Khameleon's model is in
  the PS2 skinned format his mkmodeltool reads and writes. Credit to him
  for those.
- Allen, for his Blender script that comes with mkmodeltool.
- Midway for Mortal Kombat: Armageddon and the Wii's Endurance mode.
