#ifndef GAME_H
#define GAME_H

#include "shared.h"
#include "game_addresses.h"

#define BLAZE                   3
#define ONAGA                   10
#define ERMAC                   12
#define FUJIN                   14
#define GORO                    15
#define KINTARO                 26
#define MOLOCH                  37
#define MOTARO                  38
#define SHAO_KAHN               51
#define SHEEVA                  52
#define CREATED_FIGHTER         62

#define KHAMELEON               65
extern int Restored_Characters[];

enum Stage {
    STAGE_SUBWAY, STAGE_PRISON, STAGE_ARMORY, STAGE_BELLTOWER,
    STAGE_NIS_BACKGROUND,
    STAGE_GOROS_LAIR, STAGE_BATTLE_ARENA, STAGE_WASTELANDS, STAGE_REPTILES_LAIR,
    STAGE_HELL, STAGE_LUMBERMILL, STAGE_PYRAMID_TOP, STAGE_SKY_TEMPLE,
    STAGE_FALLING_CLIFF, STAGE_HELLS_FOUNDRY, STAGE_NETHERBELLY,
    STAGE_METEOR_STORM, STAGE_FIREWELL, STAGE_SOUL_CHAMBER, STAGE_EVIL_TOWER,
    STAGE_OUTWORLD_SPIRE,
    STAGE_LADDER, STAGE_KRYPT, STAGE_PLAYER_SELECT,
    STAGE_CAP_PYRAMID,
};

#define GAME_MODE_ARCADE        0x00

typedef struct GameObject {
    void (**functions)(struct GameObject *self);
    int id;
} GameObject;

#define DestroyObject(object)   ((object)->functions[3](object))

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

typedef struct Fighter {
    GameObject header;
    GameObject *opponent_process;
    int opponent_process_id;
    struct Fighter *opponent;
    void *opponent_body;
} Fighter;

#define FIGHTER_BUSY(fighter)       (*(volatile int *)((char *)(fighter) + 0x448))
#define FIGHTER_FIELD_CAC(fighter)  (*(volatile int *)((char *)(fighter) + 0xCAC))

typedef struct Player {
    int unknown_00;
    int side;
    int join_state;
    float health;
    float max_health;
    int costume;
    int unknown_18;
    int round_wins;
    int match_wins;
    int unknown_24[2];
    int character;
    Fighter *fighter;
    void *body;
    int level_info;
    GameObject *process;
    int unknown_40[2];
} Player;

#define PLAYER_1                ((Player *)0x0066012C)
#define PLAYER_2                ((Player *)0x00660174)

#define FORCED_STAGE            (*(volatile int *)0x00660098)

#define GAME_FLAGS_1            (*(volatile unsigned char *)0x00660081)
#define GAME_BEATEN_FLAG        0x04
#define MATCH_OVER_FLAG         0x01

#define GAME_FLAGS_0            (*(volatile unsigned char *)0x00660080)
#define STAGE_KILL_FLAG           0x20

#define ROUND_NUMBER            (*(volatile int *)0x006602CC)

#define CURRENT_PROCESS         (*(GameObject **)0x0064DF54)
#define PROCESS_SLEEP_TIME      (*(volatile float *)0x0064DF58)

static inline void WaitFrames(float frames)
{
    GameObject *process = CURRENT_PROCESS;
    PROCESS_SLEEP_TIME = frames;
    process->functions[5](process);
}

#define PLAYER_1_NAME_LABEL     ((SavedObject *)0x0064E408)
#define PLAYER_2_NAME_LABEL     ((SavedObject *)0x0064E400)
#define HUD_SIDE_MARGIN         (*(volatile int *)0x0064C440)
#define SCREEN_WIDTH            (*(volatile int *)0x0064DEF8)

#define CHARACTER_NAMES         ((const char **)Restored_Characters)
#define CHARACTER_NAMES_STRIDE  5
#define GetKreatedFighterName   ((const char *(*)(int side))0x004EEE20)

#define CreateTextLeft          ((GameObject *(*)(int id, int font, const char *text, int x, int y, int layer))0x0016F990)
#define CreateTextRight         ((GameObject *(*)(int id, int font, const char *text, int x, int y, int layer))0x0016F800)
#define NAME_LABEL_ID           0x2016
#define NAME_LABEL_FONT         5
#define NAME_LABEL_Y            396
#define NAME_LABEL_LAYER        22

#define Hud_RemoveSide          ((void (*)(int side))0x001879B0)

#define SetProcessFunction      ((void (*)(GameObject *process, void (*function)(void)))0x0012ECF0)

#define DeleteFighterObjects    ((void (*)(Fighter *fighter))0x002261A0)

#define StepBusyFighter         ((void (*)(Fighter *fighter))0x00200600)

#define FreeSideFighter         ((void (*)(int side))0x00134650)
#define CreateSideFighter       ((void (*)(int side, Player *player))0x00135590)

#define HideFighter             ((void (*)(Fighter *fighter, int with_extras))0x00132D70)
#define ShowFighter             ((void (*)(Fighter *fighter))0x00132A50)
#define BODY_IS_HIDDEN(body)    (BODY_FLAGS(body, 2) & 0x04)

#define FIGHTER_STARTUP         ((void (*)(void))0x00133BA0)

#define PROCESS_FUNCTION(process)  (*(void (**)(void))((char *)(process) + 0xE0))

#define ResetSide               ((void (*)(int side))0x00182D10)
#define ResetRoundEffects       ((void (*)(void))0x00277940)
#define SetFadeState            ((void (*)(int frames, int sound))0x00184500)
#define FADE_SCREEN_ONLY        0
#define StartStageMusic         ((void (*)(void))0x00129DF0)
#define STAGE_MUSIC_HANDLE      (*(volatile int *)0x0064DF0C)
#define SoundStillPlaying       ((int (*)(int handle))0x00315A70)
#define StageMusicPlaying()     (STAGE_MUSIC_HANDLE && SoundStillPlaying(STAGE_MUSIC_HANDLE))
#define GetMasterVolume         ((float (*)(void))0x0012A110)
#define SetMasterVolume         ((void (*)(float volume))0x0012A120)
#define MASTER_VOLUME_LEVEL     (*(volatile float *)0x0064C868)

#define LoadFileGroup           ((void (*)(int group))0x0012A4F0)
#define WaitForFileLoads        ((void (*)(void))0x0012ABD0)
#define FIGHT_FILE_GROUP        2

typedef struct Vector3 { float x, y, z; } Vector3;
#define BODY_POSITION(body)     ((Vector3 *)((char *)(body) + 0xC0))
#define BODY_FACING(body)       ((Vector3 *)((char *)(body) + 0xF0))
#define SetFighterPosition      ((void (*)(void *body, Vector3 *position, Vector3 *facing))0x00132EC0)

#define SetCameraTarget         ((void (*)(int camera_side, Vector3 *position))0x0019E190)
#define FIGHTER_CAMERA_SIDE(fighter)  (*(volatile int *)((char *)(fighter) + 0x2F4))

#define STAGE_FLOOR_HEIGHT      (*(volatile float *)0x006600B4)
#define BODY_FLOOR(body)        (*(float *)((char *)(body) + 0x7C))
#define FIGHTER_LEVEL_OBJECT(fighter)  ((SavedObject *)((char *)(fighter) + 0x9CC))
void Game_PutInStageLevel(GameObject *level_object, int level_info, float floor);
#define PutInStageLevel         Game_PutInStageLevel

#define SELF_FIGHTER            (*(Fighter **)0x0064DFC0)
#define SELF_BODY               (*(void **)0x0064DFBC)
#define OPPONENT_BODY           (*(void **)0x0064DFB8)
#define SELF_BRAIN              (*(GameObject **)0x0064DFB0)
#define SELF_ANIMATOR           (*(char **)0x0064DF80)

#define BODY_FLAGS(body, byte)  (*((unsigned char *)(body) + 0x0C + (byte)))
#define ANIMATOR_FLIPPED(anim)  (*(int *)((anim) + 0x38) & 8)

#define ANIMATIONS              ((void **)0x0065BA80)
#define ANIMATION_BOSS_STOMP    8
#define ANIMATION_DROP_IN       32
#define ANIMATION_GIVE_SPACE    229

#define SetFighterState         ((void (*)(int state))0x001E9FF0)
#define ResetAnimation          ((void (*)(void))0x001E9A10)
#define IsOpponentBehind        ((int (*)(void))0x001E5490)
void Game_PlayAnimation(void *anim, int flags, float speed, float frames);
#define PlayAnimation           Game_PlayAnimation
#define FaceOpponent            ((void (*)(void))0x001E9150)
#define SetAnimationSpeed       ((void (*)(float speed))0x001E9FD0)
#define SetAirMotion            ((void (*)(float rise, float gravity))0x001E84D0)
#define WaitAnimationFrames     ((void (*)(float frames))0x001EB2A0)
#define AnimateFrames           ((void (*)(float frames))0x001EAF50)
#define StopMoving              ((void (*)(void))0x001E9DE0)
#define TakeStance              ((void (*)(float blend))0x001F1040)
#define TakeStanceOtherSide     ((void (*)(float blend))0x001F0F70)
#define WaitUntilLanded         ((void (*)(void))0x001EF040)
void Game_PlayAnimationBlended(void *anim, int flags, float blend);
#define PlayAnimationBlended    Game_PlayAnimationBlended
#define WaitUntilFramesBeforeEnd ((void (*)(float frames))0x001EA250)
#define SpaceBehind             ((float (*)(void))0x0025DEF0)
#define PlayGrunt               ((void (*)(int kind))0x0012CF20)
#define PlaySoundGroup          ((void (*)(int group))0x0012CFA0)
#define RememberMove            ((void (*)(int state, int frames))0x001F60D0)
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
#define ANIMATOR_LAST_RUN(anim) (*(volatile int *)((anim) + 0x2C))
#define FRAME_COUNTER           (*(volatile int *)0x0064DEB4)
#define BODY_GRAVITY(body)      (*(float *)((char *)(body) + 0x34))
#define BODY_AIR_SPEED(body, i) (*(float *)((char *)(body) + 0xD0 + 4 * (i)))
#define FIGHTER_AIR_PROCESS(fighter)  ((SavedObject *)((char *)(fighter) + 0xE0))
#define FIGHTER_STATE(fighter)  (*(volatile int *)((char *)(fighter) + 0x388))
#define STATE_WIN_POSE          0x4253
#define FIGHTER_PREVIOUS_STATE(fighter) (*(volatile int *)((char *)(fighter) + 0x38C))
#define FIGHTER_STATE_TIME(fighter)     (*(volatile int *)((char *)(fighter) + 0x384))

#define FIGHTER_BACK_TO_FIGHTING ((void (*)(void))0x001F1B10)
#define DO_NOTHING              ((void (*)(void))0x0012F350)

#define StartProcess            ((void (*)(GameObject *process, void (*function)(void)))0x00133020)

void Game_HitOpponentWithReaction(int reaction, int flags, float amount);
#define HitOpponentWithReaction Game_HitOpponentWithReaction
#define REACTION_TABLE          ((int *)0x005A72C0)
#define REACTION_BLAST_BACK     196
#define REACTION_REJUVENATE     197

#define PrepareBodyParts        ((void (*)(Player *player))0x00131120)
#define GetBodyPartSet          ((void *(*)(Player *player, int which, int kind))0x0026B300)
void *Game_ThrowBodyPart(void *body, int bone, Vector3 *position, void *set,
                         int a4, int a5, int lifetime, int a7,
                         float spin, float a9, float a10);
#define ThrowBodyPart           Game_ThrowBodyPart
#define SetPartVelocity         ((void (*)(void *part, Vector3 *velocity))0x00137FB0)
#define SetPartForce            ((void (*)(void *part, Vector3 *force))0x001380E0)
#define DetachBodyPart          ((void *(*)(void *body, int bone, int on))0x0026AF80)
#define HideBodyBone            ((void (*)(void *body, int bone, int keep))0x0013E370)
#define StartBloodGusher        ((void *(*)(void *table, Fighter *fighter, void *body, int bone, \
                                             Vector3 *offset, Vector3 *direction))0x002766A0)
#define GUSHER_TABLE            ((void *)0x005BD560)
#define StartPartBlood          ((void (*)(int flags, int bone, Fighter *fighter, void *part))0x00269600)
#define IsGoreOff               ((int (*)(void))0x002764F0)
#define BodyMatrix              ((void *(*)(void *body))0x0013FE90)
#define BoneMatrix              ((void *(*)(void *body, int bone))0x0013A380)
#define TurnByMatrix            ((void (*)(Vector3 *out, Vector3 *in, void *matrix))0x00156C70)
#define ClearVector             ((void (*)(Vector3 *vector))0x001565A0)
#define BonePosition            ((void (*)(void *body, int bone, Vector3 *offset, Vector3 *out))0x0013A4D0)
#define FindEffect              ((int (*)(const char *name, int bank))0x002F9380)
#define CreateEffect            ((void *(*)(int effect))0x002F8F10)
void Game_PlaceEffect(void *effect, int how, float x, float y, float z);
#define PlaceEffect             Game_PlaceEffect
#define StartEffect             ((void (*)(void *effect))0x002FC2B0)
#define DropFighterItems        ((void (*)(Fighter *fighter, int how, void *items))0x002276A0)
#define HideFighterExtras       ((void (*)(Fighter *fighter))0x00132BE0)
#define HideObject              ((void (*)(GameObject *object))0x0013FDD0)
#define FIGHTER_ITEMS(fighter)  (*(void **)((char *)(fighter) + 0x450))
#define FIGHTER_BRAIN(fighter)  ((SavedObject *)((char *)(fighter) + 0x78))

void Game_ContinueAs(void (*function)(void), void *method);
static inline void ContinueAs(void (*function)(void))
{
    Game_ContinueAs(function, (void *)CURRENT_PROCESS->functions[8]);
}

#define SetCameraMode           ((void (*)(int camera, void (*function)(void), int now))0x00180D50)
#define CAMERA_FOLLOW_FIGHT     ((void (*)(void))0x001808D0)
void Game_ShakeCamera(int strength, float amount);
#define ShakeCamera             Game_ShakeCamera
int Endurance_PlaySound(int sound);
#define PlaySound               Endurance_PlaySound
#define SOUND_NONE              (-1)
#define WII_FIRST_ENDURANCE_SOUND   6530
#define ENDURANCE_SOUND_COUNT       24
#define ENDURANCE_SOUND(wii_id)     (((wii_id) & 0xFFFF0000) | (0x25B8 + ((wii_id) & 0xFFFF) - WII_FIRST_ENDURANCE_SOUND))
#define SOUND_REJUVENATE_WORD       ((9 << 16) | (0x25B8 + 15))
#define SOUND_RESULTS_WINDOW        ((9 << 16) | (0x25B8 + 16))
#define SOUND_KAHN(n)               ((9 << 16) | (0x25B8 + 17 + (n)))
#define KAHN_START_LINES            2
#define KAHN_FIRST_TAUNT            2
#define KAHN_TAUNTS                 5
#define SOUND_GROUND_POUND      ENDURANCE_SOUND(0x91989)
#define Hud_RestoreSide         ((void (*)(int hud_info, int side))0x00186D80)
#define FIGHTER_HUD_INFO(fighter)  (*(int *)((char *)(fighter) + 0x440))

#define ROUND_OVER_FLAG         0x80

#define UpdateBody              ((void (*)(void *body))0x0013C3C0)
#define UpdateBodyPose          ((void (*)(void *body))0x0013AF00)
#define UpdateBodyCollision     ((void (*)(void *body))0x00139BD0)
#define ResetFightCamera        ((void (*)(void))0x00506160)
#define FinishRoundSetup        ((void (*)(void))0x0019E0A0)
#define FindProcess             ((GameObject *(*)(int id))0x0012ED10)
#define FIGHTER_FLAGS_1C(fighter)  (*((unsigned char *)(fighter) + 0x1C))

#define CreateSprite            ((GameObject *(*)(int group, int id, const char *name, int flags, int layer))0x00172D80)
#define FIGHT_SPRITE_NAME       ((const char *)0x005F9528)
#define SPRITE_X(sprite)        (*(int *)((char *)(sprite) + 0x14))
#define SPRITE_Y(sprite)        (*(int *)((char *)(sprite) + 0x18))
#define SPRITE_SCALE_X(sprite)  (*(float *)((char *)(sprite) + 0x28))
#define SPRITE_SCALE_Y(sprite)  (*(float *)((char *)(sprite) + 0x2C))
#define SPRITE_FLAGS(sprite)    (*(unsigned char *)((char *)(sprite) + 0x0C))
#define SPRITE_SCALE_FROM_CENTRE 0x10
#define SPRITE_IMAGE(sprite)    (*(char **)((char *)(sprite) + 0x34))
#define IMAGE_WIDTH(image)      (*(int *)((image) + 0x54))
#define IMAGE_HEIGHT(image)     (*(int *)((image) + 0x58))
#define IMAGE_FINAL_SCALE_X(image) (*(float *)((image) + 0x64))
#define IMAGE_FINAL_SCALE_Y(image) (*(float *)((image) + 0x68))
#define TEXT_ALPHA(text)        (*(int *)((char *)(text) + 0xB8))
#define SetSpriteAlpha          ((void (*)(GameObject *sprite, int alpha))0x00183B10)
void Game_SetTextScale(GameObject *text, float x, float y);
#define SetTextScale            Game_SetTextScale
#define GetLanguage             ((int (*)(void))0x00182E30)
#define GetLanguageColumn       ((int (*)(void))0x00182E70)
#define CreateProcess           ((GameObject *(*)(int id, int priority, void (*function)(void), int data_size, void *data))0x0012DDA0)
#define CreateBigProcess        ((GameObject *(*)(int id, int priority, void (*function)(void), int data_size, void *data))0x0012DCC0)
#define TEXT_Y(text)            (*(int *)((char *)(text) + 0x2C))
#define BANNER_SPRITE_GROUP     0x1000B
#define BANNER_SPRITE_ID        0x201D
#define BANNER_SPRITE_LAYER     39
#define SCREEN_HEIGHT           (*(volatile int *)0x0064DEF4)

#define PlayAnnouncerAfter      ((void (*)(int clip, int delay_frames))0x0012B890)
#define ANNOUNCER_FIGHT         0x80000
#define ANNOUNCER_PRAISE        0x80001
#define ANNOUNCER_PRAISE_COUNT  5
#define PRAISE_DELAY            75

#define Hud_ShowFightBanner             ((void (*)(void))0x001641D0)
#define Fight_RestartRound              ((void (*)(int stage_kill))0x00166C00)

#define Fight_RoundStart                ((void (*)(void))0x00168090)
#define Fight_ShowWinnerAndFatality     ((void (*)(void))0x00165910)

#define Fight_TimerTick         ((int (*)(void))0x00168670)
#define Fight_DecideRoundWinner ((int (*)(void))0x00164750)
#define ROUND_TIMER             (*(volatile int *)0x006602E0)
#define ROUND_TIMER_FRAMES      (*(volatile int *)0x0064E108)
#define ROUND_TIMER_SHOWN       (*(volatile int *)0x0064E104)
#define ROUND_TIMER_OFF         (*(volatile int *)0x0064C3C8)
#define ROUND_TIMER_LABEL       ((SavedObject *)0x0064E110)
#define ROUND_WINNER            (*(volatile int *)0x0064E100)
#define MATCH_WINNER            (*(volatile int *)0x0064E124)
#define GAME_FLAGS_4            (*(volatile unsigned char *)0x00660084)
#define TIMER_LABEL_TEXT        ((char *)0x0065EF98)
#define TIMER_LABEL_ID          0x2013
#define TIMER_LABEL_FONT        4
#define TIMER_LABEL_Y           392
#define TIMER_LABEL_LAYER       19
#define CreateTextCentred       ((GameObject *(*)(int id, int font, const char *text, int x, int y, int layer))0x0016F670)
#define FormatText              ((int (*)(char *buffer, const char *format, ...))0x001DE4B0)

#define Random                  ((unsigned short (*)(int limit))0x00185C30)

#define IsCharacterLocked       ((int (*)(int character, int flag, int mode))0x001892D0)

#define IsStageLocked           ((int (*)(int stage))0x00141770)

void Restored_FixMatchingCostumes(void *player);
void Restored_DressCpu(char *cpu, int roll);
const char *Restored_NameOf(char *player, const char *name);
int Restored_PickCall(char *player, int sound);
int Ladder_LookRoll(void);
#define FixMatchingCostumes(player) Restored_FixMatchingCostumes(player)

#define SetupSideCharacter      ((void (*)(int side, int character, int costume))0x001331B0)

#define Process_Start           ((void (*)(int code, void (*function)(void)))0x001225D0)

#define FIGHT_START_PROCESS     ((void (*)(void))0x0016A4C0)
#define FIGHT_PROCESS_CODE      2

#define MAIN_MENU_PROCESS       ((void (*)(void))0x00155250)
#define MAIN_MENU_PROCESS_CODE  0

#endif
