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
- Extra models on character select, press L2 on a fighter: Deadly
  Alliance's Raiden, Scorpion, Li Mei, Sub-Zero, Kenshi, Bo Rai Cho and
  Reptile, Monster and Ghost Liu Kang from Deception, and Human-Ghost
  Liu Kang.
- More palettes on Circle for Raiden and Smoke.
- A harder Impossible Arcade. Put the difficulty on max while holding
  L1 + R1. The CPU parries and breaks combos. Lose and it t-bags you,
  then usually does a fatality.
- Fighters blink, except the ones with glowing or covered eyes.
- LADDER and STAGES in Options > Gameplay: the PS2's arcade ladders, the
  Wii's, or random ones, and which stages they use.
- LANGUAGE in Options > Video: English, Spanish, German, French, Italian
  and Brazilian Portuguese.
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
Windows:
1. Unzip this folder somewhere. Keep MKA_Endurance.patch and the
   _internal folder next to MKA_Endurance_Repacker.exe.
2. Run MKA_Endurance_Repacker.exe.
3. Pick your MKA .iso, pick where to save the new one, click Repack.

Linux:
1. Unzip and open a terminal in the folder.
2. ./MKA_Endurance_Repacker
   (MKA_Endurance_Repacker_arm64 on ARM)
3. Pick your MKA .iso and where to save the new one.

Mac (Intel and Apple silicon):
1. Unzip and open MKA_Endurance_Repacker. It isn't signed, so the first
   time macOS blocks it. Go to System Settings > Privacy & Security and
   click Open Anyway.
2. Pick your MKA .iso and where to save the new one.

Android (8 or newer):
1. Install MKA_Endurance_Android.apk.
2. Tap Pick your ISO, pick it, then pick where to save the new one.
3. Keep the app open until it says it's done.

It takes a few minutes. Your original .iso is never changed. If the program
says a file isn't the one the mod needs, your copy is either a different
version or already modded. Grab a clean NTSC-U dump and try again.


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
character select, Circle swaps a fighter to their other palette and L2 to
their extra models. Hold Start when you pick for the alternate costume.

Online, both players need the same version of the mod.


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
- MegaMike, for the style name fixes and the stuff from his mod pack.
- Froster, for the Light Raidens, Dark Raiden's colors, the red lightning
  and Mavado's hooksword trail.
- 972oTev, for Human-Ghost Liu Kang.
- X-9, for Motaro and Sheeva's green blood and textures.
- JayohJay, for Daegon's face damage fix and Monster's announcer clip.
- TeriosKrim, for Monster's green palette.
- Gledson999 (Canal Retro Jogos) and Brazilian Warriors, for the
  Brazilian Portuguese translation, made with Swuforce's tool, and
  thanks to gdkchan.
- ermaccer again, for the Sub-Zero face fix.
- Midway for Mortal Kombat: Armageddon, Deception, Deadly Alliance and the
  Wii's Endurance mode.
