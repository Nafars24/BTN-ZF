#ifndef HMBTN_NPC_PATH_H
#define HMBTN_NPC_PATH_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
/* Back To Nature Reborn: walking routes for characters in custom areas. The walk mask (values
 * >=128 walkable) is searched on an 8 pixel grid with 8 directions; the start and the goal are
 * moved to the nearest walkable cell first, so a rough coordinate is enough. */
enum { HMBTN_NPC_PATH_MAX = 1024, HMBTN_NPC_CELL = 8 };
typedef struct HmbtnNpcPath { int16_t point[HMBTN_NPC_PATH_MAX][2];unsigned count; } HmbtnNpcPath;
/* mask NULL: a straight line. Returns false when no route exists (path then holds just the goal). */
bool hmbtn_npc_path_find(const uint8_t *mask,int width,int height,int sx,int sy,int gx,int gy,HmbtnNpcPath *path);
#endif
