/*
 * Debug log. Records what both fighters are doing step by step while the
 * next opponent comes in, so it can be read out of PCSX2 over PINE while the
 * game is running. Doesn't draw anything.
 *
 * Each entry is the step (TRACE_... in endurance.h), the frame, and for both
 * fighters: position, floor, body flags and process function.
 */

#include "game.h"
#include "endurance.h"

#define TRACE_ENTRIES   32      /* 64 bytes each, code area is tight (a swap is ~15) */
#define TRACE_MAGIC     0x45545243      /* "CRTE" */

typedef struct TraceSide {
    float x, y, z, floor;
    unsigned int body_flags;            /* body bytes +0xC..+0xF */
    unsigned int process_function;
    int state;
} TraceSide;

typedef struct TraceEntry {
    int step;
    int frame;
    TraceSide side[2];
} TraceEntry;

typedef struct TraceLog {
    int magic;
    int count;
    TraceEntry entries[TRACE_ENTRIES];
} TraceLog;

TraceLog endurance_trace;

static void RecordSide(TraceSide *out, Player *player)
{
    void *body = player->body;
    out->process_function = player->process ? (unsigned int)PROCESS_FUNCTION(player->process) : 0;
    out->state = player->fighter ? FIGHTER_STATE(player->fighter) : -1;
    if (!body) {
        out->x = out->y = out->z = out->floor = 0.0f;
        out->body_flags = 0;
        return;
    }
    out->x = BODY_POSITION(body)->x;
    out->y = BODY_POSITION(body)->y;
    out->z = BODY_POSITION(body)->z;
    out->floor = BODY_FLOOR(body);
    out->body_flags = *(unsigned int *)((char *)body + 0x0C);
}

void Trace_Start(void)
{
    endurance_trace.magic = TRACE_MAGIC;
    endurance_trace.count = 0;
}

void Trace(int step)
{
    TraceEntry *entry;
    if (endurance_trace.magic != TRACE_MAGIC || endurance_trace.count >= TRACE_ENTRIES)
        return;
    entry = &endurance_trace.entries[endurance_trace.count];
    entry->step = step;
    entry->frame = FRAME_COUNTER;
    RecordSide(&entry->side[0], PLAYER_1);
    RecordSide(&entry->side[1], PLAYER_2);
    endurance_trace.count++;
}
