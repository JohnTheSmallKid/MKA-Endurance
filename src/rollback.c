#ifdef INPUT_ONLINE

#include "rollback.h"

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef unsigned long long u64;

#define WORD(address)       (*(volatile u32 *)(address))
#define PAGE                4096
#define LINE                64
#define LINES_IN_PAGE       (PAGE / LINE)
#define IN_RAM(address)     ((address) >= 0x00100000 && (address) < 0x02000000)

#define MOST_COPIES         1024
#define MOST_LOG_PAGES      384
#define USUAL_COPIES        850
#define LEAST_LOG_PAGES     120
#define ROOM_TO_GROW        48
#define LOOKED_AT_A_FRAME   64
#define LOOKED_AT_OUTSIDE   16

static const struct { u32 start, end; } areas[] = {
    { 0x0059B000, 0x0059C000 },
    { 0x005A1000, 0x005E0000 },
    { 0x005F6000, 0x00631000 },
    { 0x0064C000, 0x00650000 },
    { 0x0065B000, 0x006A0000 },
    { 0x006A3000, 0x006A7000 },
    { 0x006AA000, 0x006AB000 },
    { 0x006AC000, 0x006D1000 },
    { 0x00787000, 0x0079A000 },
};
#define AREAS               ((int)(sizeof(areas) / sizeof(areas[0])))
#define WATCHED_PAGES       3200

static const struct { u32 start, end; } not_ours[] = {
    { 0x0059B000, 0x0059B560 }, { 0x0059B570, 0x0059C000 }, { 0x0065B000, 0x0065BFE0 },
    { 0x0064C190, 0x0064C194 }, { 0x0064C19C, 0x0064C1A0 }, { 0x0064C4C8, 0x0064C4EC }, { 0x0064E4C0, 0x0064E768 }, { 0x0064E8C0, 0x0064E8C8 },
    { 0x0064C860, 0x0064C898 },
    { 0x0064CC84, 0x0064CEC4 }, { 0x0064D164, 0x0064D17C }, { 0x0064D820, 0x0064D930 },
    { 0x0064ECAC, 0x0064ECF4 }, { 0x0064ECF8, 0x0064ED78 }, { 0x0064ED88, 0x0064F10C }, { 0x0064F400, 0x00650000 },
    { 0x005A4240, 0x005A4324 }, { 0x005FD1E0, 0x005FD480 }, { 0x0068F518, 0x0068F5B8 },
    { 0x0069F290, 0x0069F34C }, { 0x0069F354, 0x006A0000 },
    { 0x006A3400, 0x006A4C80 }, { 0x006AA600, 0x006AB000 },
    { 0x0064C7D8, 0x0064C7DC }, { 0x0064C7F8, 0x0064C7FC }, { 0x0064EAB8, 0x0064EAC8 },
    { 0x005BE580, 0x005C0B50 }, { 0x006B67E0, 0x006B97A8 },
    { 0x006D0950, 0x00787B10 },
    { 0x007C4000, 0x007C4A00 },
};
#define NOT_OURS            ((int)(sizeof(not_ours) / sizeof(not_ours[0])))
#define SMALL_VARIABLES     0x0064C000
#define SMALL_VARIABLES_END 0x00650000

#define NO_COPY             0xFFFF
#define UNUSED              0xFFFE
#define HAS_COPY(number)    (copy_of[number] < UNUSED)

static const struct { u16 first, last; } always[] = {
    { 0x59B, 0x59B }, { 0x5A2, 0x5A2 }, { 0x5A4, 0x5A4 }, { 0x5CA, 0x5CA }, { 0x630, 0x630 }, { 0x64C, 0x64F }, { 0x65B, 0x660 },
    { 0x69C, 0x69F }, { 0x6B5, 0x6B5 }, { 0x6D0, 0x6D0 }, { 0x787, 0x794 },
    { 0x793, 0x795 }, { 0x6A3, 0x6A6 }, { 0x6AA, 0x6AA },
};
#define ALWAYS              ((int)(sizeof(always) / sizeof(always[0])))

extern char _own_start[], _own_end[], _code_start[], _code_end[];
#define EFFECTS_HEAP        0x007C4A00
#ifdef INPUT_ONLINE_LOCAL_TEST
#define FIRST_HEAP          0x009D8210
#else
#define FIRST_HEAP          ((u32)_code_end + 16)
#endif
#define FILES_SIZE          0x00800000
#define MOST_HEAPS          32
static u32 heaps[MOST_HEAPS];
static int heap_count;

typedef struct {
    u32 address, copy, unused[2];
    u64 before[LINE / 8];
} Change;
#define CHANGES_IN_PAGE     (PAGE / (int)sizeof(Change))

int rollback_replaying;
unsigned int rollback_pages, rollback_late_pages, rollback_logged, rollback_room;

static u16 watched[WATCHED_PAGES];
static u16 copy_of[WATCHED_PAGES];
static u32 page_sums[WATCHED_PAGES];
static int watched_count;
static u16 copied_pages[MOST_COPIES];
static u32 room_pages[MOST_COPIES + MOST_LOG_PAGES];
static const u32 *copies;
static int copy_count, copy_room;
static const u32 *log_pages;
static int log_room;
static u32 log_start[ROLLBACK_FRAMES + 2], log_end;
static u32 particles_start[ROLLBACK_FRAMES + 2];
static u32 largest_save;
static int saved_frames[ROLLBACK_FRAMES + 2];
#define SEND_QUEUE          WORD(0x0064E508)
#define SEND_BUFFER_2       WORD(0x0064E594)
#define SEND_BUFFER_SIZE    WORD(0x0064E588)
static u32 queue_start, queue_end;
#define FILE_HEAP           WORD(0x0064EC44)
static u32 files_start, files_end;
static u32 watched_end;
static int newest_frame = -1, oldest_frame, next_page, next_outside, first_heap;

static u32 SumPage(u32 page)
{
    const u32 *word = (const u32 *)(page * PAGE), *end = word + PAGE / 4;
    u32 a = 0, b = 0;

    for (; word < end; word += 4) {
        a += word[0]; b += a;
        a += word[1]; b += a;
        a += word[2]; b += a;
        a += word[3]; b += a;
    }
    return a ^ (b << 7) ^ (b >> 25);
}

static inline void CopyLine(void *to, const void *from)
{
    __asm__ volatile(
        "lq $8, 0(%1)\n\tlq $9, 16(%1)\n\tlq $10, 32(%1)\n\tlq $11, 48(%1)\n\t"
        "sq $8, 0(%0)\n\tsq $9, 16(%0)\n\tsq $10, 32(%0)\n\tsq $11, 48(%0)"
        : : "r"(to), "r"(from) : "$8", "$9", "$10", "$11", "memory");
}

static inline u64 Compare(const void *a, const void *b)
{
    u64 result;

    __asm__ volatile(
        "lq $8, 0(%1)\n\tlq $9, 0(%2)\n\tlq $10, 16(%1)\n\tlq $11, 16(%2)\n\t"
        "pxor $8, $8, $9\n\tlq $12, 32(%1)\n\tpxor $10, $10, $11\n\tlq $13, 32(%2)\n\t"
        "por $8, $8, $10\n\tlq $14, 48(%1)\n\tpxor $12, $12, $13\n\tlq $15, 48(%2)\n\t"
        "por $8, $8, $12\n\tpxor $14, $14, $15\n\tpor $8, $8, $14\n\t"
        "pcpyud $9, $8, $8\n\tor %0, $8, $9"
        : "=r"(result) : "r"(a), "r"(b) : "$8", "$9", "$10", "$11", "$12", "$13", "$14", "$15", "memory");
    return result;
}

#ifdef INPUT_ONLINE_LOCAL_TEST
u32 *rollback_stats, *rollback_stats_2;
static u32 stats_late;
#define NOTE_LATE(page, why) (stats_late < 1023 ? (void)(rollback_stats[++stats_late] = (page) << 16 | (why) << 15 | (newest_frame & 0x7FFF), rollback_stats[0] = stats_late) : (void)0)
#define NOTE_CHANGE(copy)   (rollback_stats_2[copy]++)
#else
#define NOTE_LATE(page, why)
#define NOTE_CHANGE(copy)
#endif

static Change *ChangeAt(u32 number)
{
    number %= (u32)(log_room * CHANGES_IN_PAGE);
    return (Change *)log_pages[number / CHANGES_IN_PAGE] + number % CHANGES_IN_PAGE;
}

typedef struct Pool { u32 id, index, count, base, size, parts; struct Pool *next; } Pool;

#define MOST_ROOM           (MOST_COPIES + MOST_LOG_PAGES)
#define MOST_PARTS          16
#define ROOM_FOR_FILES      PAGE
static struct { const u32 *part; u32 start; } room_in[MOST_PARTS];
static int rooms;

static void ForgetDrawnIn(u32 from, u32 to);
static void ForgetDrawn(void);

static u32 EndOfFiles(const u32 *part)
{
    u32 used = 0, file = part[4], n;

    for (n = part[3]; n && IN_RAM(file); n--) {
        used += (WORD(file + 12) + 255) & ~255u;
        file = WORD(file + 24);
    }
    return part[1] + used;
}

#define HEAP_FREE_BLOCKS    16
#define FREE_NEXT(block)    WORD(block)
#define FREE_SIZE(block)    WORD((block) + 8)
#define LEAST_FREE_BLOCK    0x40000
static const struct { u32 heap, kept; } free_heaps[] = {
    { 0x0064EC3C, 0x10000 },
    { 0x0064EC40, 0x40000 },
    { 0, 0x80000 },
};
#define FREE_HEAPS          ((int)(sizeof(free_heaps) / sizeof(free_heaps[0])))
static struct { u32 heap, block, start, end; } free_room[FREE_HEAPS];
static int free_rooms;

static int AddFreeMemory(int found)
{
    int i, k;

    free_rooms = 0;
    for (i = 0; i < FREE_HEAPS && found < MOST_ROOM; i++) {
        u32 heap = free_heaps[i].heap ? WORD(free_heaps[i].heap) : EFFECTS_HEAP, block, at, end;

        if (!IN_RAM(heap) || (heap & 3))
            continue;
        block = WORD(heap + 16);
        for (k = 0; k < HEAP_FREE_BLOCKS && IN_RAM(block) && FREE_SIZE(block) < LEAST_FREE_BLOCK; k++)
            block = FREE_NEXT(block);
        if (k == HEAP_FREE_BLOCKS || !IN_RAM(block) || FREE_SIZE(block) < LEAST_FREE_BLOCK)
            continue;
        end = block + 16 + FREE_SIZE(block) - free_heaps[i].kept;
        free_room[free_rooms].start = (block + 2 * PAGE - 1) & ~(PAGE - 1);
        for (at = free_room[free_rooms].start; at + PAGE <= end && found < MOST_ROOM; at += PAGE)
            room_pages[found++] = at;
        free_room[free_rooms].heap = heap;
        free_room[free_rooms].block = block;
        free_room[free_rooms++].end = at;
    }
    return found;
}

static int IsRoom(u32 page)
{
    int i;

    for (i = 0; i < free_rooms; i++)
        if (page * PAGE >= free_room[i].start && page * PAGE < free_room[i].end)
            return 1;
    return 0;
}

static int RoomIsFree(u32 heap, u32 size)
{
    int i, k;

    for (i = 0; i < free_rooms; i++) {
        u32 block = WORD(free_room[i].heap + 16);

        for (k = 0; k < HEAP_FREE_BLOCKS && IN_RAM(block) && block != free_room[i].block; k++)
            block = FREE_NEXT(block);
        if (block != free_room[i].block
            || block + FREE_SIZE(block) < free_room[i].end + (heap == free_room[i].heap ? size + 64 : 0))
            return 0;
    }
    return 1;
}

static void FindRoom(void)
{
#ifdef INPUT_ONLINE_LOCAL_TEST
    int i;
#endif
    const Pool *pool = (const Pool *)WORD(0x0069F10C);
    int found = 0;

    rooms = 0;
    for (; IN_RAM((u32)pool); pool = pool->next) {
        u32 k;

        if (pool->id < 2 || pool->id > 5)
            continue;
        for (k = 0; k < pool->count && rooms < MOST_PARTS; k++) {
            const u32 *part = (const u32 *)pool->parts + 6 * k;
            u32 end = part[1] + (part[2] & 0x0FFFFFFF), start = EndOfFiles(part) + ROOM_FOR_FILES, at;

            start = (start + PAGE - 1) & ~(PAGE - 1);
            for (at = (end & ~(PAGE - 1)) - PAGE; at >= start && at < end && found < MOST_ROOM; at -= PAGE) {
                room_pages[found++] = at;
                room_in[rooms].part = part;
                room_in[rooms].start = at;
            }
            if (room_in[rooms].part == part)
                rooms++;
        }
    }
    found = AddFreeMemory(found);
#ifdef INPUT_ONLINE_LOCAL_TEST
    found -= 2;
    rollback_stats = (u32 *)room_pages[found];
    rollback_stats_2 = (u32 *)room_pages[found + 1];
    for (i = 0; i < 1024; i++)
        rollback_stats[i] = rollback_stats_2[i] = 0;
#endif
    rollback_room = found;
    log_room = found / 4;
    if (log_room < found - USUAL_COPIES)
        log_room = found - USUAL_COPIES;
    if (log_room < LEAST_LOG_PAGES)
        log_room = LEAST_LOG_PAGES;
    if (log_room > MOST_LOG_PAGES)
        log_room = MOST_LOG_PAGES;
    copy_room = found - log_room;
    if (copy_room > MOST_COPIES)
        copy_room = MOST_COPIES;
    copies = room_pages;
    log_pages = room_pages + copy_room;
}

#ifdef INPUT_ONLINE_LOCAL_TEST
u32 files_log[1 + 4 * 24];
#endif
void Rollback_BeforeFile(const u32 *part, u32 file)
{
    int i;

#ifdef INPUT_ONLINE_LOCAL_TEST
    if (files_log[0] < 24) {
        u32 *entry = files_log + 1 + 4 * files_log[0]++;
        entry[0] = newest_frame;
        entry[1] = part[0];
        entry[2] = WORD(file + 12);
        entry[3] = EndOfFiles(part) - part[1];
    }
#endif
    if (newest_frame == -1)
        return;
    ForgetDrawnIn(EndOfFiles(part), EndOfFiles(part) + WORD(file + 12));
    for (i = 0; i < rooms; i++)
        if (room_in[i].part == part && EndOfFiles(part) + WORD(file + 12) + 256 > room_in[i].start)
            Rollback_Stop();
}

static int GiveCopy(int number)
{
    u32 page = watched[number];
    int i;

    if (copy_count >= copy_room)
        return 0;
    copied_pages[copy_count] = page;
    copy_of[number] = copy_count;
    for (i = 0; i < PAGE; i += LINE)
        CopyLine((u64 *)(copies[copy_count] + i), (const u64 *)(page * PAGE + i));
    rollback_pages = ++copy_count;
    return 1;
}

#define IN_HEAP(a)          ((a) >= 0x007C4000 && (a) < 0x01FF0000 && !((a) & 3))
#define BLOCK_SIZE(block)   WORD((block) + 8)
#define LARGEST_BLOCK       0x00432000
#define MOST_TOUCHED        0x10000
#define LARGE_BLOCK         0x8000
#define MOST_COPIED_BLOCK   0x18000
#define PICTURE_BLOCK       0x40000
#define IS_HEAP(a)          (WORD((a) + 28) == 0xBEABBEAB)
#define HEAP_USED(heap)     WORD((heap) + 8)
#define HEAP_LAST(heap)     WORD((heap) + 12)
#define HEAP_FIRST(heap)    WORD((heap) + 16)
#define HEAP_KIND(heap)     WORD((heap) + 20)
#define HEAP_END(heap)      WORD((heap) + 60)
#define HEAP_ONE_SIZE(heap) WORD((heap) + 100)
#define KIND_ONE_SIZE       2
#define KIND_ONE_SIZE_2     5

static int NumberOf(u32 page)
{
    int low = 0, high = watched_count - 1;

    while (low < high) {
        int middle = (low + high) / 2;
        if (watched[middle] < page)
            low = middle + 1;
        else
            high = middle;
    }
    return watched[low] == page ? low : -1;
}

static int Watch(u32 start, u32 end, int state)
{
    u32 page;

    for (page = start / PAGE; page < (end + PAGE - 1) / PAGE; page++) {
        if (page < watched_end || (page * PAGE >= queue_start && (page + 1) * PAGE <= queue_end))
            continue;
        if (watched_count == WATCHED_PAGES)
            return 0;
        watched[watched_count] = page;
        copy_of[watched_count] = state;
        if (state == NO_COPY)
            page_sums[watched_count] = SumPage(page);
        watched_count++;
        watched_end = page + 1;
    }
    return 1;
}

static int Use(u32 from, u32 to, int copy)
{
    u32 page;

    for (page = from / PAGE; page <= (to - 1) / PAGE; page++) {
        int number = NumberOf(page);

        if (number < 0 || HAS_COPY(number) || IsRoom(page))
            continue;
        if (copy) {
            if (!GiveCopy(number))
                return 0;
        } else if (copy_of[number] == UNUSED) {
            copy_of[number] = NO_COPY;
            page_sums[number] = SumPage(page);
        }
    }
    return 1;
}

static int AddHeap(u32 heap, int small)
{
    if (heap_count == MOST_HEAPS)
        return 0;
    heaps[heap_count++] = heap + small;
    return 1;
}

static int FindHeaps(void)
{
    u32 block, inside;

    heap_count = 0;
    if (!IS_HEAP(EFFECTS_HEAP) || !IS_HEAP(FIRST_HEAP))
        return 0;
    AddHeap(EFFECTS_HEAP, 0);
    for (block = HEAP_USED(FIRST_HEAP); IN_HEAP(block); block = WORD(block + 4)) {
        u32 heap = block + 16;

        if (!IS_HEAP(heap) || HEAP_KIND(heap) != 0 || BLOCK_SIZE(block) >= FILES_SIZE || heap == files_start)
            continue;
        if (!AddHeap(heap, 0))
            return 0;
        for (inside = HEAP_USED(heap); IN_HEAP(inside); inside = WORD(inside + 4))
            if (IS_HEAP(inside + 16) && HEAP_KIND(inside + 16) == KIND_ONE_SIZE && !AddHeap(inside + 16, 1))
                return 0;
    }
    return heap_count > 8;
}

#define FOR_NETWORK(block)  (WORD((block) + 12) & 0x20000)
#define MOST_NETWORK_BLOCKS 2048
#define MOST_BLOCKS         32768
#define RAM_PAGES           (0x02000000 / PAGE)
static u32 network[MOST_NETWORK_BLOCKS];
static u16 network_size[MOST_NETWORK_BLOCKS];
static int network_count;
static u8 network_pages[RAM_PAGES / 8];

static void SortNetwork(void)
{
    int gap, i, k;

    for (gap = network_count / 2; gap > 0; gap /= 2)
        for (i = gap; i < network_count; i++) {
            u32 start = network[i];
            u16 size = network_size[i];

            for (k = i; k >= gap && network[k - gap] > start; k -= gap) {
                network[k] = network[k - gap];
                network_size[k] = network_size[k - gap];
            }
            network[k] = start;
            network_size[k] = size;
        }
}

static int FindNetwork(void)
{
    u32 block, page;
    int i, k;

    network_count = 0;
    for (i = 0; i < (int)sizeof(network_pages); i++)
        network_pages[i] = 0;
    for (i = 0; i < heap_count; i++) {
        if (heaps[i] & 1)
            continue;
        for (block = HEAP_USED(heaps[i]), k = 0; IN_HEAP(block); block = WORD(block + 4), k++) {
            u32 start = block + 16, size = (BLOCK_SIZE(block) + 15) / 16;

            if (k == MOST_BLOCKS)
                return 0;
            if (!FOR_NETWORK(block) || !size)
                continue;
            if (network_count == MOST_NETWORK_BLOCKS || size > 0xFFFF || !IN_RAM(start + 16 * size - 1))
                return 0;
            network[network_count] = start;
            network_size[network_count++] = size;
            for (page = start / PAGE; page <= (start + 16 * size - 1) / PAGE; page++)
                network_pages[page / 8] |= 1 << (page % 8);
        }
    }
    SortNetwork();
    return 1;
}

static int IsNetwork(u32 from, u32 to)
{
    u32 page = from / PAGE;
    int low = 0, high = network_count;

    if (page >= RAM_PAGES || !(network_pages[page / 8] & (1 << (page % 8))))
        return 0;
    while (low < high) {
        int middle = (low + high) / 2;

        if (network[middle] < to)
            low = middle + 1;
        else
            high = middle;
    }
    return low > 0 && from < network[low - 1] + 16 * network_size[low - 1];
}

static int UseHeap(u32 heap, int copy)
{
    u32 block;
    int i = 0;

    if (!IS_HEAP(heap) || !Use(heap, heap + 128, 1))
        return 0;
    for (block = HEAP_USED(heap); IN_HEAP(block) && i < MOST_BLOCKS; block = WORD(block + 4), i++) {
        u32 size = copy ? HEAP_ONE_SIZE(heap) : BLOCK_SIZE(block);

        if (size >= PICTURE_BLOCK || (size >= LARGE_BLOCK && IS_HEAP(block + 16)))
            size = 0;
        if (!Use(block, block + 16 + size,
                 copy || (size < MOST_COPIED_BLOCK && copy_count + ROOM_TO_GROW < copy_room)))
            return 0;
    }
    return 1;
}

#define IS_FOR_SCRIPTS(id)  ((id) == 0x29 || (id) == 0x0F || (id) == 0x77)

static void UseScripts(void)
{
    const Pool *pool = (const Pool *)WORD(0x0069F10C);
    u32 i;

    for (; IN_RAM((u32)pool); pool = pool->next)
        for (i = 0; i < pool->count; i++) {
            const u32 *part = (const u32 *)pool->parts + 6 * i;

            if (IS_FOR_SCRIPTS(part[0]) && part[3])
                Use(part[1], EndOfFiles(part), copy_count + ROOM_TO_GROW < copy_room);
        }
}

static int WatchInOrder(void)
{
    static struct { u32 start, end; int state; } found[24];
    const Pool *pool = (const Pool *)WORD(0x0069F10C);
    int count = 0, i, k;

    for (i = 0; i < heap_count; i++)
        if (!(heaps[i] & 1) && count < 24) {
            found[count].start = heaps[i];
            found[count].end = HEAP_END(heaps[i]) + 16;
            found[count++].state = UNUSED;
        }
    for (; IN_RAM((u32)pool); pool = pool->next)
        for (i = 0; i < (int)pool->count; i++) {
            const u32 *part = (const u32 *)pool->parts + 6 * i;

            if (!IS_FOR_SCRIPTS(part[0]) || !part[3] || count == 24)
                continue;
            found[count].start = part[1];
            found[count].end = EndOfFiles(part);
            found[count++].state = NO_COPY;
        }
    for (i = 0; i < count; i++) {
        int lowest = -1;

        for (k = 0; k < count; k++)
            if (found[k].start && (lowest < 0 || found[k].start < found[lowest].start))
                lowest = k;
        if (!Watch(found[lowest].start, found[lowest].end, found[lowest].state))
            return 0;
        found[lowest].start = 0;
    }
    return 1;
}

int Rollback_Start(void)
{
    int i;
#ifndef INPUT_ONLINE_LOCAL_TEST
    u32 page;
#endif

    Rollback_Stop();
    FindRoom();
    if (copy_room < 256)
        return 0;
    queue_start = SEND_QUEUE;
    queue_end = SEND_BUFFER_2 + SEND_BUFFER_SIZE;
    copy_count = watched_count = 0;
    watched_end = 0;
    files_start = FILE_HEAP;
    if (!IN_HEAP(files_start) || !IS_HEAP(files_start))
        return 0;
    files_end = HEAP_END(files_start) + 16;
    if (!FindHeaps() || !FindNetwork())
        return 0;
    rollback_late_pages = 0;
    largest_save = 0;
    for (i = 0; i < AREAS; i++)
        if (!Watch(areas[i].start, areas[i].end, NO_COPY))
            return 0;
    first_heap = watched_count;
    ForgetDrawn();
    if (!WatchInOrder())
        return 0;
#ifndef INPUT_ONLINE_LOCAL_TEST
    for (page = (u32)_code_start / PAGE; page < (u32)_code_end / PAGE; page++)
        if (page * PAGE < (u32)_own_start || (page + 1) * PAGE > (u32)_own_end)
            Use(page * PAGE, (page + 1) * PAGE, 0);
#endif
    for (i = 0; i < ALWAYS; i++)
        if (!Use(always[i].first * PAGE, (always[i].last + 1) * PAGE, 1))
            return 0;
    for (i = 0; i < heap_count; i++)
        if ((heaps[i] & 1) && !UseHeap(heaps[i] & ~1u, 1))
            return 0;
    UseScripts();
    for (i = heap_count - 1; i >= 0; i--)
        if (!(heaps[i] & 1) && !UseHeap(heaps[i], 0))
            return 0;
    next_page = first_heap;
    next_outside = 0;
    log_end = 0;
    newest_frame = -2;
    return 1;
}

void Rollback_Stop(void)
{
    newest_frame = -1;
}

unsigned int rollback_touched;
static void Touch(u32 from, u32 to)
{
    u32 page;

    for (page = from / PAGE; page <= (to - 1) / PAGE; page++) {
        int number, changed;

        if (newest_frame == -1)
            return;
        number = NumberOf(page);
        if (number < 0 || HAS_COPY(number) || IsRoom(page))
            continue;
        changed = copy_of[number] != UNUSED && SumPage(page) != page_sums[number];
        if (!GiveCopy(number)) {
            Rollback_Stop();
            return;
        }
        rollback_touched++;
        if (changed) {
            rollback_late_pages++;
            NOTE_LATE(page, 1);
        }
    }
}

static void TouchBlock(u32 block)
{
    int i;

    Touch(block, block + 16);
    for (i = 0; i < 8; i += 4)
        if (IN_HEAP(WORD(block + i)))
            Touch(WORD(block + i), WORD(block + i) + 16);
    if (BLOCK_SIZE(block) < LARGEST_BLOCK && IN_HEAP(block + BLOCK_SIZE(block) + 16))
        Touch(block + BLOCK_SIZE(block) + 16, block + BLOCK_SIZE(block) + 32);
}

void Rollback_BeforeHeapChange(u32 a, u32 b, u32 c)
{
    u32 what[3] = { a, b, c };
    int i;

    if (newest_frame == -1)
        return;
    for (i = 0; i < 3; i++) {
        u32 at = what[i], block;

        if (!IN_HEAP(at) || (at & 15))
            continue;
        if (IS_HEAP(at)) {
            Touch(at, at + 128);
            if (IN_HEAP(HEAP_USED(at)))
                TouchBlock(HEAP_USED(at));
            if (IN_HEAP(HEAP_LAST(at)))
                TouchBlock(HEAP_LAST(at));
            if (IN_HEAP(HEAP_FIRST(at)))
                TouchBlock(HEAP_FIRST(at));
            continue;
        }
        TouchBlock(at);
        block = at - *(u8 *)(at - 1) - 16;
        if (*(u8 *)(block + 15) == *(u8 *)(at - 1) && BLOCK_SIZE(block) < LARGEST_BLOCK)
            TouchBlock(block);
    }
}

void Rollback_BeforeAllocation(u32 size, u32 heap)
{
    u32 block;
    int i;

    if (newest_frame == -1 || !IN_HEAP(heap))
        return;
    if (!RoomIsFree(heap, size)) {
        Rollback_Stop();
        return;
    }
    Rollback_BeforeHeapChange(heap, 0, 0);
    if (HEAP_KIND(heap) == KIND_ONE_SIZE || HEAP_KIND(heap) == KIND_ONE_SIZE_2) {
        if (IN_HEAP(HEAP_LAST(heap)))
            Touch(HEAP_LAST(heap), HEAP_LAST(heap) + HEAP_ONE_SIZE(heap) + 32);
        return;
    }
    size = (size + 15) & ~15u;
    if (size < 16)
        size = 16;
    if (size > MOST_TOUCHED)
        size = MOST_TOUCHED;
    for (block = HEAP_FIRST(heap), i = 0; IN_HEAP(block) && i < 256; block = WORD(block), i++)
        if (BLOCK_SIZE(block) >= size) {
            u32 end = block + 16 + BLOCK_SIZE(block);
            TouchBlock(block);
            Touch(end - size - 16, end + 16);
            break;
        }
    for (block = HEAP_LAST(heap), i = 0; IN_HEAP(block) && i < 256; block = WORD(block + 4), i++)
        if (BLOCK_SIZE(block) >= size) {
            TouchBlock(block);
            Touch(block, block + size + 48);
            break;
        }
}

#define PROCESS_LIST        0x0064DF60
#define PROCESS_LIST_2      0x0064DF5C
#define PROCESS_SIZE        0x110
#define STACK_END(process)  WORD((process) + 0xF0)
#define STACK(process)      WORD((process) + 0xF4)
static void TouchProcesses(u32 list)
{
    u32 node;
    int i = 0;

    for (node = WORD(list); IN_HEAP(node) && i < 512; node = WORD(node + 4), i++) {
        u32 process = WORD(node);

        Touch(node, node + 24);
        if (!IN_HEAP(process))
            continue;
        Touch(process, process + PROCESS_SIZE);
        if (IN_HEAP(STACK(process)) && STACK_END(process) - STACK(process) < PAGE)
            Touch(STACK(process) - 64, STACK_END(process) + 16);
    }
}

static void LookAt(int number)
{
    if (SumPage(watched[number]) == page_sums[number])
        return;
    if (!GiveCopy(number)) {
        Rollback_Stop();
        return;
    }
    rollback_late_pages++;
    NOTE_LATE(watched[number], 0);
}

static int LookIn(int first, int end, int next, int looks)
{
    int steps;

    for (steps = end - first; steps > 0 && looks > 0 && newest_frame != -1; steps--) {
        if (next < first || next >= end)
            next = first;
        if (copy_of[next] == NO_COPY) {
            LookAt(next);
            looks--;
        }
        next++;
    }
    return next;
}

static void LookForNewPages(void)
{
    next_page = LookIn(first_heap, watched_count, next_page, LOOKED_AT_A_FRAME);
    next_outside = LookIn(0, first_heap, next_outside, LOOKED_AT_OUTSIDE);
}

#define PARTICLE_RINGS      2
#define RING(i)             (0x006D0910 + 0x1C * (i))
#define RING_USED(i)        WORD(RING(i))
#define RING_BUFFER(i)      WORD(RING(i) + 0x0C)
#define RING_SIZE(i)        WORD(RING(i) + 0x14)
#define RING_USED_AT_END(i) WORD(RING(i) + 0x18)
unsigned int rollback_particles;

static void SaveMemory(u32 at, u32 size, u32 limit)
{
    u32 end = at + size;

    for (; at < end; at += LINE) {
        Change *change = ChangeAt(log_end++);

        if (at + LINE > limit)
            at = limit - LINE;
        change->address = at;
        change->copy = 0;
        CopyLine(change->before, (const void *)at);
    }
}

static void SaveParticles(void)
{
    u32 before = log_end;
    int i;

    for (i = 0; i < PARTICLE_RINGS; i++) {
        u32 start = RING_BUFFER(i), size = RING_SIZE(i), end = start + size;

        if (!IN_RAM(start) || RING_USED(i) > size || RING_USED_AT_END(i) > size)
            continue;
        SaveMemory(start, RING_USED(i), end);
        SaveMemory((end - RING_USED_AT_END(i)) & ~15u, RING_USED_AT_END(i), end);
    }
    if (log_end - before > rollback_particles)
        rollback_particles = log_end - before;
}

static void PutParticlesBack(int frame)
{
    u32 i;

    for (i = particles_start[frame % (ROLLBACK_FRAMES + 2)]; i != log_end; i++) {
        const Change *change = ChangeAt(i);

        CopyLine((u64 *)change->address, change->before);
    }
}

static void KeepWaiting(int last_save, int frame);

#define COUNT_PER_TENTH     29491u
int rollback_save_time[2];

static u32 Clock(void)
{
    u32 count;

    __asm__ volatile("mfc0 %0, $9" : "=r"(count));
    return count;
}

void Rollback_Save(int frame)
{
    u32 started = Clock();
    int last_save = newest_frame;
    int i, j;

    if (newest_frame != -1 && !RoomIsFree(0, 0))
        Rollback_Stop();
    if (newest_frame == -1)
        return;
    TouchProcesses(PROCESS_LIST);
    TouchProcesses(PROCESS_LIST_2);
    if (newest_frame == -1)
        return;
    if (newest_frame == -2 || frame < newest_frame || frame > newest_frame + ROLLBACK_FRAMES) {
        log_end = 0;
        oldest_frame = newest_frame = frame;
        for (i = 0; i < ROLLBACK_FRAMES + 2; i++)
            saved_frames[i] = -1;
        log_start[frame % (ROLLBACK_FRAMES + 2)] = 0;
    }
    for (i = newest_frame + 1; i <= frame; i++) {
        log_start[i % (ROLLBACK_FRAMES + 2)] = particles_start[i % (ROLLBACK_FRAMES + 2)] = log_end;
        saved_frames[i % (ROLLBACK_FRAMES + 2)] = -1;
    }
    saved_frames[frame % (ROLLBACK_FRAMES + 2)] = frame;
    for (i = 0; i < copy_count; i++) {
        u64 *now = (u64 *)((u32)copied_pages[i] * PAGE), *copy = (u64 *)copies[i];

        for (j = 0; j < LINES_IN_PAGE; j++, now += LINE / 8, copy += LINE / 8) {
            Change *change;

            if (!Compare(now, copy))
                continue;
            NOTE_CHANGE(i);
            change = ChangeAt(log_end++);
            change->address = (u32)now;
            change->copy = (u32)copy;
            CopyLine(change->before, copy);
            CopyLine(copy, now);
        }
    }
    particles_start[frame % (ROLLBACK_FRAMES + 2)] = log_end;
    SaveParticles();
    rollback_logged = log_end - log_start[frame % (ROLLBACK_FRAMES + 2)];
    if (rollback_logged > largest_save)
        largest_save = rollback_logged;
    KeepWaiting(last_save, frame);
    newest_frame = frame;
    if (oldest_frame < frame - ROLLBACK_FRAMES)
        oldest_frame = frame - ROLLBACK_FRAMES;
    while (oldest_frame < frame
           && log_end - particles_start[oldest_frame % (ROLLBACK_FRAMES + 2)] > (u32)(log_room * CHANGES_IN_PAGE))
        oldest_frame++;
    LookForNewPages();
    i = (Clock() - started) / COUNT_PER_TENTH;
    rollback_save_time[0] += (i - rollback_save_time[0]) / (rollback_save_time[0] ? 4 : 1);
    if (i > rollback_save_time[1])
        rollback_save_time[1] = i;
}

int Rollback_IsOn(void)
{
    return newest_frame != -1;
}

#ifdef INPUT_ONLINE_LOCAL_TEST
int Rollback_OldestSaved(void) { return oldest_frame; }
#endif
int Rollback_NewestSaved(void)
{
    return newest_frame;
}

int Rollback_HasRoom(int frame)
{
    return log_end - particles_start[frame % (ROLLBACK_FRAMES + 2)] + largest_save + largest_save / 4
           < (u32)(log_room * CHANGES_IN_PAGE);
}

int Rollback_Nearest(int frame)
{
    if (newest_frame < 0)
        return -1;
    if (frame > newest_frame)
        frame = newest_frame;
    for (; frame >= oldest_frame && frame >= 0; frame--)
        if (saved_frames[frame % (ROLLBACK_FRAMES + 2)] == frame)
            return frame;
    return -1;
}

static int RangeHasNotOurs(u32 from, u32 to)
{
    int i;

    if (to > queue_start && from < queue_end)
        return 1;
    if (to > files_start && from < files_end)
        return 1;
    if (to > (u32)_own_start && from < (u32)_own_end)
        return 1;
    if (IsNetwork(from, to))
        return 1;
    for (i = 0; i < NOT_OURS; i++)
        if (to > not_ours[i].start && from < not_ours[i].end)
            return 1;
    return 0;
}

static u32 looked_page;
static int page_is_ours;

static int HasSomethingNotOurs(u32 line)
{
    u32 page = line / PAGE;

    if (page != looked_page) {
        looked_page = page;
        page_is_ours = !RangeHasNotOurs(page * PAGE, page * PAGE + PAGE);
    }
    return !page_is_ours && RangeHasNotOurs(line, line + LINE);
}

static int IsNotOurs(u32 address)
{
    int i;

    if (address >= queue_start && address < queue_end)
        return 1;
    if (address >= files_start && address < files_end)
        return 1;
    if (address >= (u32)_own_start && address < (u32)_own_end)
        return 1;
    if (IsNetwork(address, address + 4))
        return 1;
    for (i = 0; i < NOT_OURS; i++)
        if (address >= not_ours[i].start && address < not_ours[i].end)
            return 1;
    return 0;
}

#define SEND_QUEUE_END      WORD(0x0064E540)
#define SEND_QUEUE_AT       WORD(0x0064E544)
#define SHOWS_SOON          (*(volatile u8 *)0x0064E550)
#define QUEUE_IS_WAITING    (*(volatile u8 *)0x0064E554)
#define SENDING_TO_VIF      (WORD(0x10009000) & 0x100)
#define SENDING_TO_GIF      (WORD(0x1000A000) & 0x100)
#define VIF_BUSY            (WORD(0x10003C00) & 0x1F000007)
#define LONGEST_PICTURE     (294912 * 34)

int Rollback_PictureIsDone(void)
{
    return !(SEND_QUEUE_AT != SEND_QUEUE_END || QUEUE_IS_WAITING || SENDING_TO_VIF || SENDING_TO_GIF || VIF_BUSY);
}

#ifdef INPUT_ONLINE_LOCAL_TEST
u32 clear_times[8], clear_last[6];
#endif
static int WaitForPicture(void)
{
    u32 start, now;

    __asm__ volatile("mfc0 %0, $9" : "=r"(start));
#ifdef INPUT_ONLINE_LOCAL_TEST
    clear_times[0]++;
#endif
    while (!Rollback_PictureIsDone()) {
        __asm__ volatile("mfc0 %0, $9" : "=r"(now));
#ifdef INPUT_ONLINE_LOCAL_TEST
        if (SEND_QUEUE_AT != SEND_QUEUE_END) clear_last[0] = now - start;
        if (SHOWS_SOON) clear_last[1] = now - start;
        if (*(volatile u8 *)0x0064E554) clear_last[2] = now - start;
        if (SENDING_TO_VIF) clear_last[3] = now - start;
        if (SENDING_TO_GIF) clear_last[4] = now - start;
        if (VIF_BUSY) clear_last[5] = now - start;
#endif
        if (now - start > LONGEST_PICTURE)
            return 0;
    }
    return 1;
}

unsigned int rollback_picture_waits;

#define DRAWN_THINGS        1024
#define MOST_USES           256
#define NOT_FREED           0x7FFFFFFF
static struct { u32 address; int frame, since, freed; } drawn[DRAWN_THINGS];
unsigned int rollback_drawn, rollback_drawn_lost;
unsigned int rollback_reused;

void Rollback_Drawn(u32 address)
{
    u32 i = (address >> 4) * 0x9E3779B1u >> 22, tries;
    int oldest = newest_frame - ROLLBACK_FRAMES - 2;

    if (newest_frame == -1)
        return;
    for (tries = 0; tries < 48; tries++, i = (i + 1) % DRAWN_THINGS)
        if ((drawn[i].address == address && drawn[i].freed == NOT_FREED) || drawn[i].address == 0 || drawn[i].frame < oldest) {
            if (drawn[i].address != address)
                rollback_drawn++;
            if (drawn[i].address != address || drawn[i].frame < oldest || drawn[i].since > newest_frame)
                drawn[i].since = newest_frame;
            drawn[i].address = address;
            drawn[i].freed = NOT_FREED;
            drawn[i].frame = newest_frame;
            return;
        }
    rollback_drawn_lost++;
}

static void KeepWaiting(int last_save, int frame)
{
    int i;

    for (i = 0; i < DRAWN_THINGS; i++) {
        u32 address = drawn[i].address, waiting, uses;

        if (!address || drawn[i].freed != NOT_FREED || drawn[i].frame < last_save - ROLLBACK_FRAMES - 2)
            continue;
        waiting = WORD(address);
        uses = WORD(address + 4);
        if ((waiting && waiting < MOST_USES) || (uses && uses < MOST_USES))
            drawn[i].frame = frame;
    }
}

static void ForgetDrawn(void)
{
    int i;

    for (i = 0; i < DRAWN_THINGS; i++)
        drawn[i].address = 0;
}

static void ForgetDrawnIn(u32 from, u32 to)
{
    int i;

    for (i = 0; i < DRAWN_THINGS; i++)
        if (drawn[i].address + 8 > from && drawn[i].address < to && drawn[i].freed == NOT_FREED)
            drawn[i].freed = newest_frame;
}

void Rollback_BeforeFree(u32 a, u32 b, u32 c)
{
    if (newest_frame == -1)
        return;
    Rollback_BeforeHeapChange(a, b, c);
    if (!IN_HEAP(a))
        return;
    if (IS_HEAP(a))
        ForgetDrawnIn(b, b + HEAP_ONE_SIZE(a));
    else {
        u32 block = a - *(u8 *)(a - 1) - 16;
        ForgetDrawnIn(block, block + 16 + BLOCK_SIZE(block));
    }
}

void Original_DrawThing(u32 address);
void Rollback_DrawThing(u32 address)
{
    Rollback_Drawn(address);
    Original_DrawThing(address);
}

static int IsPutBack(u32 address)
{
    int number = NumberOf(address / PAGE);

    return number >= 0 && HAS_COPY(number) && !IsNotOurs(address);
}

static void ForgetNewerDrawn(int frame)
{
    int i;

    for (i = 0; i < DRAWN_THINGS; i++) {
        if (drawn[i].freed >= frame)
            drawn[i].freed = NOT_FREED;
        if (drawn[i].address && drawn[i].since >= frame && IsPutBack(drawn[i].address))
            drawn[i].frame = -1000;
    }
}

static void ForgetUses(void)
{
    int i, j;

    for (i = 0; i < DRAWN_THINGS; i++)
        if (drawn[i].address && drawn[i].frame >= newest_frame - ROLLBACK_FRAMES - 2)
            for (j = 0; j < 8; j += 4) {
                if (WORD(drawn[i].address + j) >= MOST_USES)
                    continue;
                if (drawn[i].freed == NOT_FREED)
                    WORD(drawn[i].address + j) = 0;
                else if (WORD(drawn[i].address + j))
                    rollback_reused++;
            }
}

#define QUEUE_STATE         0x0064E4C0
#define QUEUE_WORDS         (0x2A8 / 4)
static u32 queue_state[QUEUE_WORDS];

static int IsForInterrupt(u32 address)
{
    return address == 0x0064E52C || address == 0x0064E534 || address == 0x0064E538 || (address >= 0x0064E548 && address <= 0x0064E554);
}

void Rollback_KeepQueue(void)
{
    int i;

    WaitForPicture();
    for (i = 0; i < QUEUE_WORDS; i++)
        queue_state[i] = WORD(QUEUE_STATE + 4 * i);
}

void Rollback_Done(void)
{
    int i;

    for (i = 0; i < QUEUE_WORDS; i++)
        if (!IsForInterrupt(QUEUE_STATE + 4 * i))
            WORD(QUEUE_STATE + 4 * i) = queue_state[i];
    ForgetUses();
}

static void PutLineBack(u32 address, const void *before)
{
    const u32 *word = before;
    int i;

    if (!HasSomethingNotOurs(address)) {
        CopyLine((u64 *)address, before);
        return;
    }
    for (i = 0; i < LINE / 4; i++)
        if (!IsNotOurs(address + 4 * i))
            WORD(address + 4 * i) = word[i];
}

unsigned int rollback_wait_time;

#define NUMBERS_IN_CHANGE   (LINE / 4)

static int FindChanged(int frame)
{
    u32 oldest = frame < newest_frame ? log_start[(frame + 1) % (ROLLBACK_FRAMES + 2)] : log_end;
    u32 particles = particles_start[frame % (ROLLBACK_FRAMES + 2)];
    int room, count = 0, i, j;

    if ((int)(particles - oldest) < 0)
        oldest = particles;
    room = (log_room * CHANGES_IN_PAGE - (int)(log_end - oldest)) * NUMBERS_IN_CHANGE;
    for (i = 0; i < copy_count; i++) {
        u32 address = copied_pages[i] * PAGE, copy = copies[i];

        for (j = 0; j < LINES_IN_PAGE; j++) {
            if (!Compare((const void *)(address + j * LINE), (const void *)(copy + j * LINE)))
                continue;
            if (count >= room)
                return -1;
            ((u32 *)ChangeAt(log_end + count / NUMBERS_IN_CHANGE)->before)[count % NUMBERS_IN_CHANGE]
                = i * LINES_IN_PAGE + j;
            count++;
        }
    }
    return count;
}

#ifndef NOTE_WAIT
#define NOTE_WAIT(ticks)
#endif
void Rollback_GoTo(int frame)
{
    int i, j, changed = FindChanged(frame);
    u32 start, end, ring = log_end;

    __asm__ volatile("mfc0 %0, $9" : "=r"(start));
    if (!WaitForPicture())
        rollback_picture_waits++;
    __asm__ volatile("mfc0 %0, $9" : "=r"(end));
    NOTE_WAIT(end - start);
#ifdef INPUT_ONLINE_LOCAL_TEST
    if (end - start > 294912)
        clear_times[1]++;
    for (i = 0; i < 6; i++) {
        clear_times[2 + i] += clear_last[i] / 295;
        clear_last[i] = 0;
    }
#endif
    if (end - start > rollback_wait_time)
        rollback_wait_time = end - start;
    looked_page = 0;
    if (frame < newest_frame) {
        u32 first = log_start[(frame + 1) % (ROLLBACK_FRAMES + 2)], at;

        for (at = log_end; at != first; ) {
            const Change *change = ChangeAt(--at);

            if (change->copy)
                CopyLine((u64 *)change->copy, change->before);
        }
        for (at = first; at != log_end; at++) {
            const Change *change = ChangeAt(at);

            if (change->copy && Compare((const void *)change->address, (const void *)change->copy))
                PutLineBack(change->address, (const void *)change->copy);
        }
        log_end = first;
    }
    for (i = 0; i < changed; i++) {
        u32 number = ((u32 *)ChangeAt(ring + i / NUMBERS_IN_CHANGE)->before)[i % NUMBERS_IN_CHANGE];
        u32 at = number % LINES_IN_PAGE * LINE, address, copy;

        number /= LINES_IN_PAGE;
        address = copied_pages[number] * PAGE + at;
        copy = copies[number] + at;
        if (Compare((const void *)address, (const void *)copy))
            PutLineBack(address, (const void *)copy);
    }
    for (i = 0; changed < 0 && i < copy_count; i++) {
        u32 address = copied_pages[i] * PAGE, copy = copies[i];

        for (j = 0; j < PAGE; j += LINE)
            if (Compare((const void *)(address + j), (const void *)(copy + j)))
                PutLineBack(address + j, (const void *)(copy + j));
    }
    PutParticlesBack(frame);
    ForgetNewerDrawn(frame);
    ForgetUses();
    for (i = 0; i < QUEUE_WORDS; i++)
        queue_state[i] = WORD(QUEUE_STATE + 4 * i);
    newest_frame = frame;
}

#ifdef INPUT_ONLINE_LOCAL_TEST
u32 draw_changes[64];
void Rollback_TestDraw(void)
{
    int i, j;

    draw_changes[0] = 0;
    for (i = 0; i < copy_count; i++)
        for (j = 0; j < PAGE; j += LINE) {
            u32 at = copied_pages[i] * PAGE + j;
            if (Compare((void *)at, (void *)(copies[i] + j)) && !HasSomethingNotOurs(at) && draw_changes[0]++ < 60)
                draw_changes[draw_changes[0]] = at;
        }
}
#endif

#endif
