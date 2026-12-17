/*
 * Everything from SLUS_214.10 the Endurance code uses, the functions it calls
 * and the data it reads and writes. Found by reversing the PS2 exe, but a
 * bunch of these were already in ermaccer's MKAHook (mkarmageddon.h/.c): the
 * character and stage lists, the player slots, PlaySound, SetProcessFunction,
 * CreateTextLeft, Random, the frame counter and the match winner. Credit to him.
 *
 * Wherever a function matched up with the Wii's (mk7.dol) the Wii
 * address is next to it.
 */
#ifndef GAME_H
#define GAME_H

/* ---- Characters ----------------------------------------------------------
 * Same list as ermaccer's MKAHook (mkarmageddon.h, character.c), which is
 * where this table's layout was first written down.
 * Numbered as in the game's own character table at 0x0059FE60 (5 words per
 * character: display name, two data pointers, .mko script, loading-screen
 * .sec). Names below are from that table (display / script names). */

enum Character {
    ASHRAH, BARAKA, BORAICHO, BLAZE, CAGE, CHAMELEON, CYRAX, DAEGON, DAIROU,
    DARRIUS,
    ONAGA,                      /* 10: script dragonking.mko */
    DRAHMIN, ERMAC, FROST, FUJIN, GORO, HAVIK, HOTARU, HSUHAO,
    JADE, JAREK, JAX, KABAL, KAI, KANO, KENSHI, KINTARO, KIRA, KITANA, KOBRA,
    KUNGLAO, LIMEI, LIUKANG, MAVADO, MEAT, MILEENA, MOKAP, MOLOCH, MOTARO,
    NIGHTWOLF, NITARA, NOOB, QUANCHI, RAIDEN, RAIN, REIKO, REPTILE, SAREENA,
    SCORPION, SEKTOR, SHANGTSUNG, SHAOKAHN, SHEEVA, SHINNOK, SHUJINKO, SINDEL,
    SMOKE, SONYA, STRYKER, SUBZERO, TANYA, TAVEN,
    CREATED_FIGHTER,            /* 62: "CAP", the player-made fighter (cap.mko) */
    RANDOM_CHARACTER,           /* 63: "RANDOM" */
    CHARACTER_COUNT
};

/* Khameleon, the Wii's extra fighter (khameleon.c). She doesn't fit the
 * game's table so it gets copied to Restored_Characters with room for her.
 * 64 is left alone, character select uses it for "nobody picked yet". */
#define KHAMELEON               65
extern int Restored_Characters[];

/* ---- Stages ----------------------------------------------------------------
 * Numbered as in the game's own stage table at 0x005A09FC (0x18 bytes per
 * stage: ?, data pointer, .mko script, art folder, ?, ?). 0-20 are the normal
 * fighting arenas; the rest are menus, Konquest and Motor Kombat. */

enum Stage {
    STAGE_SUBWAY, STAGE_PRISON, STAGE_ARMORY, STAGE_BELLTOWER,
    STAGE_NIS_BACKGROUND,       /* 4: nis_bgnd.mko, cutscene backdrop */
    STAGE_GOROS_LAIR, STAGE_BATTLE_ARENA, STAGE_WASTELANDS, STAGE_REPTILES_LAIR,
    STAGE_HELL, STAGE_LUMBERMILL, STAGE_PYRAMID_TOP, STAGE_SKY_TEMPLE,
    STAGE_FALLING_CLIFF, STAGE_HELLS_FOUNDRY, STAGE_NETHERBELLY,
    STAGE_METEOR_STORM, STAGE_FIREWELL, STAGE_SOUL_CHAMBER, STAGE_EVIL_TOWER,
    STAGE_OUTWORLD_SPIRE,       /* 20: last of the normal fighting arenas */
    STAGE_LADDER, STAGE_KRYPT, STAGE_PLAYER_SELECT,
    STAGE_CAP_PYRAMID,          /* 24: cap_pyramid.mko, where Blaze is fought */
};

/* ---- Game modes ---------------------------------------------------------- */

#define GAME_MODE_ARCADE        0x00
#define GAME_MODE_PRACTICE      0x04
#define GAME_MODE_ENDURANCE     0x12    /* Wii only, PS2 never uses it */

/* ---- Players ------------------------------------------------------------- */

/* Anything the game creates at run time (processes, sprites, texts): starts
 * with a table of functions and an ID. A saved pointer is still valid only if
 * the object's ID matches the ID saved with it. */
typedef struct GameObject {
    void (**functions)(struct GameObject *self);
    int id;                 /* 0x04 */
} GameObject;

#define DestroyObject(object)   ((object)->functions[3](object))   /* 4th function */

/* How the game keeps a pointer to an object it may lose: pointer + ID. */
typedef struct SavedObject {
    GameObject *object;
    int id;
} SavedObject;

static inline GameObject *StillValid(SavedObject *saved)
{
    if (saved->object && saved->object->id == saved->id)
        return saved->object;
    return 0;
}

/* A fighter in the fight. Only the fields used here; same layout as the Wii's. */
typedef struct Fighter {
    GameObject header;
    GameObject *opponent_process;   /* 0x08: the opponent's Player.process */
    int opponent_process_id;        /* 0x0C */
    struct Fighter *opponent;       /* 0x10 */
    void *opponent_body;            /* 0x14: the opponent's Player.body */
} Fighter;

/* Non-zero while the fighter is still busy with a move (0x448). */
#define FIGHTER_BUSY(fighter)       (*(volatile int *)((char *)(fighter) + 0x448))
/* Cleared on both fighters when a round restarts (0xCAC, no idea what it is). */
#define FIGHTER_FIELD_CAC(fighter)  (*(volatile int *)((char *)(fighter) + 0xCAC))

/* One of the two player slots (0x48 bytes each, at 0x0066012C and 0x00660174).
 * Same layout as the Wii's slots at 0x8056E144 / 0x8056E18C. */
typedef struct Player {
    int unknown_00;
    int side;               /* 0x04: 0 = left/player 1, 1 = right/player 2 */
    int join_state;         /* 0x08: 0 = nobody joined (CPU), 1/2 = a player */
    float health;           /* 0x0C: refilled to max_health when a round starts */
    float max_health;       /* 0x10 */
    int costume;            /* 0x14 */
    int unknown_18;
    int round_wins;         /* 0x1C: one skull under the life bar per win */
    int match_wins;         /* 0x20 */
    int unknown_24[2];
    int character;          /* 0x2C: enum Character */
    Fighter *fighter;       /* 0x30 */
    void *body;             /* 0x34 */
    int level_info;         /* 0x38: handed to PutInStageLevel() with the level's floor */
    GameObject *process;    /* 0x3C: the process that runs this fighter */
    int unknown_40[2];
} Player;

#define PLAYER_1                ((Player *)0x0066012C)
#define PLAYER_2                ((Player *)0x00660174)

/* Stage to use for the next fight; -1 = none (the fight start then picks one).
 * Same as the Wii's 0x8056E0B0. */
#define FORCED_STAGE            (*(volatile int *)0x00660098)

/* Game flags byte. Bit 2 = "game beaten": when a single-player match is won
 * with it set, the fight loop (0x0016A2F0) plays the winner's ending
 * (0x00169630, which also clears the flag) instead of the next fight.
 * The arcade ladder sets it when its last fight (Blaze) comes up. */
#define GAME_FLAGS_1            (*(volatile unsigned char *)0x00660081)
#define GAME_BEATEN_FLAG        0x04
#define MATCH_OVER_FLAG         0x01    /* set by Fight_EndOfRound when a side has won the match */

/* Lower game flags byte. Bit 5: the round was won by the stage killing
 * someone (death trap etc.; set through 0x00182C90 by the stage-death code
 * 0x00141290). The round restart (0x00166C00) then puts both fighters back
 * at the stage's start positions. */
#define GAME_FLAGS_0            (*(volatile unsigned char *)0x00660080)
#define STAGE_KILL_FLAG           0x20

/* Round number for the "ROUND n / FIGHT" banner. Only ROUND_1..ROUND_5
 * exist (table at 0x005A199C) so it has to stay 5 or under. */
#define ROUND_NUMBER            (*(volatile int *)0x006602CC)

/* ---- Waiting ------------------------------------------------------------- */

/* The process that is running right now, and how long it wants to sleep.
 * The game's own "wait" is: set the time, then call the process's 6th
 * function, which returns after that many frames. */
#define CURRENT_PROCESS         (*(GameObject **)0x0064DF54)
#define PROCESS_SLEEP_TIME      (*(volatile float *)0x0064DF58)

static inline void WaitFrames(float frames)
{
    GameObject *process = CURRENT_PROCESS;
    PROCESS_SLEEP_TIME = frames;
    process->functions[5](process);
}

/* ---- Fight HUD ----------------------------------------------------------- */

/* The fighters' names under the life bars (created by 0x00198600), each saved
 * as an object pointer + its ID. */
#define PLAYER_1_NAME_LABEL     ((SavedObject *)0x0064E408)
#define PLAYER_2_NAME_LABEL     ((SavedObject *)0x0064E400)
#define HUD_SIDE_MARGIN         (*(volatile int *)0x0064C440)
#define SCREEN_WIDTH            (*(volatile int *)0x0064DEF8)

/* Each character's display name: 5 words per character, the name first.
 * Read from the moved table so Khameleon has one too. */
#define CHARACTER_NAMES         ((const char **)Restored_Characters)
#define CHARACTER_NAMES_STRIDE  5
/* A Kreate-A-Fighter's own name, for a side. */
#define GetKreatedFighterName   ((const char *(*)(int side))0x004EEE20)

/* Create a HUD text, anchored left (player 1) or right (player 2). */
#define CreateTextLeft          ((GameObject *(*)(int id, int font, const char *text, int x, int y, int layer))0x0016F990)
#define CreateTextRight         ((GameObject *(*)(int id, int font, const char *text, int x, int y, int layer))0x0016F800)
#define NAME_LABEL_ID           0x2016
#define NAME_LABEL_FONT         5
#define NAME_LABEL_Y            396
#define NAME_LABEL_LAYER        22

/* Removes one side's HUD pieces when someone dies. Wii 0x801906A8. */
#define Hud_RemoveSide          ((void (*)(int side))0x001879B0)

/* ---- Fighters and processes ---------------------------------------------- */

/* Kill every process with this ID. Wii 0x802286B4. */
#define KillProcesses           ((void (*)(int id))0x0012EDC0)

/* Change the function a process runs. Wii 0x80228784. */
#define SetProcessFunction      ((void (*)(GameObject *process, void (*function)(void)))0x0012ECF0)

/* Remove a fighter's extra objects (effects, projectiles). Wii 0x80106F58. */
#define DeleteFighterObjects    ((void (*)(Fighter *fighter))0x002261A0)

/* Let a busy fighter run one more frame. Wii 0x800A8814. */
#define StepBusyFighter         ((void (*)(Fighter *fighter))0x00200600)

/* Free one side's fighter, and create a side's fighter from its Player slot.
 * Character select uses this pair to swap the preview model (0x00188310).
 * Wii 0x8023A72C / 0x8023927C. */
#define FreeSideFighter         ((void (*)(int side))0x00134650)
#define CreateSideFighter       ((void (*)(int side, Player *player))0x00135590)

/* Hide / show a fighter's model: sets / clears the body's hidden flag
 * (body byte +0xE, bit 0x04 - BODY_HIDDEN) on it and its extra parts.
 * Wii 0x8023C0A8 (the Wii creates new Endurance opponents hidden) /
 * 0x8023C3D8. */
#define HideFighter             ((void (*)(Fighter *fighter, int with_extras))0x00132D70)
#define ShowFighter             ((void (*)(Fighter *fighter))0x00132A50)
#define BODY_IS_HIDDEN(body)    (BODY_FLAGS(body, 2) & 0x04)

/* A new fighter's first process function in a fight (the fight start sets it
 * for both, 0x00136360; Wii 0x8023B1F4): waits for the other fighter, links
 * the two, sets up the fighter (speed scale +0x3D4, ...), starts its script
 * process (0x6004, the character's own startup like hair and cloth), then hands
 * over to player control or the AI.
 * (0x00133E70 is the character select screen's version: it never finishes.) */
#define FIGHTER_STARTUP         ((void (*)(void))0x00133BA0)

/* The function a process runs now (SetProcessFunction writes it). */
#define PROCESS_FUNCTION(process)  (*(void (**)(void))((char *)(process) + 0xE0))

/* Side clean up the round restart does for both sides (haven't figured out
 * exactly what it does). Wii 0x80102688 / 0x80140024. */
#define ResetSide               ((void (*)(int side))0x00182D10)
#define ResetRoundEffects       ((void (*)(void))0x00277940)
/* Fade the screen out over `frames` frames (0x00184140 with mode 0, a
 * FADE_BOX sprite); with `sound` set the master volume fades down with it
 * (0x00183D50), and comes back only with a fade in (0x00183C40). */
#define SetFadeState            ((void (*)(int frames, int sound))0x00184500)
#define FADE_SCREEN_ONLY        0
/* The stage's music, as each round start plays it (Fight_RoundStart's call):
 * looks up the stage's track (stage 0x00660094, its table 0x0066008C +0x48
 * or +0x4C), stops the one playing (handle gp-0x61E4) and starts it. */
#define StartStageMusic         ((void (*)(void))0x00129DF0)
#define STAGE_MUSIC_HANDLE      (*(volatile int *)0x0064DF0C)   /* gp-0x61E4 */
#define SoundStillPlaying       ((int (*)(int handle))0x00315A70)
#define StageMusicPlaying()     (STAGE_MUSIC_HANDLE && SoundStillPlaying(STAGE_MUSIC_HANDLE))
/* master volume (0x0012A110 / 0x0012A120) and the level a fade in puts it
 * back to (gp-0x7888) */
#define GetMasterVolume         ((float (*)(void))0x0012A110)
#define SetMasterVolume         ((void (*)(float volume))0x0012A120)
#define MASTER_VOLUME_LEVEL     (*(volatile float *)0x0064C868)

/* Load everything a group of files needs, then wait for it. The fight start
 * does this with group 2 after creating the fighters. */
#define LoadFileGroup           ((void (*)(int group))0x0012A4F0)
#define WaitForFileLoads        ((void (*)(void))0x0012ABD0)
#define FIGHT_FILE_GROUP        2

/* A fighter's body (Player.body) holds its position and facing direction.
 * SetFighterPosition places it and tells the camera (Wii 0x8023BFE0). */
typedef struct Vector3 { float x, y, z; } Vector3;
#define BODY_POSITION(body)     ((Vector3 *)((char *)(body) + 0xC0))
#define BODY_FACING(body)       ((Vector3 *)((char *)(body) + 0xF0))
#define SetFighterPosition      ((void (*)(void *body, Vector3 *position, Vector3 *facing))0x00132EC0)

/* The camera remembers where each side's fighter is (Wii 0x8016E880).
 * camera_side is the fighter's own number at Fighter+0x2F4. */
#define SetCameraTarget         ((void (*)(int camera_side, Vector3 *position))0x0019E190)
#define FIGHTER_CAMERA_SIDE(fighter)  (*(volatile int *)((char *)(fighter) + 0x2F4))

/* ---- Stage levels -------------------------------------------------------- */

/* Stages with several levels: height of the current level's floor. When the
 * level changes (0x00149450) the game copies it into every fighter's body
 * and re-attaches the fighter's level object. A fighter created after that
 * needs the same or it ends up on the wrong level (invisible, can't be hit). */
#define STAGE_FLOOR_HEIGHT      (*(volatile float *)0x006600B4)
#define BODY_FLOOR(body)        (*(float *)((char *)(body) + 0x7C))
#define FIGHTER_LEVEL_OBJECT(fighter)  ((SavedObject *)((char *)(fighter) + 0x9CC))
void Game_PutInStageLevel(GameObject *level_object, int level_info, float floor);     /* 0x0021D910, see game_calls.S */
#define PutInStageLevel         Game_PutInStageLevel

/* ---- Fighter script functions -------------------------------------------- */
/*
 * These act on the fighter whose process is running right now (the game
 * sets these pointers before running a fighter's process). The Wii has the
 * same functions; Wii addresses are noted.
 */
#define SELF_FIGHTER            (*(Fighter **)0x0064DFC0)
#define SELF_BODY               (*(void **)0x0064DFBC)
#define OPPONENT_BODY           (*(void **)0x0064DFB8)
#define SELF_BRAIN              (*(GameObject **)0x0064DFB0)   /* drives the fighter's decisions */
#define SELF_ANIMATOR           (*(char **)0x0064DF80)

#define BODY_FLAGS(body, byte)  (*((unsigned char *)(body) + 0x0C + (byte)))
#define ANIMATOR_FLIPPED(anim)  (*(int *)((anim) + 0x38) & 8)

/* Shared animations of the current fighter; entry 32 is the one the Wii
 * drops new Endurance opponents in with (it reads it at 0x8059A380). */
#define ANIMATIONS              ((void **)0x0065BA80)
#define ANIMATION_BOSS_STOMP    8       /* bosses' landing */
#define ANIMATION_DROP_IN       32      /* SS_Taven_groundpound_1 */
#define ANIMATION_GIVE_SPACE    229     /* ROUND_GIVESPACE_1 (EndOfRound_1): hop back */

#define SetFighterState         ((void (*)(int state))0x001E9FF0)          /* Wii 0x80180AC4 */
#define ResetAnimation          ((void (*)(void))0x001E9A10)               /* Wii 0x80180F3C */
#define IsOpponentBehind        ((int (*)(void))0x001E5490)                /* Wii 0x801868E0 */
void Game_PlayAnimation(void *anim, int flags, float speed, float frames);          /* 0x001EB9C0, Wii 0x8017EE08 */
#define PlayAnimation           Game_PlayAnimation
#define FaceOpponent            ((void (*)(void))0x001E9150)               /* Wii 0x80181734 */
#define SetAnimationSpeed       ((void (*)(float speed))0x001E9FD0)        /* Wii 0x80180AE4 */
#define SetAirMotion            ((void (*)(float rise, float gravity))0x001E84D0)  /* Wii 0x801822A8 */
#define WaitAnimationFrames     ((void (*)(float frames))0x001EB2A0)      /* Wii 0x8017F798 */
#define AnimateFrames           ((void (*)(float frames))0x001EAF50)      /* Wii 0x8017FB1C */
#define StopMoving              ((void (*)(void))0x001E9DE0)               /* Wii 0x80180B74 */
#define TakeStance              ((void (*)(float blend))0x001F1040)        /* Wii 0x80179A8C */
#define TakeStanceOtherSide     ((void (*)(float blend))0x001F0F70)        /* Wii 0x80179BF4 */
/* Wait while in the air, then stop the air motion and mark the body as on
 * the ground again (body byte +0xD bit 0x04). Wii 0x8017BC44. */
#define WaitUntilLanded         ((void (*)(void))0x001EF040)
/* Play an animation blending into it over `blend`. Wii 0x8017EDBC. */
void Game_PlayAnimationBlended(void *anim, int flags, float blend);                 /* 0x001EBA10 */
#define PlayAnimationBlended    Game_PlayAnimationBlended
/* Wait until the animation is `frames` frames from its end. Wii 0x80180808. */
#define WaitUntilFramesBeforeEnd ((void (*)(float frames))0x001EA250)
/* How much room there is behind the fighter (a ray cast backwards, up to
 * 100; -1 without a body). Wii 0x8010B434. */
#define SpaceBehind             ((float (*)(void))0x0025DEF0)
/* A random voice grunt of a kind (0..2). Wii 0x800F8208. */
#define PlayGrunt               ((void (*)(int kind))0x0012CF20)
/* Play one of the game's numbered sound groups. Wii 0x800F8080. */
#define PlaySoundGroup          ((void (*)(int group))0x0012CFA0)
/* Remember a move the fighter did (for the AI), for `frames`. Wii 0x80175388. */
#define RememberMove            ((void (*)(int state, int frames))0x001F60D0)
/* Bosses' landing helpers: Wii 0x80180CAC, 0x80181850 (both run on the
 * current fighter), and the effect process Wii 0x80237F3C / 0x80238040. */
#define BossLandingPrepare      ((void (*)(void))0x001E9C70)
#define BossLandingPush         ((void (*)(float amount))0x001E8D30)
#define StartFighterEffect      ((void (*)(void *effect, void (*function)(void)))0x00137080)
#define BOSS_LANDING_EFFECT     ((void (*)(void))0x00136FD0)
#define FIGHTER_CHARACTER(fighter)  (*(int *)((char *)(fighter) + 0x2F0))
#define FIGHTER_MOVE_SET(fighter)   (*(char **)((char *)(fighter) + 0x44C))
#define ANIMATOR_FLAGS(anim)    (*(int *)((anim) + 0x38))
#define ANIMATOR_SPEED(anim)    (*(float *)((anim) + 0x4C))
#define ANIMATOR_FIELD_78(anim) (*(float *)((anim) + 0x78))
#define ANIMATOR_FIELD_7C(anim) (*(float *)((anim) + 0x7C))
/* The frame the animator last ran in, and the game's frame counter. */
#define ANIMATOR_LAST_RUN(anim) (*(volatile int *)((anim) + 0x2C))
#define FRAME_COUNTER           (*(volatile int *)0x0064DEB4)
#define BODY_GRAVITY(body)      (*(float *)((char *)(body) + 0x34))
#define BODY_AIR_SPEED(body, i) (*(float *)((char *)(body) + 0xD0 + 4 * (i)))
#define FIGHTER_AIR_PROCESS(fighter)  ((SavedObject *)((char *)(fighter) + 0xE0))
/* A fighter's state (0 = free, in stance; the swap waits for that). */
#define FIGHTER_STATE(fighter)  (*(volatile int *)((char *)(fighter) + 0x388))
#define FIGHTER_PREVIOUS_STATE(fighter) (*(volatile int *)((char *)(fighter) + 0x38C))
#define FIGHTER_STATE_TIME(fighter)     (*(volatile int *)((char *)(fighter) + 0x384))

/* Back to normal fighting: player control or the AI (Wii 0x801791E0). */
#define FIGHTER_BACK_TO_FIGHTING ((void (*)(void))0x001F1B10)
/* A process function that does nothing (sleeps 1000 frames). Wii uses its
 * twins (0x8021392C, 0x802281C0) to pause a brain or hold the camera. */
#define DO_NOTHING              ((void (*)(void))0x0012F350)

/* Restart a process at a new function (Wii 0x8023BEFC). */
#define StartProcess            ((void (*)(GameObject *process, void (*function)(void)))0x00133020)

/* ---- Death: hit reactions, exploding body --------------------------------- */

/* The current fighter hits its opponent with reaction `reaction` of the
 * reaction table (0x005A72C0, 24 bytes each), `amount` = damage scale.
 * Wii 0x800DBA10 (native script function 1515). */
void Game_HitOpponentWithReaction(int reaction, int flags, float amount);          /* 0x00206CF0 */
#define HitOpponentWithReaction Game_HitOpponentWithReaction
#define REACTION_TABLE          ((int *)0x005A72C0)
/* Reaction 196: knocked back over by a blast ("r_chin3_reverse"), the one
 * the Wii added for Endurance's death explosion. On PS2 it was just an unused
 * stub so it's filled in now. */
#define REACTION_BLAST_BACK     196
/* Reaction 197: Rejuvenate on its own ("r_standalone_rejuvenate", also Wii-added). */
#define REACTION_REJUVENATE     197

/* Wii 0x8023DCB8: make the 15 body-part pieces a body can break into. */
#define PrepareBodyParts        ((void (*)(Player *player))0x00131120)
/* Wii 0x800B3EE8: the set of loose body parts to break a player into. */
#define GetBodyPartSet          ((void *(*)(Player *player, int which, int kind))0x0026B300)
/* Wii 0x800B3B40: throw one body part off, starting at `position`. */
void *Game_ThrowBodyPart(void *body, int bone, Vector3 *position, void *set,
                         int a4, int a5, int lifetime, int a7,
                         float spin, float a9, float a10);                     /* 0x0026B630 */
#define ThrowBodyPart           Game_ThrowBodyPart
#define SetPartVelocity         ((void (*)(void *part, Vector3 *velocity))0x00137FB0)   /* Wii 0x80223724 */
#define SetPartForce            ((void (*)(void *part, Vector3 *force))0x001380E0)      /* Wii 0x8022360C */
#define DetachBodyPart          ((void *(*)(void *body, int bone, int on))0x0026AF80)   /* Wii 0x800B42B0 */
/* Hide one bone's piece of the body (it has been thrown off). Wii 0x8021DE78. */
#define HideBodyBone            ((void (*)(void *body, int bone, int keep))0x0013E370)
/* Blood: gushing from a bone (table "gusher0"), and dripping from a thrown
 * part. Wii 0x80141328 / 0x800B5828. */
#define StartBloodGusher        ((void *(*)(void *table, Fighter *fighter, void *body, int bone, \
                                             Vector3 *offset, Vector3 *direction))0x002766A0)
#define GUSHER_TABLE            ((void *)0x005BD560)
#define StartPartBlood          ((void (*)(int flags, int bone, Fighter *fighter, void *part))0x00269600)
/* Is blood turned off (gore below 2)? Wii 0x80141678. */
#define IsGoreOff               ((int (*)(void))0x002764F0)
/* The body's world matrix, a bone's matrix, and a point turned by a matrix
 * (Wii 0x8021C780, 0x802216CC, 0x8021ADCC); zero a vector (Wii 0x8021B588). */
#define BodyMatrix              ((void *(*)(void *body))0x0013FE90)
#define BoneMatrix              ((void *(*)(void *body, int bone))0x0013A380)
#define TurnByMatrix            ((void (*)(Vector3 *out, Vector3 *in, void *matrix))0x00156C70)
#define ClearVector             ((void (*)(Vector3 *vector))0x001565A0)
/* World position of a point given relative to a bone. Wii 0x802214F8. */
#define BonePosition            ((void (*)(void *body, int bone, Vector3 *offset, Vector3 *out))0x0013A4D0)
/* Particle effects by name (Wii 0x800C1278 / 0x800C16E0 / 0x800C0E20 / 0x800BDFB8). */
#define FindEffect              ((int (*)(const char *name, int bank))0x002F9380)
#define CreateEffect            ((void *(*)(int effect))0x002F8F10)
void Game_PlaceEffect(void *effect, int how, float x, float y, float z);           /* 0x002F96B0 */
#define PlaceEffect             Game_PlaceEffect
#define StartEffect             ((void (*)(void *effect))0x002FC2B0)
/* A fighter's held weapons / extra objects dropped and hidden (Wii
 * 0x80104AA0, 0x8023C20C), and hiding an object (Wii 0x8021C800). */
#define DropFighterItems        ((void (*)(Fighter *fighter, int how, void *items))0x002276A0)
#define HideFighterExtras       ((void (*)(Fighter *fighter))0x00132BE0)
#define HideObject              ((void (*)(GameObject *object))0x0013FDD0)
#define FIGHTER_ITEMS(fighter)  (*(void **)((char *)(fighter) + 0x450))
#define FIGHTER_BRAIN(fighter)  ((SavedObject *)((char *)(fighter) + 0x78))

/* The running process jumps to another function for good (game_calls.S). */
void Game_ContinueAs(void (*function)(void), void *method);
static inline void ContinueAs(void (*function)(void))
{
    Game_ContinueAs(function, (void *)CURRENT_PROCESS->functions[8]);
}

/* ---- Camera, sound, HUD ---------------------------------------------------- */

/* What the fight camera does each frame (Wii 0x8014FE18). */
#define SetCameraMode           ((void (*)(int camera, void (*function)(void), int now))0x00180D50)
#define CAMERA_FOLLOW_FIGHT     ((void (*)(void))0x001808D0)
void Game_ShakeCamera(int strength, float amount);                                 /* 0x0017E9D0, Wii 0x80151E9C */
#define ShakeCamera             Game_ShakeCamera
/* The game's sound call is 0x0012BF10 (Wii 0x800F8FEC). Everything goes
 * through Endurance_PlaySound instead so the Wii's Endurance sounds work too (see
 * endurance_sounds.c). PlaySound(SOUND_NONE) plays nothing. */
int Endurance_PlaySound(int sound);
#define PlaySound               Endurance_PlaySound
#define SOUND_NONE              (-1)
/* A Wii Endurance sound by its Wii id (bank << 16 | entry 6530-6544).
 * On PS2 they get ids right past the end of the table's 0x25B8 entries. */
#define WII_FIRST_ENDURANCE_SOUND   6530
#define ENDURANCE_SOUND_COUNT       24      /* 15 in fightfx1, 2 from shell_jukebox, 7 Shao Kahn lines */
#define ENDURANCE_SOUND(wii_id)     (((wii_id) & 0xFFFF0000) | (0x25B8 + ((wii_id) & 0xFFFF) - WII_FIRST_ENDURANCE_SOUND))
/* 2 from the Wii's shell_jukebox (bank 5). PS2 doesn't load that in fights
 * so they're in fightfx1 too (locals 290, 291). */
#define SOUND_REJUVENATE_WORD       ((9 << 16) | (0x25B8 + 15))     /* Wii 0x525D0, entry 9680 (0x8025293C) */
#define SOUND_RESULTS_WINDOW        ((9 << 16) | (0x25B8 + 16))     /* Wii 0x525D1, entry 9681 (0x80197628) */
/* Shao Kahn. 0-1 are "prepare to die" and "you will die, mortal", 2-6 are
 * the taunts (never win, the laughs, "you suck"). fightfx1 locals 292-298. */
#define SOUND_KAHN(n)               ((9 << 16) | (0x25B8 + 17 + (n)))
#define KAHN_START_LINES            2
#define KAHN_FIRST_TAUNT            2
#define KAHN_TAUNTS                 5
#define SOUND_GROUND_POUND      ENDURANCE_SOUND(0x91989)
/* Put a side's HUD back (Wii 0x80190FC0); undoes Hud_RemoveSide. */
#define Hud_RestoreSide         ((void (*)(int hud_info, int side))0x00186D80)
#define FIGHTER_HUD_INFO(fighter)  (*(int *)((char *)(fighter) + 0x440))

/* Bits of the first game flags byte. */
#define ROUND_OVER_FLAG         0x80    /* set at end of round, cleared when the next starts */

/* Body clean-up the Wii's Endurance round restart does on the player
 * (0x8021F8D8 / 0x80220CE4 / 0x802217D8); the game uses them when it moves
 * a fighter. */
#define UpdateBody              ((void (*)(void *body))0x0013C3C0)
#define UpdateBodyPose          ((void (*)(void *body))0x0013AF00)
#define UpdateBodyCollision     ((void (*)(void *body))0x00139BD0)
#define ResetFightCamera        ((void (*)(void))0x00506160)               /* Wii 0x801ED268 */
#define FinishRoundSetup        ((void (*)(void))0x0019E0A0)               /* Wii 0x8016E918 */
#define FindProcess             ((GameObject *(*)(int id))0x0012ED10)
#define FIGHTER_FLAGS_1C(fighter)  (*((unsigned char *)(fighter) + 0x1C))

/* ---- Fight banner -------------------------------------------------------- */

/* Create a 2D sprite from the fight HUD art (used for ROUND / FIGHT). */
#define CreateSprite            ((GameObject *(*)(int group, int id, const char *name, int flags, int layer))0x00172D80)
#define FIGHT_SPRITE_NAME       ((const char *)0x005F9528)     /* "FIGHT29" */
/* Sprite and text fields (the same on the Wii). */
#define SPRITE_X(sprite)        (*(int *)((char *)(sprite) + 0x14))
#define SPRITE_Y(sprite)        (*(int *)((char *)(sprite) + 0x18))
#define SPRITE_SCALE_X(sprite)  (*(float *)((char *)(sprite) + 0x28))
#define SPRITE_SCALE_Y(sprite)  (*(float *)((char *)(sprite) + 0x2C))
#define SPRITE_FLAGS(sprite)    (*(unsigned char *)((char *)(sprite) + 0x0C))
#define SPRITE_SCALE_FROM_CENTRE 0x10       /* Wii flag 0x08000000 */
#define SPRITE_IMAGE(sprite)    (*(char **)((char *)(sprite) + 0x34))
#define IMAGE_WIDTH(image)      (*(int *)((image) + 0x54))
#define IMAGE_HEIGHT(image)     (*(int *)((image) + 0x58))
#define IMAGE_FINAL_SCALE_X(image) (*(float *)((image) + 0x64))
#define IMAGE_FINAL_SCALE_Y(image) (*(float *)((image) + 0x68))
#define TEXT_ALPHA(text)        (*(int *)((char *)(text) + 0xB8))   /* 0..255 (Wii byte +0xB7) */
/* All four corners' alpha of a sprite (Wii 0x801016CC). */
#define SetSpriteAlpha          ((void (*)(GameObject *sprite, int alpha))0x00183B10)
/* A text's size (Wii 0x8018F4F4); game_calls.S. */
void Game_SetTextScale(GameObject *text, float x, float y);              /* 0x0016F260 */
#define SetTextScale            Game_SetTextScale
/* The game's text in the current language: entry n of its string table. */
#define GetLanguageColumn       ((int (*)(void))0x00182E70)
/* Start a process running `function` (Wii 0x80226788). */
#define CreateProcess           ((GameObject *(*)(int id, int priority, void (*function)(void), int data_size, void *data))0x0012DDA0)
/* A text's y position (the HUD slides its labels by changing it). */
#define TEXT_Y(text)            (*(int *)((char *)(text) + 0x2C))
#define BANNER_SPRITE_GROUP     0x1000B
#define BANNER_SPRITE_ID        0x201D
#define BANNER_SPRITE_LAYER     39
#define SCREEN_HEIGHT           (*(volatile int *)0x0064DEF4)

/* Have the announcer say something after a delay in frames. 0x80000 is
 * "FIGHT!", the PS2's own clip. Wii 0x800F99D4. */
#define PlayAnnouncerAfter      ((void (*)(int clip, int delay_frames))0x0012B890)
#define ANNOUNCER_FIGHT         0x80000
#define ANNOUNCER_PRAISE        0x80001     /* 5 clips: outstanding, excellent, well done, impressive, superb */
#define ANNOUNCER_PRAISE_COUNT  5
#define PRAISE_DELAY            75          /* frames after the chime */

/* ---- Fight functions the Endurance code wraps ------------------------------ */

#define Hud_ShowFightBanner             ((void (*)(void))0x001641D0)
#define Fight_RestartRound              ((void (*)(int stage_kill))0x00166C00)

#define Fight_RoundStart                ((void (*)(void))0x00168090)
#define Fight_ShowWinnerAndFatality     ((void (*)(void))0x00165910)

/* ---- Round timer ----------------------------------------------------------- */

/* Once a frame during a round (0x00168670): decides whether the round has a
 * winner (0x00164750), else counts the timer down a second every 60 frames
 * and redraws it. Returns 0 when the round is over. Wii 0x80193968. */
#define Fight_TimerTick         ((int (*)(void))0x00168670)
#define Fight_DecideRoundWinner ((int (*)(void))0x00164750)
#define ROUND_TIMER             (*(volatile int *)0x006602E0)   /* seconds shown */
#define ROUND_TIMER_FRAMES      (*(volatile int *)0x0064E108)   /* frames into the second */
#define ROUND_TIMER_SHOWN       (*(volatile int *)0x0064E104)   /* value on screen, -1 = redraw */
#define ROUND_TIMER_OFF         (*(volatile int *)0x0064C3C8)   /* 1 = no timer (no time over) */
#define ROUND_TIMER_LABEL       ((SavedObject *)0x0064E110)
#define ROUND_WINNER            (*(volatile int *)0x0064E100)   /* 0, 1, 2 (3 = draw) */
#define MATCH_WINNER            (*(volatile int *)0x0064E124)   /* set when a side wins the match */
#define GAME_FLAGS_4            (*(volatile unsigned char *)0x00660084)
#define TIMER_LABEL_TEXT        ((char *)0x0065EF98)
#define TIMER_LABEL_ID          0x2013
#define TIMER_LABEL_FONT        4
#define TIMER_LABEL_Y           392
#define TIMER_LABEL_LAYER       19
/* Centred HUD text, and the C library's sprintf. */
#define CreateTextCentred       ((GameObject *(*)(int id, int font, const char *text, int x, int y, int layer))0x0016F670)
#define FormatText              ((int (*)(char *buffer, const char *format, ...))0x001DE4B0)

/* ---- Game functions ------------------------------------------------------ */

/* int GetGameMode(void) */
#define GetGameMode             ((int (*)(void))0x00185CB0)

/* Random number from 0 to limit-1. Wii 0x800FF334. */
#define Random                  ((unsigned short (*)(int limit))0x00185C30)

/* 1 if a character is still locked. Wii 0x800CF778 (called with 0, 0 there too). */
#define IsCharacterLocked       ((int (*)(int character, int flag, int mode))0x001892D0)

/* 1 if a stage is still locked. Wii 0x80135F50. */
#define IsStageLocked           ((int (*)(int stage))0x00141770)

/* After changing a character: picks alternate costumes if both players now
 * use the same character. Wii 0x800CEBD4. Goes through palettes.c so the
 * palette you picked on character select stays. */
void Restored_FixMatchingCostumes(void *player);
#define FixMatchingCostumes(player) Restored_FixMatchingCostumes(player)

/* Sets up a player side's character and costume. Wii 0x8023BD4C. */
#define SetupSideCharacter      ((void (*)(int side, int character, int costume))0x001331B0)

/* Switches the game to a new main process running `function`: destroys the
 * current one, creates the new one and jumps back to the main loop
 * (longjmp), so it never returns. `code` goes back to the main loop, use
 * the same codes the game uses for each process. */
#define Process_Start           ((void (*)(int code, void (*function)(void)))0x001225D0)

/* The process that loads and runs a fight. Wii 0x80191788. */
#define FIGHT_START_PROCESS     ((void (*)(void))0x0016A4C0)
#define FIGHT_PROCESS_CODE      2

/* The main menu (MainMenu_HandleChoice). The continue screen returns to it
 * with Process_Start(0, ...). */
#define MAIN_MENU_PROCESS       ((void (*)(void))0x00155250)
#define MAIN_MENU_PROCESS_CODE  0

#endif
