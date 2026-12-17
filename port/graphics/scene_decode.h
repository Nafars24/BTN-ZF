#ifndef HMBTN_SCENE_DECODE_H
#define HMBTN_SCENE_DECODE_H
#include "model_render.h"

enum { HMBTN_SCENE_MODELS = 15, HMBTN_SCENE_INSTANCES = HMBTN_SCENE_MODELS+2 };
typedef struct HmbtnSceneData {
    HmbtnModel terrain, models[HMBTN_SCENE_MODELS];
    HmbtnModel extra; /* Reborn: optional added geometry (static storage, see scene_decode.c). */
    uint16_t flags[HMBTN_SCENE_MODELS], angle[HMBTN_SCENE_MODELS][3];
    int16_t spin[HMBTN_SCENE_MODELS][3];
    int32_t position[HMBTN_SCENE_MODELS][3];
    uint32_t primitive_capacity;
} HmbtnSceneData;

/* Immutable section bytes remain owned by the caller. Morphs draw their output
 * topology with validated source keys; step zero selects the first key. */
bool hmbtn_scene_data_open(HmbtnSceneData *scene, const uint8_t *bytes, size_t size,
    char *error, size_t error_size);
void hmbtn_scene_data_tick(HmbtnSceneData *scene);
unsigned hmbtn_scene_data_instances(const HmbtnSceneData *scene,
    HmbtnModelInstance instances[HMBTN_SCENE_INSTANCES]);
/* Reborn: adds the stone road branch that leads to Claire's lot in area 48.
 * Needs a road tile of the area as template; returns false when none is found. */
bool hmbtn_scene_data_add_road(HmbtnSceneData *scene);
#endif
