#ifndef HMBTN_CUSTOM_AREA_H
#define HMBTN_CUSTOM_AREA_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
/* Back To Nature Reborn: areas that do not exist in the original game.
 * An area is a painted backdrop (one picture per time of day, all with the same composition),
 * a walk mask and a few points, described by area.txt in assets/custom_areas/<name>/.
 * Coordinates are backdrop pixels (HMBTN_AREA_W x HMBTN_AREA_H); the low-resolution frame
 * is one third of that, so characters keep the original look while the world is HD. */
/* World props with this area number are placed in the custom area (x, z = backdrop pixels). */
enum { HMBTN_CUSTOM_AREA_PROP_ID = 240 };
enum { HMBTN_AREA_W = 960, HMBTN_AREA_H = 720, HMBTN_AREA_TIMES = 4 };
enum { HMBTN_AREA_DAWN, HMBTN_AREA_DAY, HMBTN_AREA_DUSK, HMBTN_AREA_NIGHT };
enum { HMBTN_MASK_BLOCKED = 0, HMBTN_MASK_WALK = 128, HMBTN_MASK_EXIT = 255 };
static inline int hmbtn_area_w_(int w) { return w>0 ? w : 960; }
static inline int hmbtn_area_h_(int h) { return h>0 ? h : 720; }
typedef struct HmbtnCustomArea {
    char name[32];
    char file[HMBTN_AREA_TIMES][64];   /* backdrop file per time of day */
    char mask_file[64],foreground_file[64],occlude_file[64],occsort_file[64];int occsort_scale;
    int spawn_x,spawn_y,speed,player_scale; /* player_scale: percent of the normal sprite size */
    int width,height;                   /* backdrop size in pixels (default 960x720); larger areas scroll */
    int entrance_area,entrance_x,entrance_z,entrance_radius;
    int return_x,return_z,return_facing;
    int prop_area;                      /* world props with this area id belong to this area (default 240) */
    char parent[32];int parent_x,parent_y; /* leaving through the exit zone goes to this custom area (backdrop pixels) */
    char dooropen_file[64],doorleaf_file[64];uint8_t *dooropen,*doorleaf;int doorleaf_hinge,doorleaf_w;bool doorleaf_left; /* doorleaf: the closed door cut out, squeezed towards its hinge while the door swings */
     /* full-size RGBA drawn over the picture while the door is open */
    struct { int x,y;char target[32];int tx,ty,radius; } gate[4];int gate_count; /* exit zones that lead to a neighbouring area (nearest one wins; radius>0: only when the player is that close, otherwise the normal parent exit applies) */
    struct { int x,y; } marker[4];int marker_count; /* bouncing arrow over a spot (backdrop pixels, the tip points at x,y) */
    struct { int x,y,radius;char text[160]; } interact[12];int interact_count; /* furniture: X nearby shows a line of text ('|' = new line) */
    char door_target[32];int door_x,door_y,door_radius; /* the ACTIVE door (see doors[]): walking into this spot enters another custom area */
    struct { int x,y,radius;char target[32];char open_file[64],leaf_file[64];int hinge;uint8_t *open,*leaf;int leaf_w;bool left; } doors[3];int door_count; /* every door of the area; dooropen/doorleaf lines apply to the next door line */
    /* filled by the host loader */
    uint8_t *rgba[HMBTN_AREA_TIMES];    /* HMBTN_AREA_W*HMBTN_AREA_H*4, NULL if the file is absent */
    uint8_t *foreground;                /* optional, same size, drawn over characters */
    uint8_t *occsort;                   /* optional grey mask: value*4 = feet y; furniture is drawn over the player only while his feet are above that line */
    uint8_t *occlude;                   /* optional grey mask, same size: where >0 the backdrop is drawn again over characters (things the player walks behind) */
    uint8_t *mask;                      /* HMBTN_AREA_W*HMBTN_AREA_H */
} HmbtnCustomArea;
/* Makes doors[i] the active door (door_x/y/radius/target and the swing images). */
void hmbtn_custom_area_select_door(HmbtnCustomArea *area,int i);
bool hmbtn_custom_area_parse(const char *text,HmbtnCustomArea *area);
void hmbtn_custom_area_free(HmbtnCustomArea *area);
/* Loads assets/custom_areas/<name> from the first root that has it. */
bool hmbtn_custom_area_load(const char *const *roots,unsigned root_count,const char *name,HmbtnCustomArea *area);
/* True when an area folder with this name can be found (used to tell a finished gate from one that is still closed). */
bool hmbtn_custom_area_exists(const char *extra_root,const char *name);
bool hmbtn_custom_area_load_default(const char *extra_root,const char *name,HmbtnCustomArea *area);
/* Moves one tick with the pad (HMBTN_PAD_* bits). Returns true when the position changed;
 * facing follows the pad (down 0, left 1, up 2, right 3). *exit is set on the exit zone. */
bool hmbtn_custom_area_step(const HmbtnCustomArea *area,int *x,int *y,uint32_t held,unsigned *facing,bool *exit);
/* Weights of the four backdrops (dawn, day, dusk, night) for a clock time; they sum to 1. */
void hmbtn_custom_area_weights(unsigned hour,unsigned minute,float weights[HMBTN_AREA_TIMES]);
/* base = weighted mix of the backdrops (all present ones), RGBA, HMBTN_AREA_W*HMBTN_AREA_H*4. */
/* Same blend, but only for the window (x0,y0,w,h) of the picture, written tightly packed into out (w*h*4). Cheap enough to run every frame. */
void hmbtn_custom_area_blend_window(const HmbtnCustomArea *area,const float weights[HMBTN_AREA_TIMES],uint8_t *out,int x0,int y0,int w,int h);
void hmbtn_custom_area_blend(const HmbtnCustomArea *area,const float weights[HMBTN_AREA_TIMES],uint8_t *out);
bool hmbtn_custom_area_at_entrance(const HmbtnCustomArea *area,unsigned game_area,int x,int z);
#endif
