/*
 * Endurance sounds.
 *
 * Adds the Wii's 15 Endurance sounds from fightfx1 (Wii sound table
 * entries 6530-6544) plus 2 from shell_jukebox (the "rejuvenate" word and
 * the results window jingle, Wii 9680-9681) into the PS2's fightfx1, plus
 * 7 Shao Kahn lines after those.
 *
 * Problem is the PS2 sound table at 0x005C0D20 is full. It's one word per
 * sound (category, volume, local number) and the game checks against
 * 0x25B8 entries in a bunch of places, so it can't just be made bigger.
 * So the new sounds get ids right past the end (ENDURANCE_SOUND(n)) and get
 * played from here: the sound's word gets swapped into the last table
 * entry, played, then the old one goes back.
 *
 * The reaction scripts go through here too. Native 1:87 (0x0023CD10) calls
 * 0x0012BF10 at 0x0023CD1C, and that call now goes to Endurance_PlaySound.
 */

#include "game.h"
#include "endurance.h"

#define SOUND_TABLE             ((volatile unsigned int *)0x005C0D20)
#define SOUND_TABLE_ENTRIES     0x25B8
#define BORROWED_ENTRY          (SOUND_TABLE_ENTRIES - 1)
#define PlaySoundNormally       ((int (*)(int sound))0x0012BF10)

/*
 * fightfx1 is bank 9, same as the Wii. Difference is on PS2 they load
 * on demand. Sound RAM is basically all fightfx1's resident sounds already,
 * and adding 454 KB more resident starved out the on-demand stuff (announcer,
 * fighter voices would just randomly not play).
 */
#define ENDURANCE_SOUND_BANK    9           /* fightfx1 (bank table at 0x0059BC30) */

/* Wii table words for 6530-6544, converted to the PS2's bit order. Same
 * fields, just mirrored. Tested the conversion on the first 999 entries
 * both tables share and 996 come out exact. Then 9680-9681 at the end. */
static const unsigned int endurance_sound_words[ENDURANCE_SOUND_COUNT] = {
    0x1CFA0111, 0x1CFA0112, 0x1CFA0113, 0x1CFA0114, 0x1CFA0115,
    0x1CFA0116, 0x1CFA0117, 0x1CFA0118, 0x1CFA0119, 0x1CFA011A,
    0x1CFC811B, 0x1CFC811C, 0x04F6411F, 0x04F64120, 0x04F64121,
    /* 9680-9681, fightfx1 locals 290/291. Category (top 7 bits)
     * is 14 like the other jingles instead of the Wii's 5. 5 is music on
     * PS2 (entries 0x2533, 0x2556...) and the jingle was killing the stage
     * music. Results jingle volume (bits 13-19) is 75, the Wii's 89 was
     * way too loud. */
    0x1C8B2122, 0x1C896123,
    /* Shao Kahn, fightfx1 locals 292-298. How 0x0012C440 reads these:
     * top 7 bits are the category (0x005E2940 has its volume and mixer
     * group), bits 13-19 are the volume and anything over 100 just doesn't
     * play, low 10 bits are the local number.
     * Category 28 plays at full volume. I had them on 14 first but that's
     * the jingles' category and it cut off the title card sound and the
     * results jingle. 8 in bits 20-24 is what the music uses and that killed
     * the stage music. */
    0x38FC8124, 0x38FC8125, 0x38FC8126, 0x38FC8127, 0x38FC8128, 0x38FC8129, 0x38FC812A,
};

int Endurance_PlaySound(int sound)
{
    unsigned int entry = sound & 0xFFFF, saved;
    int result;

    if (sound == SOUND_NONE || entry < SOUND_TABLE_ENTRIES ||
        entry >= SOUND_TABLE_ENTRIES + ENDURANCE_SOUND_COUNT)
        return PlaySoundNormally(sound);

    saved = SOUND_TABLE[BORROWED_ENTRY];
    SOUND_TABLE[BORROWED_ENTRY] = endurance_sound_words[entry - SOUND_TABLE_ENTRIES];
    result = PlaySoundNormally((ENDURANCE_SOUND_BANK << 16) | BORROWED_ENTRY);
    SOUND_TABLE[BORROWED_ENTRY] = saved;
    return result;
}
