#ifndef HMBTN_WORLD_PROPS_H
#define HMBTN_WORLD_PROPS_H
#include <stdbool.h>
#include <stdint.h>
/* Back To Nature Reborn: extra things placed in the original maps (flower beds, benches, Claire's
 * house lot...). They are drawn as sprites and can block walking. Listed in
 * assets/custom_props/<set>/props.txt:
 *   prop <image.png> <area> <x> <z> <radius> [seasons SPFW letters] [from Y S D] [until Y S D] [y N]
 * radius 0 = decoration only (walk through). Dates: year (1..), season (0..3), day (1..30). */
enum { HMBTN_WORLD_PROPS_MAX = 256 };
typedef struct HmbtnWorldProp {
    char image[48];
    unsigned area;
    int32_t x,y,z,radius;
    unsigned seasons;      /* bit per season, 15 = all */
    int from,until;        /* absolute day index, -1 = no limit; "until" is exclusive */
    bool door_only;        /* keyword "door": only drawn while a custom-area door is opening */
} HmbtnWorldProp;
unsigned hmbtn_world_props_parse(const char *text,HmbtnWorldProp *out,unsigned capacity);
/* Replaces the active list (copied). */
void hmbtn_world_props_set(const HmbtnWorldProp *props,unsigned count);
unsigned hmbtn_world_props_count(void);
const HmbtnWorldProp *hmbtn_world_props_get(unsigned index);
unsigned hmbtn_world_props_day_index(unsigned year,unsigned season,unsigned day /* 0-based */);
void hmbtn_world_props_set_door_open(bool open);
bool hmbtn_world_props_door_open(void);
bool hmbtn_world_prop_active(const HmbtnWorldProp *prop,unsigned year,unsigned season,unsigned day /* 0-based */);
bool hmbtn_world_props_blocked(unsigned area,const int32_t to[3],unsigned year,unsigned season,unsigned day);
/* Host loader: reads assets/custom_props/<set>/props.txt and the PNGs it names. Returns props loaded. */
unsigned hmbtn_world_props_load(const char *extra_root,const char *set);
#endif
