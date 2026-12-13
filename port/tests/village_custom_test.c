#include "village.h"
#include "village_talk.h"
#include <stdio.h>
#include <string.h>
#define CHECK(x) do { if(!(x)) { fprintf(stderr,"Custom villager line %d: %s\n",__LINE__,#x);return 1; } } while(0)
/* Claire is the first custom resident (slot 37): the original tables stop at 36,
 * so every path that indexes them must stay inside the original range. */
int main(void)
{
    CHECK(HMBTN_ORIGINAL_VILLAGERS==37 && HMBTN_CLAIRE==37 && HMBTN_VILLAGERS==38);
    CHECK(HMBTN_VILLAGE_FLAGS==38*32 && HMBTN_FLAG_CLAIRE_AFFECTION_1500==37*32);

    /* Exactly the five original candidates plus Claire. */
    unsigned brides=0;
    for(unsigned id=0;id<HMBTN_VILLAGERS+8;++id) {
        const bool expected=id==3 || id==7 || id==9 || id==14 || id==20 || id==HMBTN_CLAIRE;
        CHECK(hmbtn_villager_is_bride(id)==expected);
        brides+=expected;
    }
    CHECK(brides==6);

    HmbtnVillage v;hmbtn_village_init(&v,NULL,0);
    /* Candidates start at zero affection; everyone else at friendship 50. */
    for(unsigned id=0;id<HMBTN_VILLAGERS;++id)
        CHECK(v.people[id].friendship==(hmbtn_villager_is_bride(id) ? 0u : 50u));
    CHECK(v.people[HMBTN_CLAIRE].location==54);

    /* Her route has no original history: reset must succeed without reading tables. */
    char error[128]="";
    CHECK(hmbtn_village_reset_schedule(&v,HMBTN_CLAIRE,error,sizeof error));
    CHECK(!v.people[HMBTN_CLAIRE].placed && !v.people[HMBTN_CLAIRE].actor.visible);
    for(unsigned i=0;i<30;++i) CHECK(v.people[HMBTN_CLAIRE].schedule[i][3]==54);
    CHECK(!hmbtn_village_reset_schedule(&v,HMBTN_VILLAGERS,error,sizeof error));

    /* The original dialogue ranges do not cover her. */
    uint32_t offset=0;size_t size=0;
    CHECK(!hmbtn_village_talk_range(HMBTN_CLAIRE,&offset,&size));
    CHECK(!hmbtn_village_talk_range(HMBTN_VILLAGERS,&offset,&size));

    /* Custom flags: readable, writable, and bounded. */
    CHECK(!hmbtn_village_flag(&v,HMBTN_FLAG_CLAIRE_AFFECTION_1500));
    CHECK(hmbtn_village_flag_set(&v,HMBTN_FLAG_CLAIRE_AFFECTION_1500,true));
    CHECK(hmbtn_village_flag(&v,HMBTN_FLAG_CLAIRE_AFFECTION_1500));
    CHECK(!hmbtn_village_flag(&v,HMBTN_VILLAGE_FLAGS));
    CHECK(!hmbtn_village_flag_set(&v,HMBTN_VILLAGE_FLAGS,true));

    /* Daily affection: +200 per gain, sticky flag only when strictly above 1500,
     * and no original candidate flag is touched by her progress. */
    HmbtnFarmClock c={0,0,2,2,6,0,0};
    for(unsigned id=0;id<HMBTN_VILLAGERS;++id)
        v.people[id].talk_flags=HMBTN_VILLAGER_TALKED_TODAY|0x10;
    memset(v.flags,0,sizeof v.flags);
    v.people[HMBTN_CLAIRE].affection=1300;
    v.people[HMBTN_CLAIRE].talk_flags|=HMBTN_VILLAGER_DAILY_GAIN;
    hmbtn_village_clock(&v,&c,HMBTN_CLOCK_DAY,0,false);
    CHECK(v.people[HMBTN_CLAIRE].affection==1500 && !v.flags[HMBTN_FLAG_CLAIRE_AFFECTION_1500]);
    CHECK(v.people[HMBTN_CLAIRE].friendship==0);
    v.people[HMBTN_CLAIRE].talk_flags=HMBTN_VILLAGER_TALKED_TODAY|HMBTN_VILLAGER_DAILY_GAIN|0x10;
    hmbtn_village_clock(&v,&c,HMBTN_CLOCK_DAY,0,false);
    CHECK(v.people[HMBTN_CLAIRE].affection==1700 && v.flags[HMBTN_FLAG_CLAIRE_AFFECTION_1500]);
    for(unsigned i=0;i<5;++i) CHECK(!v.flags[0xE0+i]);
    CHECK(v.people[HMBTN_CLAIRE].talk_flags==0x10);
    return 0;
}
