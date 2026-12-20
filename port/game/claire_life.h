#ifndef HMBTN_CLAIRE_LIFE_H
#define HMBTN_CLAIRE_LIFE_H
/* Back To Nature Reborn: Claire's daily life. Where she is at a given time (asleep in her bed,
 * cooking, tending the garden, away in the village...), how she walks between places inside the
 * custom areas, and what she says when spoken to. The schedule is plain data (see docs/CLAIRE_LIFE.md). */
#include <stdbool.h>
#include <stdint.h>
#include "npc_path.h"

typedef enum HmbtnClaireWhere { HMBTN_CLAIRE_AWAY, HMBTN_CLAIRE_GARDEN, HMBTN_CLAIRE_HOUSE } HmbtnClaireWhere;
typedef enum HmbtnClaireSpot {
    HMBTN_SPOT_BED, HMBTN_SPOT_KITCHEN, HMBTN_SPOT_TABLE, HMBTN_SPOT_BOOKS,         /* inside the house */
    HMBTN_SPOT_DOORSTEP, HMBTN_SPOT_MAILBOX, HMBTN_SPOT_FLOWERS, HMBTN_SPOT_ROAD,   /* the garden */
    HMBTN_SPOT_INN, HMBTN_SPOT_BEACH, HMBTN_SPOT_VILLAGE,                           /* away from home */
    HMBTN_SPOT_COUNT
} HmbtnClaireSpot;
typedef struct HmbtnClaireStop {
    HmbtnClaireWhere where;HmbtnClaireSpot spot;
    int x,y;unsigned facing;bool lying;
    unsigned start;     /* minute of the day this stop began */
} HmbtnClaireStop;
/* weekday 0..6 (0 = Sunday), minute_of_day 0..1439, rainy: rain/storm/snow/blizzard keep her home.
 * prev is the stop before cur (the previous day's last stop at the start of the day). */
void hmbtn_claire_stop(unsigned weekday,unsigned minute_of_day,bool rainy,HmbtnClaireStop *cur,HmbtnClaireStop *prev);
const char *hmbtn_claire_spot_name(HmbtnClaireSpot spot);
/* The front door: open only while she is home and between 07:30 and 19:00. */
bool hmbtn_claire_house_open(unsigned minute_of_day,const HmbtnClaireStop *cur);
const char *hmbtn_claire_locked_text(unsigned minute_of_day);
/* Number of stops in a schedule (0 normal day, 1 rainy day) and one of them, for tests and docs. */
unsigned hmbtn_claire_schedule_size(unsigned which);
bool hmbtn_claire_schedule_stop(unsigned which,unsigned index,HmbtnClaireStop *out);

/* Dialogue. affection is her 0..65535 affection; first_today is true for the first talk of the day.
 * Returns plain ASCII for hmbtn_story_encode (wraps and pages itself). The text lives in a static buffer. */
const char *hmbtn_claire_talk(const HmbtnClaireStop *cur,unsigned hour,unsigned weekday,bool rainy,unsigned affection,bool married,bool first_today,unsigned seed);
bool hmbtn_claire_asleep(const HmbtnClaireStop *cur);

/* Walking Claire. One instance; the scene calls tick every frame while a custom area is shown. */
typedef struct HmbtnClaireNpc {
    bool present,leaving;
    int x,y;float fx,fy;unsigned facing,anim,frame,clock;
    HmbtnNpcPath path;unsigned path_i;
    unsigned key;bool key_valid;
    bool talking;
} HmbtnClaireNpc;
void hmbtn_claire_npc_reset(HmbtnClaireNpc *n);
/* The player just entered an area (or the day changed): put Claire where she would be now. */
void hmbtn_claire_npc_arrive(HmbtnClaireNpc *n,HmbtnClaireWhere area,const uint8_t *mask,int w,int h,
    const HmbtnClaireStop *cur,const HmbtnClaireStop *prev,unsigned minute_of_day);
void hmbtn_claire_npc_tick(HmbtnClaireNpc *n,HmbtnClaireWhere area,const uint8_t *mask,int w,int h,
    const HmbtnClaireStop *cur,const HmbtnClaireStop *prev);
/* Where she comes in from or leaves to, per area and destination. */
void hmbtn_claire_gate(HmbtnClaireWhere area,HmbtnClaireWhere other,int *x,int *y);
#endif
