#ifdef INPUT_ONLINE

typedef unsigned char u8;
typedef unsigned int u32;

#define UNIT                64
#define UNITS               256

#define HeapAllocate        ((void *(*)(u32 heap, u32 size, int kind, int a, int b, int c))0x00429D20)
#define HeapFree            ((void (*)(void *memory, int a, int b))0x004293F0)
#define AllocateConnection  ((void *(*)(u32 size))0x003117F0)

static u8 memory[UNITS * UNIT] __attribute__((aligned(UNIT)));
static u8 in_use[UNITS];
unsigned int network_memory_full;

static void *Take(u32 size)
{
    u32 needed = (size + UNIT - 1) / UNIT, i, free = 0;

    if (!needed || needed > 254)
        return 0;
    for (i = 0; i < UNITS; i++) {
        free = in_use[i] ? 0 : free + 1;
        if (free == needed) {
            u32 first = i + 1 - needed;

            in_use[first] = needed;
            for (i = first + 1; i < first + needed; i++)
                in_use[i] = 255;
            return memory + first * UNIT;
        }
    }
    network_memory_full++;
    return 0;
}

void *Network_Allocate(u32 heap, u32 size, int kind, int a, int b, int c)
{
    void *taken = Take(size);

    return taken ? taken : HeapAllocate(heap, size, kind, a, b, c);
}

void *Network_AllocateConnection(u32 size)
{
    void *taken = Take(size);

    return taken ? taken : AllocateConnection(size);
}

void Network_Free(void *block, int a, int b)
{
    u32 first = (u32)((u8 *)block - memory) / UNIT, i, units;

    if ((u8 *)block < memory || (u8 *)block >= memory + sizeof(memory)) {
        HeapFree(block, a, b);
        return;
    }
    units = in_use[first];
    if (units == 255)
        return;
    for (i = first; i < first + units; i++)
        in_use[i] = 0;
}

#endif
