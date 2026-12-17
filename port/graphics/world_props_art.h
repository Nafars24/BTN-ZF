#ifndef HMBTN_WORLD_PROPS_ART_H
#define HMBTN_WORLD_PROPS_ART_H
#include "custom_sprites.h"
/* Image of prop `index` (same order as hmbtn_world_props_get), or NULL. Drawn like a custom sprite:
 * a 320x240 low-resolution picture with an HD layer (3x) from the original PNG. */
const HmbtnCustomImage *hmbtn_world_prop_image(unsigned index);
#endif
