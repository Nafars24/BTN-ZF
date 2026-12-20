#ifndef HMBTN_SCENE_PREVIEW_H
#define HMBTN_SCENE_PREVIEW_H

#include <SDL3/SDL.h>
#include "new_game.h"
#include "farm_clock.h"
#include "services.h"

typedef struct HmbtnScenePreview HmbtnScenePreview;
bool hmbtn_scene_preview_preferences(HmbtnScenePreview *,bool paused,unsigned volume,bool smooth);
const struct HmbtnSession *hmbtn_scene_preview_state(const HmbtnScenePreview *);
/* Map-making aid (F7): area id and the player's position and facing as text. */
void hmbtn_scene_preview_describe_position(const HmbtnScenePreview *,char *text,size_t size);
void hmbtn_scene_preview_adopt_history(HmbtnScenePreview *,const char *loaded_path);
bool hmbtn_scene_preview_save_history(HmbtnScenePreview *,const char *root,const char *slot,char *error,size_t size);
HmbtnScenePreview *hmbtn_scene_preview_create(SDL_Renderer *renderer,
    const char *data_root, char *error, size_t error_size);
HmbtnScenePreview *hmbtn_scene_intro_create(SDL_Renderer *renderer,
    const char *data_root, char *error, size_t error_size);
HmbtnScenePreview *hmbtn_scene_childhood_create(SDL_Renderer *renderer,
    const char *data_root, char *error, size_t error_size);
HmbtnScenePreview *hmbtn_scene_house_create(SDL_Renderer *renderer,
    const char *data_root, char *error, size_t error_size);
HmbtnScenePreview *hmbtn_scene_area_create(SDL_Renderer *renderer,
    const char *data_root,unsigned area,char *error,size_t error_size);
HmbtnScenePreview *hmbtn_scene_area_create_at(SDL_Renderer *renderer,
    const char *data_root,unsigned area,const HmbtnFarmClock *clock,char *error,size_t error_size);
/* --custom-area NAME: enter that custom area as soon as the player has control (NULL = normal game). */
void hmbtn_scene_set_start_area(const char *name);
HmbtnScenePreview *hmbtn_scene_debug_create(SDL_Renderer *renderer,
    const char *data_root,const HmbtnFarmClock *clock,char *error,size_t error_size);
HmbtnScenePreview *hmbtn_scene_debug_money_create(SDL_Renderer *renderer,
    const char *data_root,unsigned area,const HmbtnFarmClock *clock,char *error,size_t error_size);
/* Development fixture only; preserves the RNG and does not advance a day. */
bool hmbtn_scene_preview_set_weather(HmbtnScenePreview *,unsigned today,unsigned tomorrow);
/* Native persistence: candidate creation leaves the existing scene untouched.
 * Save requests are taken between ticks; true means requested, not I/O success. */
HmbtnScenePreview *hmbtn_scene_saved_create(SDL_Renderer *,const char *data_root,
    const char *save_path,char *error,size_t error_size);
bool hmbtn_scene_preview_save(HmbtnScenePreview *,const char *path,char *,size_t);
bool hmbtn_scene_preview_save_pending(HmbtnScenePreview *);
bool hmbtn_scene_preview_take_save_request(HmbtnScenePreview *);
bool hmbtn_scene_preview_load_pending(const HmbtnScenePreview *);
void hmbtn_scene_preview_ack_load(HmbtnScenePreview *);
bool hmbtn_scene_preview_take_rumble(HmbtnScenePreview *scene);
/* Writes every original animation of the player and Thomas as PNG strips into dir (local use only). */
bool hmbtn_scene_dump_sprites(HmbtnScenePreview *scene,const char *dir,char *error,size_t error_size);
/* Renders the whole terrain of the scene's area into dir/area_N.png and area_N.txt (local use only). */
bool hmbtn_scene_dump_map(HmbtnScenePreview *scene,const char *dir,unsigned area,char *error,size_t error_size);
void hmbtn_scene_intro_registration(HmbtnScenePreview *scene, const HmbtnRegistration *registration);
void hmbtn_scene_preview_destroy(HmbtnScenePreview *scene);
/* Exactly one logical tick, independent of whether a frame is drawn. */
bool hmbtn_scene_preview_tick(HmbtnScenePreview *scene,HmbtnLogicalInput input,char *error,size_t error_size);
/* Presentation/cache only; never consumes input or advances gameplay. */
bool hmbtn_scene_preview_draw(HmbtnScenePreview *scene,SDL_Renderer *renderer,char *error,size_t error_size);
/* Host audio service, independent of simulation/presentation frequency. */
bool hmbtn_scene_preview_pump_audio(HmbtnScenePreview *,char *,size_t);

#endif
