#include "game.h"
#include "endurance.h"

#ifdef ENDURANCE_TRACE

#define TRACE_ENTRIES   32
#define TRACE_MAGIC     0x45545243

typedef struct TraceSide {
    float x, y, z, floor;
    unsigned int body_flags;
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

#endif
