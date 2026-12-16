#ifndef HMBTN_HD_LAYER_H
#define HMBTN_HD_LAYER_H
#include <stdint.h>
#include "model_render.h"
/* Back To Nature Reborn: 3x output with an HD character layer.
 * The 320x240 frame is rendered exactly as before; custom sprites that carry an HD
 * version were only marked in it (alpha 254). The output is the frame enlarged 3x with
 * the HD sprites drawn on top wherever the marker survived, so walls, trees and
 * interface boxes that were drawn later still hide them. Colour grading (daylight,
 * fades) is measured from the frame and applied to the HD pixels. */
enum { HMBTN_HD_SCALE = 3, HMBTN_HD_WIDTH = 320 * HMBTN_HD_SCALE, HMBTN_HD_HEIGHT = 240 * HMBTN_HD_SCALE };
void hmbtn_hd_compose(const uint8_t *frame,const HmbtnHdMark *marks,unsigned count,uint8_t *out);
/* Same, but frame pixels with alpha 0 (never drawn) show the 960x720 RGBA picture `base`. */
void hmbtn_hd_compose_base(const uint8_t *frame,const HmbtnHdMark *marks,unsigned count,const uint8_t *base,uint8_t *out);
#endif
