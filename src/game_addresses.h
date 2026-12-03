/*
 * SLUS_214.10 (MKA NTSC-U) addresses used by the asm hooks in hooks.S.
 * The C code uses game.h instead.
 */
#ifndef GAME_ADDRESSES_H
#define GAME_ADDRESSES_H

#define GAME_MODE_PRACTICE      0x04
#define GAME_MODE_ENDURANCE     0x12

/* void SetGameMode(int mode), Wii 0x800FF320 */
#define ADDR_SET_GAME_MODE              0x00185CC0

/* ---- Main menu (MainMenu_HandleChoice, 0x00155250) --------------------- */

/* its switch jump table, 23 entries, one per menu result */
#define ADDR_MAIN_MENU_JUMP_TABLE       0x005F91E0

/* menu result the patched screen_engine.ssf sends for Kombat -> Endurance */
#define MENU_RESULT_ENDURANCE           11

/* The Practice case (menu result 9) does
 *     SetGameMode(GAME_MODE_PRACTICE);     <- at 0x00155678
 *     ...online check, menu rotation counter...
 *     Process_Start(1, CharacterSelect_Start);
 * Everything after SetGameMode is exactly what Endurance needs too. */
#define ADDR_PRACTICE_CASE_AFTER_SET_MODE   0x00155680

/* ---- Character select (CharacterSelect_Start, 0x0018B270) ---------------- */

/* After both fighters are picked it branches on game mode:
 *     mode 4        -> Practice fight setup (0x0018B910)
 *     mode 0 or 1   -> Arcade/Versus, ladder + fight (0x0018B868)
 *     anything else -> nothing, continue at 0x0018B998
 * That last branch (0x0018B860) is hooked to add Endurance. */
#define ADDR_CHARACTER_SELECT_NO_FIGHT_BRANCH   0x0018B860
#define ADDR_CHARACTER_SELECT_AFTER_FIGHT_START 0x0018B998
#endif
