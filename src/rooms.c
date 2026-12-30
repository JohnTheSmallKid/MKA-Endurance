#include "game.h"
#include "language.h"

#define ROOMS                   5
#define CompareWords            ((int (*)(const char *, const char *))0x001DEB10)

static const char names[] =
    "1. ANY KOMBAT\0" "2. NO KREATED FIGHTERS\0" "3. KREATED FIGHTERS ONLY\0" "4. MOTOR KOMBAT ONLY\0" "5. TOURNAMENT\0"
    "1. KOMBATE LIBRE\0" "2. SIN LUCHADORES KREADOS\0" "3. LUCHADORES KREADOS\0" "4. SOLO MOTORIZADO\0" "5. TORNEO\0"
    "1. JEDER KOMBAT\0" "2. OHNE EIGENE K\304MPFER\0" "3. NUR EIGENE K\304MPFER\0" "4. NUR MOTOR KOMBAT\0" "5. TURNIER\0"
    "1. KOMBAT LIBRE\0" "2. SANS PERSOS KR\311\311S\0" "3. PERSOS KR\311\311S SEULS\0" "4. MOTEUR KOMBAT SEUL\0" "5. TOURNOI\0"
    "1. KOMBAT LIBERO\0" "2. NO GUERRIERI KREATI\0" "3. SOLO GUERRIERI KREATI\0" "4. SOLO KOMBAT MOTORI\0" "5. TORNEO\0"
    "1. KOMBATE LIVRE\0" "2. SEM LUTADORES KRIADOS\0" "3. LUTADORES KRIADOS\0" "4. S\323 MOTOR KOMBAT\0" "5. TORNEIO";

static const char *Nth(int n)
{
    const char *name = names;
    while (n-- > 0)
        while (*name++)
            ;
    return name;
}

const char *Rooms_Name(const char *name)
{
    int room = name ? name[0] - '1' : -1;
    if (room < 0 || room >= ROOMS || CompareWords(name, Nth(room)))
        return name;
    return Nth(Language_Texts * ROOMS + room);
}
