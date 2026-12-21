# How Khameleon got onto the PS2

Khameleon was only ever in the Wii version of Mortal Kombat: Armageddon. The
PS2 disc has nothing of hers, no model, no scripts, no sounds. Everything she
is on the PS2 now got made from the Wii's own files and the PS2 game's own
files. The formats were all worked out from the data itself and from the two
exes (`SLUS_214.10` on the PS2, `mk7.dol` on the Wii) in IDA. The game's
archives were opened and looked through with ermaccer's tools (SSF Explorer,
PAKTool, mkoasm, mkmodeltool) and Allen's Blender script for mkmodeltool,
credit to them, none of this would've happened without those.

She's character 65, in the left Kreate-A-Fighter spot on the select screen
like on the Wii, with her own model, textures, moves, voice, special move
sounds, loading screen, ladder head, ending and narration. She shows up in
Endurance too.

This goes through it in the order it got figured out, and why each thing
was done the way it was.

## Where to start

The first thing was comparing her Wii file with a fighter both discs have.
Kitana was the pick since she's on both discs with the same model, so her
Wii and PS2 files could be compared piece by piece. Her `kitana.ssf` and the
Wii's `khameleon.ssf` turned out to have the exact same 13 groups in the
same order:

| Group | What |
| --- | --- |
| 0, 1 | the model and its textures (two looks, the second is for mirror matches) |
| 2 | weapon models and effect textures |
| 3 | her main script |
| 4, 5 | blood_fx.mko and fight_fx.mko, shared by everyone |
| 6 | her effects script |
| 7, 8 | her two styles, Eagle Claw and her weapon |
| 9-12 | animations |

So the plan was: convert each group from the Wii's format to the PS2's,
build a `khameleon.ssf` the PS2 can load, then get the exe to treat her as a
real fighter. A `.ssf` is a "SEC " container on both consoles, just
big-endian on the Wii, so the container part was easy. The model was the scary part, so that went first. If the
model couldn't be done there was no point doing the rest.

## The model

A fighter's model is a RenderWare 3.6 clump. Comparing Kitana's on both
discs, the skeleton, the material layout and the atomic were identical. The
vertex and triangle counts were the same too (7679 triangles on both). Only
the geometry itself was different, because each console stores it in its own
"native" form:

- The Wii stores it as GameCube display lists: triangle strips with three
  16-bit indices per vertex, pointing into arrays of positions (s16 / 1024),
  normals (s8 / 64) and texture coordinates (s16 / 4096). The skin chunk has
  the bone weights and the inverse bone matrices.
- The PS2 stores it as Midway's own VU1 packets, one block per mesh, sitting
  after the geometry's chunks and not inside any of them.

### First try: let RenderWare do it

RenderWare has a general (non-native) way to store geometry, plain vertex
and triangle lists, and the PS2 game's RenderWare can read it (`0x001CAD30`
handles it). So the first try was writing her geometry that way and letting
the game build its own packets. To test it without Khameleon in the game yet,
Kitana's model got rebuilt from the Wii's data and swapped into her own file.

It loaded fine and Kitana was completely invisible. Midway's skinned
pipeline ("specskin") only draws its own native packets, the general form
gets read and never drawn. So the PS2's packet format had to be worked out
and written by hand.

### Working out the PS2 packets

ermaccer's [mkmodeltool](https://github.com/ermaccer/mkmodeltool) already
reads and writes these skinned PS2 models (`.mesh` to MKD/MKA `.dff`), and
the packets mine writes follow the same layout his does: the same VIF codes,
masks and MSCAL/MSCNT per batch, and Midway's material extension (0x895303,
his `RW_MKMAT`). Credit to him for that format, and to Allen for the Blender
script that comes with it.

This is where Kitana being on both discs paid off. Her Wii arrays say
exactly which positions, normals and weights each vertex has, and her PS2
packets have to contain the same thing, just laid out for the VU1. So the
packets got dumped and
lined up against the Wii data until every value was accounted for:

- Each mesh is `{size, 1}`, `PAD128` filler to a 128-byte boundary, a DMA
  tag, then batches. A batch is at most 38 input vertices because VU1 memory
  is double buffered.
- Each batch starts with a header saying how many vertices use 1, 2 or 3
  bones, once or twice in the output strip, and how long the strip is.
- Then positions, normals and texture coordinates. The bone a vertex uses is
  hidden in the low byte of its position floats, `4 * (palette index + 1)`.
- Then the output slots and weights (4.12 fixed point). Slots alternate
  between two buffers (130 + 4k and 488 + 4k), and bit 15 on a slot means
  "don't draw a triangle here" for the first two vertices of a strip.
- Each material has its own bone palette in Midway's material extension.

My converter reads and writes these blocks. Before using it on anything
new it had to write all 61 of Kitana's blocks back byte for byte from what it
read out of them, so there was no guessing left in the format.

Then the converter turned the Wii's display lists into strips per
material, split them into batches and wrote them back out.
Kitana rebuilt from the Wii's data rendered exactly like the PS2's own. Only
after that did it get pointed at Khameleon.

### Fixing her up

- **Streaks across her body.** Her materials got merged to keep the bone
  palettes small, and some see-through pieces got merged with solid ones.
  The top bits of the material's Midway data (`0x40010000`) mark a
  see-through piece, Chameleon's has it too. Merging only by the bone byte
  fixed it.
- **Too shiny.** She looked like chrome. The Wii has no shine on her at all.
  The shine is a specular float in the material's Midway extension (25.0),
  and `--no-specular` zeroes it.

## Textures

Her textures are "pal" entries, RenderWare textures written out flat with
the name inline. The Wii's are GX C8 (8x4 tiles) with a 256-colour palette,
the PS2's are GS uploads.

The old texture code assumed textures had no name, and these do. That made it
read garbage sizes and eat all the memory on the PC. Once that got sorted,
Each PS2 texture gets made from a PS2 texture of the same size:
its header and upload packets stay, the name changes (the filler absorbs the
length difference so nothing moves) and the pixels and palette are the
Wii's, brought down to 256 colours. The Wii's art is also a bit brighter, the
same textures on both discs differ by a gamma curve that got measured on
Chameleon's and Kitana's.

Every new texture gets an id pair nothing else in the game uses. The GS
caches textures by id, so a clash would show somebody else's texture.

Her effect textures (blood, sparks, smoke and so on) aren't converted, the
PS2 already has them. On the Wii every one she shares with Chameleon is his,
so she takes Chameleon's PS2 copies. That matters for the blood: the colour
is in the BLOOD textures (everyone's blood_fx.mko is the same), and his are
green. The first build took Kitana's and gave her red blood.

## Scripts and animations

A whole Wii script (`.mko`) gets converted to a PS2 one: functions,
variables, strings, types, and the code itself (byte order, native numbers,
sound ids, bit fields). The format was worked out from the game's own loader
(`0x002170E0`) and linker (`0x00214C20`), and the converter got checked by
running it on scripts both discs have and comparing.

Then the animations. The header's the same on both, the tracks
differ by kind. The rotation keys are the interesting one: four 12-bit values
packed in 48 bits, most significant first on the Wii, three little-endian
16-bit words on the PS2.

With the model, textures, scripts and animations converted she loaded and
fought. Then testing found everything else.

## What testing found

**Her special moves did nothing.** It turns out specials aren't in the
scripts at all. They're in the exe: four handlers, one per button
(`0x001FBE30`, `0x001FC500`, `0x001FCCD0`, `0x001FD4B0`), each a switch on the
fighter's character that hands that character's input table to the matcher
(`0x00162300`). The switches only went up to 62. Their jump tables got copied
with room for her, and her tables are the Wii's (`src/specials.c`).

**Her throw froze the other fighter.** Throws pick a reaction from a table
(`0x005A72C0`). The Wii's reaction 158 is her throw. The PS2's 158 was an
unused copy of 159, so it gets hers.

**Her loading screen crashed the game.** Loading screens are groups in
`pselart.ssf`. Hers got built on Kitana's, but giving the template an
internal name shifted the header fields after it and the game read garbage.
The template's name has to stay empty.

**The HUD said EAGLE-CLAW wrong.** Every style script has a `_data`
variable, and word 5 is the style name's kind. The Wii's 27 and 28 are the
PS2's 20 and 21.

**Her weapon didn't work.** The Wii added a style, her weapon, as number 58,
so every Wii style above 58 is one more than the PS2's. Her weapon becomes
62 here, which is Ashrah's Kriss. That number is in each style's `_data` and
in the kombo branch command (native 3:37), and the branch one got missed at
first, so Hidden Colors went nowhere.

**Venom From Above dropped her wrong.** Native 3:353 hides and shows the
fighter for the teleport drop and only did it for Mileena and
Kreate-A-Fighters. Two instructions at `0x001F8318` add her.

**Her parries had no flash.** Her file's table of contents listed the two
shared scripts by their name strings instead of the game's archive keys
(`0x005AEAD8`, `0x005AEAC8`), so the game couldn't find her fight effects.

**The ladder showed Sareena.** The ladder looks up `HEAD_<name>` by name in
`ladder.ssf`. Hers wasn't there so the box kept its default picture. The
Wii's ladder head got added.

**Her ending.** Endings are a script, `kata.mko`, with a table of who gets
which ending. Her lines got added to all five languages, plus her text table
and her entry. At first every line showed one behind, because string list
entries are link numbers counting from 1. Then the voice-over didn't match
the text, because an ending's narration is a stereo stream and the PS2 didn't
have hers. The narration gets encoded from the Wii's into the PS2's stream
layout (0x8000 byte chunks, left channel then right).

Adding her names also broke every ending on a real console for a while. The
game reads a script's code a word at a time, and it sits right after the name
table, so when the names stopped being a multiple of 4 bytes all of it landed
on odd addresses. PCSX2 reads those fine. A console doesn't, and the camera
ended up inside the fighter. The tables get padded to 4 now.

**Blood footprints all over the ending.** Stepping in blood starts a
footprint process (`0x00277180`, id `0x5018`) that sticks to the fighter and
never ends, and the ending keeps the same fighter. That one's a bug in the
game itself, it happens to everybody. `src/endings.c` clears them before the
ending starts.

**Her wake-up attack launched people.** The Wii made the high wake-up attack
a launcher. Every PS2 fighter's is reaction 0x43, so hers gets that.

**Killer Kombo didn't work.** Her move list has it but the Wii's scripts
never had it, only Hidden Colors. The move list letters had to get mapped to
buttons first (Y is Square, B is Circle), using Kitana's Savage Sun against
her script. Then her Square jab got the same chain command her standing
Circle uses, pointing at that Circle hit, and the rest is Hidden Colors'
chain. The chain has to go right after the attack's animation starts like
the game's own moves have it. Put it later and the kombo pauses.

## In the exe

The rest is making the game treat 65 as a real fighter (`src/khameleon.c`,
the exe patch):

- The character table at `0x0059FE60` is full at 64 entries, so it gets
  copied into the code with room for 66 (ermaccer's MKAHook swaps in its own
  copy of this table too). The 26 places that build its
  address, the five `< 64` checks in front of it and the 18 lock checks all
  get updated. 64 stays as the game's "nobody picked yet", which is why she's
  65.
- Her file is new in `MKDA.PAK` and its table of contents lives in the code.
- Her voice and special move sounds go into a Konquest bank, because the
  game's sound bank list can't grow, and her sound ids get swapped for the
  real ones as the game asks for them (`src/music.c`).
