#ifndef HMBTN_CUSTOM_SPRITES_H
#define HMBTN_CUSTOM_SPRITES_H
#include <stddef.h>
#include <stdint.h>
/* Original PNG art for custom or reskinned residents. Each character is a folder
 * under custom/ with a manifest.txt. Nothing here comes from a disc. */
typedef struct HmbtnCustomImage {
    int width,height;
    int anchor_x,anchor_y; /* Feet position inside the image. */
    const uint8_t *rgba;
} HmbtnCustomImage;
/* Loads every custom/<name>/manifest.txt found next to the executable, in
 * ../assets/custom, ./assets/custom or <root>. Safe to call repeatedly. Returns characters loaded. */
unsigned hmbtn_custom_sprites_load(const char *extra_root);
/* NULL when the villager has no custom art or the original art is selected. */
const HmbtnCustomImage *hmbtn_custom_sprite(unsigned villager,unsigned facing,unsigned animation,unsigned frame);
/* original -> variant 1 -> variant 2 ... -> original. Writes a label; returns the mode. */
unsigned hmbtn_custom_sprites_cycle(char *label,size_t size);
/* Alpha-blends into a 320x240 style RGBA buffer with the feet at (x,y). */
void hmbtn_custom_image_draw(const HmbtnCustomImage *image,int x,int y,uint8_t *rgba,unsigned width,unsigned height);
/* Testing: free everything and forget the mode. */
void hmbtn_custom_sprites_reset(void);
#endif
