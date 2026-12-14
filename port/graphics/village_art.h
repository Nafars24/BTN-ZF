#ifndef HMBTN_VILLAGE_ART_H
#define HMBTN_VILLAGE_ART_H
#include "village.h"
typedef struct HmbtnVillageArt {
    /* Slots 0/1: area pack and weekday pack. Slots 2..4: story extras (see _ensure). */
    uint8_t *blocks[5];HmbtnImageAtlas *atlases[5];
    HmbtnAnimation animations[5][37];
    unsigned keys[5],next_extra;
} HmbtnVillageArt;
void hmbtn_village_art_close(HmbtnVillageArt *art);
bool hmbtn_village_art_update(HmbtnVillageArt *art,const char *root,unsigned primary,
    const HmbtnFarmClock *clock,char *error,size_t size);
const HmbtnAnimation *hmbtn_village_art_actor(const HmbtnVillageArt *art,unsigned id,const HmbtnImageAtlas **atlas);
/* Make sure villager id (<37) has art loaded, loading the first pack that holds it
 * into a story slot when neither regular slot does. Returns false if no pack has it. */
bool hmbtn_village_art_ensure(HmbtnVillageArt *art,const char *root,unsigned id,char *error,size_t size);
#endif
