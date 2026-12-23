/* Farm scenery, arrival and the first childhood events. Geometry-only mode
 * keeps its diagnostic camera; New Game follows the original scripts.
 * Source: farm_load.c/farm_section_table.h, scene_view.c and event_script.c. */
#if defined(__GNUC__) || defined(__clang__)
/* HmbtnWorldSprite's optional trailing custom-art pointer is zero for original art. */
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif
#include "custom_sprites.h"
#include "economy.h"
#include "scene_preview.h"
#include "save_file.h"
#include "save_library.h"
#include "session.h"
#include "runtime.h"
#include "scene_inspection.h"
#include "scene_slots.h"
#include "exploration.h"
#include "model_render.h"
#include "scene_decode.h"
#include "psx_data.h"
#include "resource_file.h"
#include "text_resources.h"
#include "action_resources.h"
#include "event_resources.h"
#include "service_resources.h"
#include "service_audio.h"
#include "pad_buttons.h"
#include "farm_intro.h"
#include "farm_visit.h"
#include "event_item.h"
#include "farm_clock.h"
#include "world_map.h"
#include "village_art.h"
#include "hd_layer.h"
#include "../game/custom_area.h"
#include "../game/world_props.h"
#include "../game/claire_life.h"
#include "../game/village.h"
#include "world_props_art.h"
#include "village_talk.h"
#include "house_control.h"
#include "farm_action.h"
#include "fishing.h"
#include "field_effects.h"
#include "farm_carry.h"
#include "farm_feed.h"
#include "farm_gather.h"
#include "estate_art.h"
#include "poultry_art.h"
#include "dog_art.h"
#include "horse_art.h"
#include "livestock_art.h"
#include "feed_shop_ui.h"
#include "mine_ui.h"
#include "farm_menu_ui.h"
#include "house_sleep.h"
#include "house_ui.h"
#include "new_game_ui.h"
#include "title_audio.h"
#include "xa_stream.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "field_layouts.inc"
#include "scene_sections.inc"

enum { FRAME_BYTES = 320 * 240 * 4 };

struct HmbtnScenePreview {
    HmbtnSession *session;
    uint8_t *section, *pixels;
    HmbtnImageAtlas *atlas;
    HmbtnSceneSlots image_slots;
    HmbtnSceneData scene;
    HmbtnModelRenderer *geometry;
    SDL_Texture *texture,*texture_hd;
    uint8_t *hd_pixels;
    bool hd_active;
    HmbtnCustomArea carea;bool carea_tried,carea_loaded,carea_active,carea_armed,carea_started;
    int carea_x,carea_y;unsigned carea_facing;HmbtnAnimationPlayer carea_sprite;
    uint8_t *carea_base,*carea_view;size_t carea_base_cap;int carea_key;int carea_trans,carea_trans_t;char carea_trans_target[32];float carea_fade,carea_door;int carea_pre,carea_post;HmbtnClaireNpc claire;int carea_talk;unsigned wface; /* 0 none, else 1+facing while Claire chats in the village */unsigned carea_talks;int carea_walk_x,carea_walk_y;int carea_ret_x,carea_ret_z,carea_ret_facing;
    int32_t centre_x, centre_z;
    bool dirty;
    bool opening,restoring; /* Resource restoration must not run area-entry rules. */
    char *data_root;
    uint8_t *player_block, *event_block;
    HmbtnImageAtlas *player_atlas, *mayor_atlas;
    HmbtnAnimation player_animation, actor_animation[HMBTN_VILLAGERS];
    HmbtnAnimation event_player_animation;
    HmbtnAnimation event_prop_animation;
    HmbtnHouseUI *house_ui;
    unsigned tv_frame;
    unsigned fire_frame,fire_ticks;
    uint8_t tv_sectors[0x1800];
    HmbtnNewGameUI *ui;
    HmbtnTitleAudio audio;
    HmbtnXAStream xa;
    uint8_t *field_block;
    HmbtnImageAtlas *field_atlas;
    HmbtnAnimation field_art[7];
    unsigned field_layout;
    uint64_t watering_voice;
    HmbtnEstateArt estate_art;
    HmbtnPoultryArt poultry_art;
    HmbtnDogArt dog_art;
    HmbtnHorseArt horse_art;
    HmbtnLivestockArt livestock_art;
    uint8_t *feed_block;
    HmbtnImageAtlas *feed_atlas;
    HmbtnAnimation feed_art[2];
    HmbtnVillageArt village_art;
    uint8_t *schedule_block;
    HmbtnFarmMenuUI *menu_ui;
    uint8_t *action_block;
    HmbtnImageAtlas *action_atlas;
    HmbtnAnimation action_animation;
};

static void reset_camera(HmbtnScenePreview *s)
{
    /* Development viewpoint near the farmhouse, not the event 0x74 camera. */
    s->centre_x = -4800;
    s->centre_z = 3200;
    s->dirty = true;
}

/* The current host is immediate. A claimed request may instead be completed
 * later by an injected provider; polling never dispatches it twice. */
static const HmbtnServiceResult *service_resource(HmbtnScenePreview *s,HmbtnServiceKind kind,
    unsigned id,unsigned bank,char *error,size_t size)
{
    if(!hmbtn_service_begin(&s->session->services,HMBTN_SERVICE_RESOURCE,(HmbtnServiceRequest){kind,id,bank,0,0})) {
        snprintf(error,size,"Conflicting resource service request");return NULL;
    }
    hmbtn_resource_service(s->data_root,&s->session->services);
    const HmbtnServiceResult *r=hmbtn_service_poll(&s->session->services,HMBTN_SERVICE_RESOURCE);
    if(r->status==HMBTN_SERVICE_FAILED || r->status==HMBTN_SERVICE_CANCELLED) {
        snprintf(error,size,"%s",r->error[0] ? r->error : "Resource request cancelled");return NULL;
    }
    return r;
}
static bool service_read(HmbtnScenePreview *s,HmbtnServiceKind kind,unsigned id,unsigned bank,
    uint8_t *data,size_t bytes,uint32_t *value,char *error,size_t size)
{
    const HmbtnServiceResult *r=service_resource(s,kind,id,bank,error,size);
    if(!r) return false;
    if(r->status!=HMBTN_SERVICE_DONE) { snprintf(error,size,"Resource is pending at synchronous loader");return false; }
    if(!data || r->bytes!=bytes || (kind==HMBTN_SERVICE_ACTION_DATA && (!r->value || r->value>=bytes))) {
        snprintf(error,size,"Resource result has unexpected length");return false;
    }
    memcpy(data,r->data,bytes);if(value) *value=r->value;
    return hmbtn_service_ack(&s->session->services,r->ticket);
}
static const HmbtnServiceResult *service_audio(HmbtnScenePreview *s,HmbtnServiceKind kind,
    unsigned id,char *error,size_t size)
{
    if(!hmbtn_service_begin(&s->session->services,HMBTN_SERVICE_AUDIO,
            (HmbtnServiceRequest){kind,id,0,0,s->session->intro.script.pc})) {
        snprintf(error,size,"Conflicting audio service request");return NULL;
    }
    hmbtn_audio_service(s->data_root,&s->audio,&s->xa,&s->session->services);
    const HmbtnServiceResult *r=hmbtn_service_poll(&s->session->services,HMBTN_SERVICE_AUDIO);
    if(r->status==HMBTN_SERVICE_FAILED || r->status==HMBTN_SERVICE_CANCELLED) {
        snprintf(error,size,"%s",r->error[0] ? r->error : "Audio request cancelled");return NULL;
    }
    return r;
}

void hmbtn_scene_preview_destroy(HmbtnScenePreview *s)
{
    if (!s) return;
    hmbtn_session_destroy(s->session);
    hmbtn_estate_art_close(&s->estate_art);hmbtn_poultry_art_close(&s->poultry_art);hmbtn_dog_art_close(&s->dog_art);hmbtn_horse_art_close(&s->horse_art);hmbtn_livestock_art_close(&s->livestock_art);
    hmbtn_village_art_close(&s->village_art);free(s->schedule_block);
    free(s->feed_block);free(s->feed_atlas);
    SDL_DestroyTexture(s->texture);SDL_DestroyTexture(s->texture_hd);free(s->hd_pixels);hmbtn_custom_area_free(&s->carea);free(s->carea_base);free(s->carea_view);
    hmbtn_model_renderer_destroy(s->geometry);
    hmbtn_xa_stream_close(&s->xa);
    hmbtn_title_audio_close(&s->audio);
    hmbtn_new_game_ui_destroy(s->ui);
    hmbtn_house_ui_destroy(s->house_ui);
    hmbtn_farm_menu_ui_destroy(s->menu_ui);
    SDL_free(s->data_root);
    free(s->player_block); free(s->event_block); free(s->player_atlas); free(s->mayor_atlas);
    free(s->field_block); free(s->field_atlas);
    free(s->action_block); free(s->action_atlas);
    free(s->section); free(s->pixels); free(s->atlas); free(s);
}

static bool load_field(HmbtnScenePreview *s, const char *root, char *error, size_t error_size)
{
    if (s->field_block && s->field_atlas) return true;
    s->field_block = malloc(0xB000); s->field_atlas = malloc(sizeof(*s->field_atlas));
    if (!s->field_block || !s->field_atlas) { snprintf(error,error_size,"Cannot allocate bounded field resources"); return false; }
    if (!hmbtn_resource_read(root,"A_FILE/00_gf.bin",0x385F800,s->field_block,0xB000,error,error_size)
            || !hmbtn_bank_decode(s->field_block+5588,0xB000-5588,s->field_atlas,error,error_size)) return false;
    const unsigned offsets[8] = {0,200,400,632,832,1032,1196,1396};
    for (unsigned i = 0; i < 7; ++i)
        if (!hmbtn_animation_open(&s->field_art[i],s->field_block+offsets[i],
                offsets[i+1]-offsets[i],error,error_size)) return false;
    return true;
}

static bool load_action_bank(HmbtnScenePreview *s,unsigned row,char *error,size_t size)
{
    if(!s->action_block) s->action_block=malloc(HMBTN_ACTION_RESOURCE_BYTES);
    if(!s->action_atlas) s->action_atlas=malloc(sizeof(*s->action_atlas));
    if(!s->action_block || !s->action_atlas) { snprintf(error,size,"Cannot allocate original player action bank");return false; }
    uint32_t animation_bytes=0;
    return service_read(s,HMBTN_SERVICE_ACTION_DATA,row,0,s->action_block,HMBTN_ACTION_RESOURCE_BYTES,&animation_bytes,error,size)
        && hmbtn_animation_open(&s->action_animation,s->action_block,animation_bytes,error,size)
        && hmbtn_bank_decode(s->action_block+animation_bytes,HMBTN_ACTION_RESOURCE_BYTES-animation_bytes,s->action_atlas,error,size);
}
static bool load_area(HmbtnScenePreview *s, const char *root, unsigned area,
    char *error, size_t error_size)
{
    unsigned logical,resource_area;
    if(!hmbtn_world_area_buildings(area,s->session->game.clock.season,s->session->poultry.upgraded,s->session->construction.house_level,s->session->construction.barn_level,s->session->construction.greenhouse,&logical,&resource_area)) {
        if(area==230 || area==231 || area==232) logical=resource_area=area;
        else {
            snprintf(error,error_size,"Area %u is not integrated",area);return false;
        }
    }
    resource_area=hmbtn_makers_scene(&s->session->makers,logical,resource_area);
    area=logical;
    /* Seasonal section packs can leave texture padding used by their model
     * untouched (e.g. summer farm page 8, UV 128,242). Compose the area's base
     * pack before the seasonal upload instead of depending on earlier visits
     * or retaining renderer memory in a save. Keep strict missing-data checks. */
    const unsigned base_area=resource_area>=230 ? resource_area : resource_area-s->session->game.clock.season;
    if(resource_area!=base_area) {
        const uint32_t base=scene_sections[base_area][1];
        const size_t bytes=scene_sections[base_area][2]-base;
        uint8_t *baseline=malloc(bytes);
        if(!baseline) { snprintf(error,error_size,"Cannot allocate base area texture pack");return false; }
        const bool ready=hmbtn_resource_read(root,"A_FILE/00_gf.bin",base,baseline,bytes,error,error_size)
            && hmbtn_bank_apply(baseline,bytes,s->atlas,error,error_size);
        free(baseline);if(!ready) return false;
    }
    if((area==96 || area==112) && !s->feed_block) {
        /* Interior resourceSet 7: estate_code_value selects item sprites 4/7. */
        s->feed_block=malloc(0x2800);s->feed_atlas=malloc(sizeof(*s->feed_atlas));
        if(!s->feed_block || !s->feed_atlas) { snprintf(error,error_size,"Cannot allocate estate feed art");return false; }
        if(!hmbtn_resource_read(root,"A_FILE/00_gf.bin",0x38A7800,s->feed_block,0x2800,error,error_size)
                || !hmbtn_animation_open(&s->feed_art[0],s->feed_block+476,560-476,error,error_size)
                || !hmbtn_animation_open(&s->feed_art[1],s->feed_block+728,812-728,error,error_size)
                || !hmbtn_bank_decode(s->feed_block+1508,0x2800-1508,s->feed_atlas,error,error_size)) return false;
    }
    const uint32_t start=scene_sections[resource_area][0],texture=scene_sections[resource_area][1],end=scene_sections[resource_area][2];
    const size_t size = texture-start, bank_size = end-texture;
    uint8_t *section = malloc(size), *bank = malloc(bank_size);
    HmbtnSceneData scene = {0};
    bool ok = section && bank;
    if (!ok) snprintf(error,error_size,"Cannot allocate bounded scene buffers");
    /* farm_load_season_art is independent of the section's texture upload. */
    const uint32_t seasonal_starts[5]={0x3845800,0x3849800,0x384d000,0x3852800,0x3859000};
    const unsigned seasonal_ani[4]={3604,3608,4748,5012};
    const size_t seasonal_size=seasonal_starts[s->session->game.clock.season+1]-seasonal_starts[s->session->game.clock.season];
    uint8_t *seasonal=ok && s->session->game.clock.season ? malloc(seasonal_size) : NULL;
    if(ok && s->session->game.clock.season && !seasonal) { snprintf(error,error_size,"Cannot allocate seasonal texture pack");ok=false; }
    if(ok && s->session->game.clock.season) {
        ok=hmbtn_resource_read(root,"A_FILE/00_gf.bin",seasonal_starts[s->session->game.clock.season],seasonal,seasonal_size,error,error_size)
            && hmbtn_bank_apply(seasonal+seasonal_ani[s->session->game.clock.season],seasonal_size-seasonal_ani[s->session->game.clock.season],s->atlas,error,error_size);
    }
    free(seasonal);
    if (ok) ok = hmbtn_resource_read(root,"A_FILE/00_gf.bin",start,section,size,error,error_size)
        && hmbtn_resource_read(root,"A_FILE/00_gf.bin",texture,bank,bank_size,error,error_size)
        && hmbtn_scene_data_open(&scene,section,size,error,error_size)
        && (area!=48 || hmbtn_scene_data_add_road(&scene) || true)
        && hmbtn_bank_apply(bank,bank_size,s->atlas,error,error_size);
    HmbtnSceneSlots slots={0};
    if(ok) ok=hmbtn_scene_slots_open(&slots,section,size,s->session->game.weather.today,error,error_size);
    free(bank);
    if (!ok) { free(section); return false; }
    HmbtnModelRenderer *geometry = hmbtn_model_renderer_create(scene.primitive_capacity+(hmbtn_mine_kind(area) ? scene.models[0].primitive_count : 0u));
    if (!geometry) { free(section); snprintf(error,error_size,"Cannot allocate bounded scene ordering"); return false; }
    if(!s->restoring) hmbtn_session_area_begin(s->session,area,s->section ? hmbtn_read_le16(s->section+2) : 0,s->section!=NULL);
    if(s->opening && (area==0 || area==68 || area==72 || area==172 || area==176 || area==204 || area==28)) {
        HmbtnEventResourceRange range;
        if(!hmbtn_event_resource_locate(HMBTN_EVENT_RESOURCE_TRIGGERS,resource_area,&range)
                || range.bytes>sizeof(s->session->trigger_data)
                || !service_read(s,HMBTN_SERVICE_TRIGGER_DATA,resource_area,0,
                    s->session->trigger_data,range.bytes,NULL,error,error_size)
                || !hmbtn_farm_triggers_open(&s->session->triggers,s->session->trigger_data,range.bytes,error,error_size)) {
            hmbtn_model_renderer_destroy(geometry);free(section);return false;
        }
    }
    hmbtn_model_renderer_destroy(s->geometry); free(s->section);
    s->section = section; s->scene = scene;s->image_slots=slots; s->geometry = geometry; s->session->area = area;s->dirty=true;
    s->fire_frame=s->fire_ticks=0;
    if(s->opening && !hmbtn_estate_art_update(&s->estate_art,root,hmbtn_read_le16(section+10),error,error_size)) return false;
    s->session->triggers.field=&s->session->field;s->session->triggers.greenhouse=&s->session->greenhouse;
    s->session->triggers.pond=&s->session->pond;
    s->session->triggers.economy=&s->session->game.economy;
    if(s->opening && (area==0 || area==96) && !hmbtn_livestock_art_load(&s->livestock_art,root,error,error_size)) return false;
    if(s->opening && (area==0 || area==92) && !hmbtn_horse_art_load(&s->horse_art,root,error,error_size)) return false;
    bool hens_here=area==112 || hmbtn_poultry_held_slot(&s->session->poultry)<HMBTN_HENS;
    for(unsigned i=0;i<HMBTN_HENS;++i) hens_here|=s->session->poultry.hens[i].occupied && s->session->poultry.hens[i].area==area;
    if(s->opening && hens_here && !hmbtn_poultry_art_load(&s->poultry_art,root,error,error_size)) return false;
    if(s->opening && (s->session->dog.area==area || s->session->dog.held)
            && !hmbtn_dog_art_load(&s->dog_art,root,error,error_size)) return false;
    if(!s->restoring) hmbtn_session_area_ready(s->session,area,&s->scene);
    else s->session->intro.ground=&s->scene.terrain;
    if(hmbtn_mine_kind(area) && (!hmbtn_mine_bind(&s->session->mine,&s->scene)
            || !hmbtn_mine_retexture(&s->session->mine,s->section+0x2000,s->scene.terrain.size))) {
        snprintf(error,error_size,"Cannot bind original mine cells");return false;
    }
    HmbtnFarmField *field=hmbtn_session_field(s->session);
    if(!field) {
        free(s->field_block);s->field_block=NULL;free(s->field_atlas);s->field_atlas=NULL;
        memset(s->session->field_effects,0,sizeof(s->session->field_effects));
    } else {
        if(!load_field(s,root,error,error_size) || !hmbtn_farm_field_bind(field,&s->scene.terrain)) {
            if(!error[0]) snprintf(error,error_size,"Cannot bind original field quads");
            return false;
        }
        if(!s->restoring) field->season=s->session->game.clock.season;
        if((s->session->control.enabled || s->session->first_visit_started)
                && !hmbtn_farm_field_retexture(field,s->section+(s->scene.terrain.data-s->section),s->scene.terrain.size)) {
            snprintf(error,error_size,"Cannot restore field soil textures");return false;
        }
    }
    printf("Farm geometry loaded: area %u, %u objects, %u primitives; native C renderer.\n",
        area,(unsigned)s->scene.terrain.object_count,(unsigned)s->scene.primitive_capacity);
    return true;
}

/* Takes ownership of a decoded session, including on failure. */
static HmbtnScenePreview *scene_create_with_session(SDL_Renderer *renderer,
    const char *root,bool opening,HmbtnSession *saved,char *error,size_t error_size)
{
    HmbtnScenePreview *s = calloc(1,sizeof(*s));
    if (!s) { hmbtn_session_destroy(saved);goto allocation; }
    /* The first frame is drawn immediately after registration, before any
     * simulation tick. Load gameplay art during the initial area load too. */
    s->restoring=saved!=NULL;s->opening=opening;
    s->session=saved ? saved : hmbtn_session_create(title_layout0_cells,1125);
    s->data_root=SDL_strdup(root);
    if(!s->session || !s->data_root) goto allocation;
    s->menu_ui=hmbtn_farm_menu_ui_create();
    if(!s->menu_ui) goto allocation;
    /* Texture uploads preserve the rest of PS1 VRAM. In particular, seasonal
     * packs can leave padding from earlier sections outside their rectangles. */
    s->pixels = malloc(FRAME_BYTES); s->atlas = calloc(1,sizeof(*s->atlas));
    if (!s->pixels || !s->atlas) goto allocation;
    if (!load_area(s,root,s->restoring ? s->session->area : 0,error,error_size)) goto fail;
    s->texture = SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STREAMING,320,240);
    if (!s->texture || !SDL_SetTextureScaleMode(s->texture,SDL_SCALEMODE_NEAREST)) {
        snprintf(error,error_size,"Cannot create scene texture: %s",SDL_GetError()); goto fail;
    }
    reset_camera(s);
    if (!opening) puts("Development view only: arrows/gamepad pan camera, Enter/Start resets. Use --intro-preview for the player, Thomas and the arrival event.");
    return s;
allocation:
    snprintf(error,error_size,"Cannot allocate bounded scene preview buffers");
fail:
    hmbtn_scene_preview_destroy(s);
    return NULL;
}

static HmbtnScenePreview *scene_create(SDL_Renderer *renderer,const char *root,
    bool opening,char *error,size_t size)
{ return scene_create_with_session(renderer,root,opening,NULL,error,size); }

HmbtnScenePreview *hmbtn_scene_preview_create(SDL_Renderer *renderer,
    const char *root, char *error, size_t error_size)
{
    return scene_create(renderer,root,false,error,error_size);
}

static bool load_event(HmbtnScenePreview *s, unsigned event, char *error, size_t error_size)
{
    if (event!=12 && !hmbtn_farm_visit_supported(event) && event!=172 && event!=299 && (event < 116 || event > 121)) { snprintf(error,error_size,"Event %u is not integrated",event); return false; }
    HmbtnEventResourceRange range;
    if(!hmbtn_event_resource_locate(HMBTN_EVENT_RESOURCE_SCRIPT,event,&range)) { snprintf(error,error_size,"Invalid event resource id %u",event);return false; }
    const size_t bytes=range.bytes;
    free(s->event_block); s->event_block = malloc(bytes);
    if (!s->event_block) { snprintf(error,error_size,"Cannot allocate bounded opening event"); return false; }
    HmbtnEventBlock block;
    if (!service_read(s,HMBTN_SERVICE_EVENT_DATA,event,0,s->event_block,bytes,NULL,error,error_size)
            || !hmbtn_event_block_open(&block,s->event_block,bytes,error,error_size)) return false;
    memset(s->mayor_atlas,0,sizeof(*s->mayor_atlas));
    memset(s->actor_animation,0,sizeof(s->actor_animation));
    memset(&s->event_player_animation,0,sizeof(s->event_player_animation));
    memset(&s->event_prop_animation,0,sizeof(s->event_prop_animation));
    const uint8_t *script = NULL; size_t script_size = 0;
    uint64_t actor_mask = 0; unsigned banks = 0;
    for (unsigned i = 0; i < block.count; ++i) {
        const uint8_t *entry; size_t size; uint16_t flags;
        if (!hmbtn_event_block_entry(&block,i,&entry,&size,&flags)) return false;
        if (flags == 0x4000) { script = entry; script_size = size; }
        else if (flags == 0x8000) {
            ++banks;
            if (!hmbtn_bank_apply(entry,size,s->mayor_atlas,error,error_size)) return false;
        } else if ((flags&0xFF00u) == 0x2000u && (flags&255u)<HMBTN_VILLAGERS && (hmbtn_farm_intro_actor(&s->session->intro,flags&255u)
                || (hmbtn_farm_visit_supported(event) && (flags&255u)>0 && (flags&255u)<HMBTN_VILLAGERS))) {
            const unsigned id = flags&255u;
            const uint64_t bit = UINT64_C(1) << id;
            if (actor_mask&bit) { snprintf(error,error_size,"Duplicate opening actor entry"); return false; }
            actor_mask |= bit;
            HmbtnAnimation *animation = &s->actor_animation[id];
            if (!hmbtn_animation_open(animation,entry,size,error,error_size)) return false;
        } else if((event==18 && flags==0x831) || (event==177 && flags==0x839) || (event==277 && flags==0x883) || (event==197 && flags==0x926) || (event==286 && flags==0x865)) {
            if(s->event_prop_animation.data || !hmbtn_animation_open(&s->event_prop_animation,entry,size,error,error_size)) return false;
        } else if(event==182 && (flags==0x944 || flags==0x867)) {
            /* Staged item ANI in the original block; ordinary item receipt
             * uses the shared picture loader, not a second inventory path. */
            HmbtnAnimation staged;
            if(!hmbtn_animation_open(&staged,entry,size,error,error_size)) return false;
        } else if(event==12 && flags==0x401) {
            if(!hmbtn_animation_open(&s->event_player_animation,entry,size,error,error_size)) return false;
        } else { snprintf(error,error_size,"Unsupported opening actor flags 0x%04x",flags); return false; }
    }
    const bool world_event=event==129 || event==130 || event==289;
    const uint64_t expected = event==1 ? (UINT64_C(1)<<27)|(UINT64_C(1)<<15)|(UINT64_C(1)<<16) : event==73 || event==2 || event==3 ? (UINT64_C(1)<<27)|(UINT64_C(1)<<15) : event==286 ? UINT64_C(1)<<35 : event==197 ? UINT64_C(1)<<27 : event==182 ? (UINT64_C(1)<<24)|(UINT64_C(1)<<33)
        : hmbtn_goddess_event(event) ? (UINT64_C(1)<<27)|(UINT64_C(1)<<(event==185 ? 20 : event==187 ? 7 : event==189 ? 9 : event==191 ? 3 : 14)) : event==171 ? UINT64_C(1)<<31 : event==277 ? UINT64_C(1)<<27 : event==177 ? UINT64_C(1)<<32 : event>=290 && event<=298 ? UINT64_C(1)<<26 : event==18 || event==19 ? UINT64_C(1)<<3 : event==140 ? UINT64_C(1)<<21 : event==299 || world_event ? 0 : event==172 ? (UINT64_C(1)<<10)|(UINT64_C(1)<<15)|(UINT64_C(1)<<19)
        : event==12 ? (UINT64_C(1)<<17)|(UINT64_C(1)<<23)|(UINT64_C(1)<<26)
        : event == 116 || event == 121 || hmbtn_farm_visit_supported(event) ? UINT64_C(1)<<17
        : event == 117 ? 14u : event == 118 ? 2u : event == 120 ? 30u
        : (UINT64_C(1)<<27)|(UINT64_C(1)<<33);
    if (!script || actor_mask != expected || banks != (event==299 || world_event ? 0u : 1u)
            || ((event==18 || event==177 || event==277 || event==197 || event==286) && !s->event_prop_animation.data)) {
        snprintf(error,error_size,"Opening event is missing its expected actors, textures or script"); return false;
    }
    if(!hmbtn_session_open_event(s->session,event,script,script_size,error,error_size)) return false;
    s->session->intro.ground=&s->scene.terrain;
    s->session->runtime.loaded_cell=UINT32_MAX;s->session->runtime.loaded_message=0;
    printf("Opening event 0x%02x loaded: original actors, textures and native commands.\n",event); fflush(stdout);
    return true;
}

static bool player_resources(HmbtnScenePreview *s,const char *root,char *error,size_t error_size)
{
    s->player_block = malloc(0x49000);
    s->player_atlas = malloc(sizeof(*s->player_atlas));
    s->mayor_atlas = malloc(sizeof(*s->mayor_atlas));
    /* Resource root is owned from scene_create, before its first load. */
    if (!s->player_block || !s->player_atlas || !s->mayor_atlas || !s->data_root) {
        snprintf(error,error_size,"Cannot allocate bounded intro resources"); return false;
    }
    if (!hmbtn_resource_read(root,"A_FILE/00_gf.bin",0x2A800,s->player_block,0x49000,error,error_size)
            || !hmbtn_animation_open(&s->player_animation,s->player_block,0xBE08,error,error_size)
            || !hmbtn_bank_decode(s->player_block+0xBE08,0x49000-0xBE08,s->player_atlas,error,error_size)) return false;
    s->ui=hmbtn_new_game_ui_create(root,error,error_size);return s->ui!=NULL;
}
HmbtnScenePreview *hmbtn_scene_intro_create(SDL_Renderer *renderer,
    const char *root,char *error,size_t error_size)
{
    HmbtnScenePreview *s=scene_create(renderer,root,true,error,error_size);
    if(!s) return NULL;
    if(!player_resources(s,root,error,error_size) || !load_event(s,116,error,error_size)
        || !hmbtn_title_audio_open_song(&s->audio,root,31,error,error_size)) goto fail;
    hmbtn_sound_start(s->audio.sound);
    s->session->runtime.audio_song = 31; s->audio.xa = &s->xa;
    s->opening = true;
    puts("Opening event 0x74 ready: arrival with scenery, followed by childhood events 0x75..0x78 and the return to Thomas.");
    return s;
fail:
    hmbtn_scene_preview_destroy(s); return NULL;
}

bool hmbtn_scene_preview_take_rumble(HmbtnScenePreview *s)
{
    if(!s) return false;
    const bool pending=s->session->house.options.rumble;
    s->session->house.options.rumble=false;
    return pending;
}
typedef enum HmbtnDebugProfile {
    HMBTN_DEBUG_NONE,HMBTN_DEBUG_MONEY,HMBTN_DEBUG_FULL
} HmbtnDebugProfile;
static HmbtnScenePreview *scene_house_create(SDL_Renderer *renderer,
    const char *root,HmbtnDebugProfile profile,char *error,size_t error_size);
static HmbtnScenePreview *scene_area_create_at(SDL_Renderer *renderer,
    const char *root,unsigned area,const HmbtnFarmClock *clock,HmbtnDebugProfile profile,char *error,size_t error_size);

HmbtnScenePreview *hmbtn_scene_house_create(SDL_Renderer *renderer,
    const char *root, char *error, size_t error_size)
{
    return scene_house_create(renderer,root,HMBTN_DEBUG_NONE,error,error_size);
}
static HmbtnScenePreview *scene_house_create(SDL_Renderer *renderer,
    const char *root,HmbtnDebugProfile profile,char *error,size_t error_size)
{
    HmbtnScenePreview *s=hmbtn_scene_intro_create(renderer,root,error,error_size);
    if(!s) return NULL;
    if(profile==HMBTN_DEBUG_FULL) hmbtn_session_apply_debug_profile(s->session);
    else if(profile==HMBTN_DEBUG_MONEY) hmbtn_session_apply_debug_money(s->session);
    if(!load_area(s,root,80,error,error_size)) { hmbtn_scene_preview_destroy(s); return NULL; }
    /* Shortcut to the same handoff as the end of event 0x79; no saved state. */
    memset(&s->session->intro,0,sizeof(s->session->intro));
    s->session->intro.area=80; s->session->intro.event=121; s->session->intro.script.finished=true;
    s->session->intro.finish_requested=true; s->session->intro.stop_music=true;
    s->session->intro.camera_height=-4500; s->session->intro.camera_distance=-9000;
    s->session->intro.player.visible=true;
    s->session->intro.player.position[0]=-90; s->session->intro.player.position[2]=541;
    memcpy(s->session->intro.camera,s->session->intro.player.position,sizeof(s->session->intro.camera));
    memset(&s->actor_animation,0,sizeof(s->actor_animation));
    return s;
}
HmbtnScenePreview *hmbtn_scene_area_create(SDL_Renderer *renderer,
    const char *root,unsigned area,char *error,size_t error_size)
{
    return hmbtn_scene_area_create_at(renderer,root,area,NULL,error,error_size);
}
HmbtnScenePreview *hmbtn_scene_area_create_at(SDL_Renderer *renderer,
    const char *root,unsigned area,const HmbtnFarmClock *clock,char *error,size_t error_size)
{
    return scene_area_create_at(renderer,root,area,clock,HMBTN_DEBUG_NONE,error,error_size);
}
static HmbtnScenePreview *scene_area_create_at(SDL_Renderer *renderer,
    const char *root,unsigned area,const HmbtnFarmClock *clock,HmbtnDebugProfile profile,char *error,size_t error_size)
{
    unsigned logical,resource;
    if(!hmbtn_world_area(area,0,&logical,&resource) || logical==80 || area!=logical) {
        snprintf(error,error_size,"Unsupported test region %u",area);return NULL;
    }
    HmbtnScenePreview *s=scene_house_create(renderer,root,profile,error,error_size);
    if(!s) return NULL;
    if(clock) {
        if(clock->season>3 || clock->day>29 || clock->weekday>6 || clock->hour>23 || clock->minute>59 || clock->frames>14) {
            snprintf(error,error_size,"Invalid preview calendar or time");goto fail;
        }
        s->session->game.clock=*clock;
        s->session->daily_date=hmbtn_session_date(clock);
        hmbtn_weather_init(&s->session->game.weather,clock,&s->session->game.registration);
    }
    HmbtnHouseExit arrival={0};bool found=false;
    unsigned facing=0;
    /* Use a real incoming passage, rather than a guessed point in the map.
     * The house's exit is first so region 0 starts beside the front door. */
    const unsigned sources[]={80,0,24,28,32,36,40,44,48,52,56,60,64,68,72,76,
        128,132,136,140,144,148,152,156,160,164,168,172,176,180,184,188,192,196,200,204,208,212};
    for(unsigned n=0;n<sizeof(sources)/sizeof(sources[0]) && !found;++n) {
        uint8_t zones[16+50*44];
        if(!hmbtn_resource_read(root,"A_FILE/00_gf.bin",scene_sections[sources[n]+s->session->game.clock.season][0],
                zones,sizeof(zones),error,error_size)) goto fail;
        for(unsigned i=0;i<50 && !found;++i) {
            const uint8_t *p=zones+16+i*44;
            if((hmbtn_read_le16(p+2)&~3u)!=area) continue;
            int32_t point[3];
            for(unsigned a=0;a<3;++a) {
                const unsigned lo=hmbtn_read_le16(p+14+a*2),hi=hmbtn_read_le16(p+20+a*2);
                point[a]=((lo<32768 ? (int32_t)lo : (int32_t)lo-65536)
                    +(hi<32768 ? (int32_t)hi : (int32_t)hi-65536))/2;
            }
            found=hmbtn_house_exit_at(zones,sizeof(zones),point,&arrival) && arrival.zone==i;
            if(!found) found=hmbtn_world_gate_at(zones,sizeof(zones),point,&arrival) && arrival.zone==i;
            if(!found) {
                HmbtnIntroActor actor={0};unsigned model;
                memcpy(actor.position,point,sizeof(point));actor.facing=hmbtn_read_le16(p+8);
                found=hmbtn_world_door_at(zones,sizeof(zones),&actor,&arrival,&model) && arrival.zone==i;
            }
            if(found) facing=hmbtn_read_le16(p+8)&3u;
        }
    }
    if(!found) { snprintf(error,error_size,"No original incoming passage for region %u",area);goto fail; }
    if(!load_area(s,root,area,error,error_size)) goto fail;
    s->session->intro.area=area;s->session->first_visit_started=true;
    memcpy(s->session->intro.player.position,arrival.entry,sizeof(arrival.entry));
    HmbtnGroundHit ground;
    if(hmbtn_ground_find(&s->scene.terrain,s->session->intro.player.position,0xC080,200,&ground))
        s->session->intro.player.position[1]=ground.height;
    s->session->intro.player.facing=facing;s->session->intro.player.sprite=(HmbtnAnimationPlayer){0,(uint16_t)facing,0};
    memcpy(s->session->intro.camera,s->session->intro.player.position,sizeof(s->session->intro.camera));
    hmbtn_world_camera(s->section,s->scene.terrain.size+0x2000,s->session->intro.camera);
    s->centre_x=s->session->intro.camera[0];s->centre_z=s->session->intro.camera[2];
    printf("Region test entry: area %u; season %u, day %u at %02u:%02u; fresh session, Thomas visit skipped.\n",
        area,s->session->game.clock.season,s->session->game.clock.day+1,s->session->game.clock.hour,s->session->game.clock.minute);
    if(profile==HMBTN_DEBUG_FULL) puts("Debug profile active: expanded farm, all kitchen utensils, upgraded tools and maximum starting money.");
    else if(profile==HMBTN_DEBUG_MONEY) puts("Debug money active: maximum starting money; all other new-game values retained.");
    return s;
fail:
    hmbtn_scene_preview_destroy(s);return NULL;
}
HmbtnScenePreview *hmbtn_scene_debug_create(SDL_Renderer *renderer,
    const char *root,const HmbtnFarmClock *clock,char *error,size_t error_size)
{
    return scene_area_create_at(renderer,root,0,clock,HMBTN_DEBUG_FULL,error,error_size);
}
HmbtnScenePreview *hmbtn_scene_debug_money_create(SDL_Renderer *renderer,
    const char *root,unsigned area,const HmbtnFarmClock *clock,char *error,size_t error_size)
{
    return scene_area_create_at(renderer,root,area,clock,HMBTN_DEBUG_MONEY,error,error_size);
}
HmbtnScenePreview *hmbtn_scene_childhood_create(SDL_Renderer *renderer,
    const char *root, char *error, size_t error_size)
{
    HmbtnScenePreview *s = hmbtn_scene_intro_create(renderer,root,error,error_size);
    if (!s) return NULL;
    if (!load_area(s,root,231,error,error_size) || !load_event(s,119,error,error_size)) goto fail;
    s->session->intro.area = 231;
    hmbtn_title_audio_close(&s->audio);
    if (!hmbtn_title_audio_open_song(&s->audio,root,33,error,error_size)) goto fail;
    s->session->runtime.audio_song = 33; s->audio.xa = &s->xa; hmbtn_sound_start(s->audio.sound);
    return s;
fail:
    hmbtn_scene_preview_destroy(s); return NULL;
}

/* Local reference export: original art decoded from the user's own disc, never stored in the repository. */
static bool dump_animation(const char *dir,const char *name,const HmbtnAnimation *animation,const HmbtnImageAtlas *atlas,
    unsigned *written,char *error,size_t error_size)
{
    enum { W=512,H=512,OX=256,OY=384 };
    uint8_t *buffer=malloc((size_t)W*H*4);
    if(!buffer) { snprintf(error,error_size,"Out of memory");return false; }
    for(unsigned a=0;a<animation->count[3];++a) {
        const unsigned frames=hmbtn_read_le16(animation->data+animation->section[3]+a*4);
        if(!frames || frames>64) continue;
        int minx=W,miny=H,maxx=-1,maxy=-1;
        uint8_t *strip=calloc((size_t)frames*W*H,4);
        if(!strip) { free(buffer);snprintf(error,error_size,"Out of memory");return false; }
        bool any=false;
        for(unsigned f=0;f<frames;++f) {
            memset(buffer,0,(size_t)W*H*4);
            const HmbtnAnimationPlayer player={(uint16_t)a,(uint16_t)f,0};
            char detail[128]={0};
            if(!hmbtn_animation_draw(animation,atlas,&player,OX,OY,buffer,W,H,(size_t)W*H*4,detail,sizeof(detail))) continue;
            for(int y=0;y<H;++y) for(int x=0;x<W;++x) {
                const uint8_t *px=&buffer[((size_t)y*W+x)*4];
                if(px[3]) { any=true;if(x<minx) minx=x;if(x>maxx) maxx=x;if(y<miny) miny=y;if(y>maxy) maxy=y; }
                memcpy(&strip[((size_t)y*frames*W+(size_t)f*W+x)*4],px,4);
            }
        }
        if(any) {
            const int w=maxx-minx+1,h=maxy-miny+1;
            uint8_t *out=calloc((size_t)w*frames*h,4);
            if(out) {
                for(unsigned f=0;f<frames;++f) for(int y=0;y<h;++y)
                    memcpy(&out[((size_t)y*frames*w+(size_t)f*w)*4],&strip[((size_t)(miny+y)*frames*W+(size_t)f*W+minx)*4],(size_t)w*4);
                SDL_Surface *surface=SDL_CreateSurfaceFrom((int)(w*frames),h,SDL_PIXELFORMAT_RGBA32,out,(int)(w*frames*4));
                char path[1024];
                snprintf(path,sizeof(path),"%s/%s_anim%03u_%uframes.png",dir,name,a,frames);
                if(surface && SDL_SavePNG(surface,path)) ++*written;
                SDL_DestroySurface(surface);
                free(out);
            }
        }
        free(strip);
    }
    free(buffer);
    return true;
}
static uint64_t fnv(const uint8_t *d,size_t n){uint64_t h=1469598103934665603ull;for(size_t i=0;i<n;++i){h^=d[i];h*=1099511628211ull;}return h;}
bool hmbtn_scene_dump_sprites(HmbtnScenePreview *s,const char *dir,char *error,size_t error_size)
{
    if(!s || !dir || !SDL_CreateDirectory(dir)) { snprintf(error,error_size,"Cannot create %s",dir ? dir : "(null)");return false; }
    unsigned written=0;
    char sub[1100];
    snprintf(sub,sizeof(sub),"%s/player",dir);SDL_CreateDirectory(sub);
    if(s->player_animation.data && !dump_animation(sub,"mc",&s->player_animation,s->player_atlas,&written,error,error_size)) return false;
    snprintf(sub,sizeof(sub),"%s/opening_actors",dir);SDL_CreateDirectory(sub);
    for(unsigned id=0;id<HMBTN_VILLAGERS;++id) if(s->actor_animation[id].data) {
        char name[32];snprintf(name,sizeof(name),id==17 ? "thomas_event" : "actor%02u",id);
        if(!dump_animation(sub,name,&s->actor_animation[id],s->mayor_atlas,&written,error,error_size)) return false;
    }
    /* Every villager art pack in the disc table; identical copies are written once. */
    snprintf(sub,sizeof(sub),"%s/villagers",dir);SDL_CreateDirectory(sub);
    static uint64_t seen[4096];unsigned seen_count=0;
    const HmbtnFarmClock clock={0};
    for(unsigned row=0;row<35;++row) {
        HmbtnVillageArt art;memset(&art,0,sizeof(art));
        char detail[256]={0};
        if(!hmbtn_village_art_update(&art,s->data_root,row,&clock,detail,sizeof(detail))) { hmbtn_village_art_close(&art);continue; }
        for(unsigned id=0;id<37;++id) {
            const HmbtnAnimation *an=&art.animations[0][id];
            if(!an->data) continue;
            const uint64_t h=fnv(an->data,an->size)^((uint64_t)id<<56);
            bool dup=false;for(unsigned k=0;k<seen_count;++k) if(seen[k]==h) dup=true;
            if(dup || seen_count>=4096) continue;
            seen[seen_count++]=h;
            char name[48];snprintf(name,sizeof(name),"villager%02u_pack%02u",id,row);
            if(!dump_animation(sub,name,an,art.atlases[0],&written,error,error_size)) { hmbtn_village_art_close(&art);return false; }
        }
        hmbtn_village_art_close(&art);
    }
    /* Animals. */
    snprintf(sub,sizeof(sub),"%s/animals",dir);SDL_CreateDirectory(sub);
    HmbtnDogArt dog;memset(&dog,0,sizeof(dog));
    if(hmbtn_dog_art_load(&dog,s->data_root,error,error_size)) {
        for(unsigned i=0;i<2;++i) if(dog.animation[i].data) { char n[32];snprintf(n,sizeof(n),"dog%u",i);dump_animation(sub,n,&dog.animation[i],dog.atlas[i],&written,error,error_size); }
    }
    hmbtn_dog_art_close(&dog);
    HmbtnHorseArt horse;memset(&horse,0,sizeof(horse));
    if(hmbtn_horse_art_load(&horse,s->data_root,error,error_size)) {
        for(unsigned i=0;i<2;++i) if(horse.animation[i].data) { char n[32];snprintf(n,sizeof(n),"horse%u",i);dump_animation(sub,n,&horse.animation[i],horse.atlas[i],&written,error,error_size); }
    }
    hmbtn_horse_art_close(&horse);
    HmbtnPoultryArt poultry;memset(&poultry,0,sizeof(poultry));
    if(hmbtn_poultry_art_load(&poultry,s->data_root,error,error_size)) {
        dump_animation(sub,"chicken_adult",&poultry.adult,poultry.atlas,&written,error,error_size);
        dump_animation(sub,"chick",&poultry.chick,poultry.atlas,&written,error,error_size);
    }
    hmbtn_poultry_art_close(&poultry);
    HmbtnLivestockArt cow;memset(&cow,0,sizeof(cow));
    if(hmbtn_livestock_art_load(&cow,s->data_root,error,error_size)) {
        for(unsigned i=0;i<10;++i) if(cow.animation[i].data) { char n[32];snprintf(n,sizeof(n),"livestock%u",i);dump_animation(sub,n,&cow.animation[i],cow.atlas,&written,error,error_size); }
    }
    hmbtn_livestock_art_close(&cow);
    char font_status[300]="font table: not attempted";
    { char font[1200];snprintf(font,sizeof(font),"%s/font_table.png",dir);
      char detail[200]={0};
      if(!s->ui) snprintf(font_status,sizeof(font_status),"font table: no UI resources");
      else if(hmbtn_ui_dump_font(s->ui,font,detail,sizeof(detail))) { ++written;snprintf(font_status,sizeof(font_status),"font table: written"); }
      else snprintf(font_status,sizeof(font_status),"font table failed: %s",detail); }
    char face_status[300]="face sheet: not attempted";
    { char sheet[1200];snprintf(sheet,sizeof(sheet),"%s/face_banks.png",dir);
      char detail[200]={0};unsigned faces=0;
      if(!s->ui) snprintf(face_status,sizeof(face_status),"face sheet: no UI resources");
      else if(hmbtn_ui_dump_faces(s->ui,sheet,&faces,detail,sizeof(detail))) { ++written;snprintf(face_status,sizeof(face_status),"face sheet: %u banks written",faces); }
      else snprintf(face_status,sizeof(face_status),"face sheet failed: %s",detail); }
    { char info[1200];snprintf(info,sizeof(info),"%s/export_info.txt",dir);
      FILE *f=fopen(info,"w");if(f) { fprintf(f,"strips written: %u\n%s\n%s\n",written,font_status,face_status);fclose(f); } }
    printf("Sprite export: %u animation strips written to %s\n",written,dir);
    error[0]=0;
    if(!written) { snprintf(error,error_size,"No animation could be exported");return false; }
    return true;
}
void hmbtn_scene_intro_registration(HmbtnScenePreview *s, const HmbtnRegistration *registration)
{
    if (!s || !registration) return;
    /* One-time value transfer after title teardown, never copy editor pointers. */
    s->session->game.registration=*registration;
    puts("Registration retained in native opening: player/farm/dog names and birthday.");
}

static bool farm_song(HmbtnScenePreview *s,unsigned song,char *error,size_t error_size)
{
    if(s->session->runtime.audio_song==song && s->session->completion_reported) return true;
    hmbtn_title_audio_close(&s->audio);
    if(!hmbtn_title_audio_open_song(&s->audio,s->data_root,song,error,error_size)) return false;
    uint8_t *fx=malloc(227328);
    if(!fx) { snprintf(error,error_size,"Cannot allocate farm effects bank");return false; }
    const bool ok=hmbtn_resource_read(s->data_root,"A_FILE/09_sound.stm",24576,fx,227328,error,error_size)
        && hmbtn_sound_bank(s->audio.sound,2,fx,10240,fx+10240,217088,error,error_size);
    free(fx);if(!ok) return false;
    s->watering_voice=0;s->session->runtime.audio_song=song;s->audio.xa=&s->xa;hmbtn_sound_start(s->audio.sound);
    hmbtn_sound_stereo(s->audio.sound,s->session->house.options.stereo);return true;
}
HmbtnScenePreview *hmbtn_scene_saved_create(SDL_Renderer *renderer,const char *root,
    const char *path,char *error,size_t size)
{
    HmbtnSession *saved=hmbtn_save_file_read(path,error,size);
    if(!saved) return NULL;
    HmbtnScenePreview *s=scene_create_with_session(renderer,root,true,saved,error,size);
    if(!s) return NULL;
    if(!player_resources(s,root,error,size)) goto fail;
    s->house_ui=hmbtn_house_ui_create();s->schedule_block=malloc(0xA800);
    if(!s->house_ui || !s->schedule_block) { snprintf(error,size,"Cannot allocate saved session resources");goto fail; }
    if(!hmbtn_resource_read(root,"A_FILE/00_gf.bin",0x74800,s->schedule_block,0xA800,error,size)
        || !hmbtn_session_bind_schedules(saved,s->schedule_block,0xA800)
        || !hmbtn_village_art_update(&s->village_art,root,hmbtn_read_le16(s->section+12),&saved->game.clock,error,size)
        || !farm_song(s,hmbtn_world_song_weather(s->section,16,saved->game.clock.season,saved->game.clock.hour,saved->game.weather.today),error,size)) goto fail;
    s->restoring=false;s->centre_x=saved->intro.camera[0];s->centre_z=saved->intro.camera[2];
    hmbtn_sound_music_volume(s->audio.sound,hmbtn_world_music_volume_weather(s->section,16,saved->game.clock.season,saved->game.clock.hour,saved->game.weather.today));
    /* Validate resource-specific ANI frames before publishing the candidate. */
    if(!hmbtn_scene_preview_draw(s,renderer,error,size)) goto fail;
    return s;
fail:hmbtn_scene_preview_destroy(s);return NULL;
}
bool hmbtn_scene_preview_save(HmbtnScenePreview *s,const char *path,char *error,size_t size)
{
    if(!s || !s->opening) { snprintf(error,size,"No gameplay session to save");return false; }
    return hmbtn_save_file_write(path,s->session,error,size);
}
bool hmbtn_scene_preview_save_pending(HmbtnScenePreview *s)
{
    char reason[192];return s && s->session->morning_save_requested && hmbtn_save_available(s->session,reason,sizeof(reason));
}
bool hmbtn_scene_preview_take_save_request(HmbtnScenePreview *s)
{
    if(!hmbtn_scene_preview_save_pending(s)) return false;
    s->session->morning_save_requested=false;return true;
}
bool hmbtn_scene_preview_load_pending(const HmbtnScenePreview *s) { return s && s->session->load_requested; }
void hmbtn_scene_preview_ack_load(HmbtnScenePreview *s) { if(s) s->session->load_requested=false; }
static HmbtnExplorationFrame exploration_frame(HmbtnScenePreview *);
static bool exploration_action(void *context,unsigned row,char *error,size_t size)
{ return load_action_bank(context,row,error,size); }
static bool exploration_text(void *context,unsigned bank,unsigned id,uint8_t *record,size_t bytes,char *error,size_t size)
{
    HmbtnScenePreview *s=context;
    return service_read(s,HMBTN_SERVICE_TEXT_DATA,id,bank,record,bytes,NULL,error,size);
}
static bool exploration_village_assets(void *context,unsigned primary,const HmbtnFarmClock *clock,char *error,size_t size)
{
    HmbtnScenePreview *s=context;
    return hmbtn_village_art_update(&s->village_art,s->data_root,primary,clock,error,size);
}
static const HmbtnAnimation *exploration_animation(void *context,HmbtnExplorationAnimation kind,unsigned id)
{
    HmbtnScenePreview *s=context;const HmbtnImageAtlas *atlas;
    switch(kind) {
    case HMBTN_EXP_PLAYER:return &s->player_animation;
    case HMBTN_EXP_ACTION:return &s->action_animation;
    case HMBTN_EXP_EVENT_PLAYER:return &s->event_player_animation;
    case HMBTN_EXP_VILLAGER:return hmbtn_village_art_actor(&s->village_art,id,&atlas);
    case HMBTN_EXP_CHICK:return &s->poultry_art.chick;
    case HMBTN_EXP_HORSE:return id<2 ? &s->horse_art.animation[id] : NULL;
    case HMBTN_EXP_DOG:return id<2 ? &s->dog_art.animation[id] : NULL;
    case HMBTN_EXP_HEN:return &s->poultry_art.adult;
    case HMBTN_EXP_LIVESTOCK:return id<10 ? &s->livestock_art.animation[id] : NULL;
    case HMBTN_EXP_STAGE:return hmbtn_new_game_ui_animation(s->ui);
    default:return NULL;
    }
}
static bool exploration_effect(void *context,const HmbtnExplorationEffect *effect,char *error,size_t error_size)
{
    HmbtnScenePreview *s=context;
    switch(effect->kind) {
    case HMBTN_EXP_UI_SOUND:hmbtn_sound_effect(s->audio.sound,effect->id);return true;
    case HMBTN_EXP_KEY_SOUND: {
        const uint64_t voice=hmbtn_sound_effect_start(s->audio.sound,effect->bank,effect->program,effect->tone,effect->note,effect->volume);
        if(!voice) { snprintf(error,error_size,"Original exploration tone unavailable");return false; }
        if(effect->water_loop) s->watering_voice=voice;
        return true;
    }
    case HMBTN_EXP_RELEASE_WATER:hmbtn_sound_release_voice(s->audio.sound,s->watering_voice);s->watering_voice=0;return true;
    case HMBTN_EXP_RETEXTURE:
        if(hmbtn_mine_kind(s->session->area)) return hmbtn_mine_retexture(&s->session->mine,s->section+0x2000,s->scene.terrain.size);
        return hmbtn_farm_field_retexture(hmbtn_session_field_const(s->session),s->section+(s->scene.terrain.data-s->section),s->scene.terrain.size);
    case HMBTN_EXP_MESSAGE_ART:return hmbtn_ui_message_art(s->ui,effect->record,effect->bytes,error,error_size);
    case HMBTN_EXP_STEREO:hmbtn_sound_stereo(s->audio.sound,effect->id!=0);return true;
    case HMBTN_EXP_MESSAGE_LOADED:
        printf("House message: 0x%03x, mode %u\n",effect->id,effect->bank);fflush(stdout);return true;
    case HMBTN_EXP_UNSUPPORTED_HOUSE:
        printf("House boundary: %s is not ported yet; no save file was read or written. The bed menu remains available.\n",
            effect->id==2 ? "diary/load overlay" : "livestock exchange overlay");fflush(stdout);return true;
    case HMBTN_EXP_HOUSE_ART: {
        if(s->session->area==80) s->scene.angle[0][2]=(uint16_t)s->session->house.pan;
        if(s->session->house.tv_dirty) {
            if(!hmbtn_resource_read(s->data_root,"A_FILE/00_gf.bin",0x3D5A800+s->session->house.tv_group*0x1800,
                    s->tv_sectors,sizeof(s->tv_sectors),error,error_size)) return false;
            s->session->house.tv_dirty=false; s->tv_frame=UINT32_MAX;
        }
        if(s->tv_sectors[0] && (s->session->house.mode==HMBTN_HOUSE_TV || s->session->house.tv_group==18)) {
            const unsigned frame=s->session->house.mode==HMBTN_HOUSE_TV ? (s->session->house.tv_ticks/16)%3 : 0;
            if(s->tv_frame!=frame) {
                if(!hmbtn_bank_apply_at(s->tv_sectors+frame*2048,2048,s->atlas,320,1,320,-48,error,error_size)) return false;
                s->tv_frame=frame;
            }
        }
        return true;
    }
    default:snprintf(error,error_size,"Unknown exploration presentation request");return false;
    }
}
static HmbtnExplorationFrame exploration_frame(HmbtnScenePreview *s)
{
    const HmbtnFarmField *field=hmbtn_session_field_const(s->session);
    return (HmbtnExplorationFrame){.section=s->section,.section_size=s->scene.terrain.size+0x2000,
        .ground=&s->scene.terrain,.scene=&s->scene,.field_art=s->field_art,.context=s,.action_bank=exploration_action,
        .grass_cut_art=hmbtn_estate_art_sprite(&s->estate_art,field && field->indoor ? 25 : s->session->game.clock.season==0 ? 14 : 19),
        .text=exploration_text,.village_assets=exploration_village_assets,.animation=exploration_animation,
        .effect=exploration_effect};
}
static void runtime_refresh(HmbtnSessionFrame *f)
{
    HmbtnScenePreview *s=f->context;f->section=s->section;f->scene=&s->scene;
    f->exploration=exploration_frame(s);
}
static bool runtime_area(HmbtnSessionFrame *f,unsigned id,char *error,size_t size)
{
    HmbtnScenePreview *s=f->context;
    if(!load_area(s,s->data_root,id,error,size)) return false;
    runtime_refresh(f);return true;
}
static bool runtime_event(HmbtnSessionFrame *f,unsigned id,char *error,size_t size)
{ return load_event(f->context,id,error,size); }
static bool runtime_song(void *context,unsigned id,bool effects,char *error,size_t size)
{
    HmbtnScenePreview *s=context;
    if(effects) return farm_song(s,id,error,size);
    hmbtn_title_audio_close(&s->audio);
    if(!hmbtn_title_audio_open_song(&s->audio,s->data_root,id,error,size)) return false;
    s->session->runtime.audio_song=id;s->audio.xa=&s->xa;return true;
}
static const HmbtnAnimation *runtime_animation(void *context,unsigned id,bool resident)
{
    HmbtnScenePreview *s=context;const HmbtnImageAtlas *atlas;
    if(!resident && id<HMBTN_VILLAGERS && s->actor_animation[id].data) return &s->actor_animation[id];
    if(resident || (s->session->visit.active && (s->session->visit.event==130 || s->session->visit.event==289 || s->session->visit.event==140)))
        return hmbtn_village_art_actor(&s->village_art,id,&atlas);
    return NULL;
}
static const HmbtnServiceResult *runtime_resource(void *c,HmbtnServiceKind kind,unsigned id,unsigned bank,char *e,size_t n)
{ return service_resource(c,kind,id,bank,e,n); }
static const HmbtnServiceResult *runtime_audio(void *c,HmbtnServiceKind kind,unsigned id,char *e,size_t n)
{ return service_audio(c,kind,id,e,n); }
static bool runtime_read(void *c,HmbtnServiceKind kind,unsigned id,unsigned bank,uint8_t *data,size_t bytes,uint32_t *value,char *e,size_t n)
{ return service_read(c,kind,id,bank,data,bytes,value,e,n); }
static bool runtime_conversation(void *c,unsigned id,uint8_t *data,size_t capacity,size_t *bytes,char *error,size_t size)
{
    HmbtnScenePreview *s=c;uint32_t offset;
    return hmbtn_village_talk_range(id,&offset,bytes) && *bytes<=capacity
        && hmbtn_resource_read(s->data_root,"A_FILE/12_event_s.bin",offset,data,*bytes,error,size);
}
static bool runtime_effect(HmbtnSessionFrame *f,const HmbtnRuntimeEffect *e,char *error,size_t size)
{
    HmbtnScenePreview *s=f->context;
    switch(e->kind) {
    case HMBTN_RUNTIME_SOUND:hmbtn_sound_effect(s->audio.sound,e->id);return true;
    case HMBTN_RUNTIME_KEY_SOUND:return hmbtn_sound_key_on(s->audio.sound,e->bank,e->program,e->tone,e->note,e->volume);
    case HMBTN_RUNTIME_START_MUSIC:hmbtn_sound_start(s->audio.sound);return true;
    case HMBTN_RUNTIME_STOP_MUSIC:hmbtn_sound_stop_music(s->audio.sound);return true;
    case HMBTN_RUNTIME_VOLUME:hmbtn_sound_music_volume(s->audio.sound,e->id);return true;
    case HMBTN_RUNTIME_XA_TICK:hmbtn_xa_stream_tick(&s->xa);return true;
    case HMBTN_RUNTIME_AUDIO_POLL:hmbtn_audio_service(s->data_root,&s->audio,&s->xa,&s->session->services);return true;
    case HMBTN_RUNTIME_MESSAGE_ART:return hmbtn_ui_message_art(s->ui,e->data,e->bytes,error,size);
    case HMBTN_RUNTIME_PORTRAIT:return hmbtn_ui_message_portrait(s->ui,e->data,error,size);
    case HMBTN_RUNTIME_TV_CLEAR:memset(s->tv_sectors,0,sizeof(s->tv_sectors));s->tv_frame=UINT32_MAX;return true;
    case HMBTN_RUNTIME_READY:
        if(!s->house_ui) s->house_ui=hmbtn_house_ui_create();
        if(!s->house_ui) { snprintf(error,size,"Cannot allocate house interface");return false; }
        if(!s->schedule_block) {
            s->schedule_block=malloc(0xA800);
            if(!s->schedule_block || !hmbtn_resource_read(s->data_root,"A_FILE/00_gf.bin",0x74800,s->schedule_block,0xA800,error,size)) return false;
        }
        f->schedules=s->schedule_block;f->schedule_size=0xA800;return true;
    default:snprintf(error,size,"Unknown session presentation effect");return false;
    }
}
HmbtnSessionFrame hmbtn_scene_preview_frame(HmbtnScenePreview *s)
{
    HmbtnSessionFrame f={.session=s->session,.context=s,.area=runtime_area,.event=runtime_event,
        .song=runtime_song,.effect=runtime_effect,.animation=runtime_animation,.resource=runtime_resource,
        .audio=runtime_audio,.read=runtime_read,.conversation=runtime_conversation};
    runtime_refresh(&f);return f;
}
/* Shared by the host tick's projected weather scroll and the renderer. */
static HmbtnCamera scene_camera(const HmbtnScenePreview *s,const int32_t centre[3])
{
    const int32_t distance=s->opening ? s->session->intro.camera_distance : -9000;
    const int32_t height=s->opening ? s->session->intro.camera_height : -4500;
    const int32_t z_offset=distance<0 ? -((-distance*2896+4095)/4096) : distance*2896/4096;
    return (HmbtnCamera){{centre[0]-distance*2896/4096,centre[1]+height,centre[2]+z_offset},
        {centre[0],centre[1],centre[2]},1000};
}
/* scene_view.c:slot_image_step. Only house2 winter declares this fire group.
 * Copy original atlas rectangles during the host tick; draw never steps it. */
static bool fire_tick(HmbtnScenePreview *s,char *error,size_t size)
{
    if(hmbtn_read_le16(s->section+4)!=91 || !s->session->village.flags[0x45]) return true;
    if(s->fire_frame>=8) goto invalid;
    const uint8_t *f=s->section+16+50*44+s->fire_frame*18;
    const unsigned id=hmbtn_read_le16(f),duration=hmbtn_read_le16(f+2),next=hmbtn_read_le16(f+4),
        dx=hmbtn_read_le16(f+6),dy=hmbtn_read_le16(f+8),sx=hmbtn_read_le16(f+10),sy=hmbtn_read_le16(f+12),
        width=hmbtn_read_le16(f+14),height=hmbtn_read_le16(f+16);
    if(id==0xffff || !(id&0x8000) || !duration || next>=8 || !width || !height
            || dx+width>HMBTN_ATLAS_WIDTH || sx+width>HMBTN_ATLAS_WIDTH
            || dy+height>HMBTN_ATLAS_HEIGHT || sy+height>HMBTN_ATLAS_HEIGHT) goto invalid;
    for(unsigned y=0;y<height;++y) {
        const unsigned src=(sy+y)*HMBTN_ATLAS_WIDTH+sx,dst=(dy+y)*HMBTN_ATLAS_WIDTH+dx;
        for(unsigned x=0;x<width;++x) if(!s->atlas->present[src+x]) goto invalid;
        memmove(s->atlas->words+dst,s->atlas->words+src,width*sizeof(*s->atlas->words));
        memset(s->atlas->present+dst,1,width);
    }
    if(++s->fire_ticks>=duration) { s->fire_frame=next;s->fire_ticks=0; }
    return true;
invalid:snprintf(error,size,"Invalid original house fireplace texture frame");return false;
}
static bool runtime_tick(HmbtnScenePreview *s,HmbtnLogicalInput input,char *error,size_t size)
{
    HmbtnSessionFrame f=hmbtn_scene_preview_frame(s);
    const HmbtnCamera previous=scene_camera(s,s->session->intro.camera);
    const unsigned area=s->session->area;
    if(!hmbtn_session_tick(s->session,&f,input,error,size) || !fire_tick(s,error,size)) return false;
    /* player_update_position projects the new clamped camera centre through
     * the previous view. Moving at a camera boundary yields zero scroll.
     * Subtract the native projected old centre instead of literal 160/120 to
     * cancel projection rounding. Area loads must not drag old particles. */
    const int32_t *centre=s->session->intro.camera;
    if(s->session->completion_reported && area==s->session->area
            && !s->session->travel_tick && hmbtn_world_outdoors(s->section,s->scene.terrain.size+0x2000)
            && memcmp(previous.target,centre,sizeof(previous.target))) {
        int old_x,old_y,new_x,new_y;
        if(hmbtn_model_project_point(&previous,previous.target,&old_x,&old_y)
                && hmbtn_model_project_point(&previous,centre,&new_x,&new_y))
            hmbtn_weather_effects_scroll(&s->session->weather_effects,old_x-new_x,old_y-new_y);
    }
    s->centre_x=centre[0];s->centre_z=centre[2];s->dirty=true;
    return true;
}
bool hmbtn_scene_preview_preferences(HmbtnScenePreview *s,bool paused,unsigned volume,bool smooth)
{
    return hmbtn_title_audio_preferences(&s->audio,paused,volume)
        && SDL_SetTextureScaleMode(s->texture,smooth ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
}
bool hmbtn_scene_preview_pump_audio(HmbtnScenePreview *s,char *error,size_t size)
{ return hmbtn_title_audio_pump(&s->audio,error,size); }
const HmbtnSession *hmbtn_scene_preview_state(const HmbtnScenePreview *s) { return s->session; }
/* ---- Back To Nature Reborn: custom areas (see game/custom_area.h) ---- */
static const char *start_area_name; /* --custom-area NAME: drop the player straight into that custom area (testing) */
void hmbtn_scene_set_start_area(const char *name) { start_area_name=name && name[0] ? name : NULL; }
static void custom_area_check_entrance(HmbtnScenePreview *s)
{
    HmbtnSession *g=s->session;
    if(s->carea_pre) return;
    if(start_area_name && !s->carea_started) {
        if(!g->control.enabled || g->intro.message || g->menu.mode!=HMBTN_MENU_NONE || g->story.active) return;
        s->carea_started=s->carea_tried=true;
        s->carea_loaded=hmbtn_custom_area_load_default(s->data_root,start_area_name,&s->carea);
        if(s->carea_loaded) { s->carea_pre=1;SDL_Log("Custom area '%s': starting there (--custom-area)",s->carea.name); }
        else SDL_Log("Custom area '%s' could not be loaded",start_area_name);
        return;
    }
    if(s->carea_active || (s->carea_tried && !s->carea_loaded)) return;
    if(!s->carea_tried) {
        s->carea_tried=true;
        s->carea_loaded=hmbtn_custom_area_load_default(s->data_root,"claire_home",&s->carea);
    }
    if(!s->carea_loaded || g->area!=(unsigned)s->carea.entrance_area) return;
    const HmbtnIntroActor *p=&g->intro.player;
    if(!hmbtn_custom_area_at_entrance(&s->carea,g->area,p->position[0],p->position[2])) { s->carea_armed=true;return; }
    if(!s->carea_armed || !g->control.enabled || g->intro.message || g->menu.mode!=HMBTN_MENU_NONE
        || g->story.active) return;
    s->carea_armed=false;s->carea_pre=1; /* the farm fades to black first, see custom_area_activate */
    SDL_Log("Custom area '%s': fading out of the farm",s->carea.name);
}
static void carea_claire_arrive(HmbtnScenePreview *s);
static void custom_area_activate(HmbtnScenePreview *s)
{
    HmbtnSession *g=s->session;
    s->carea_active=true;s->carea_key=-1;
    s->carea_ret_x=s->carea.return_x;s->carea_ret_z=s->carea.return_z;s->carea_ret_facing=(int)s->carea.return_facing;
    s->carea_x=s->carea.spawn_x;s->carea_y=s->carea.spawn_y;s->carea_facing=2;
    s->carea_sprite=(HmbtnAnimationPlayer){0,(uint16_t)s->carea_facing,0};
    s->carea_trans=3;s->carea_trans_t=0;s->carea_fade=1;
    carea_claire_arrive(s);
    s->dirty=true;
    SDL_Log("Custom area '%s' entered at day %u hour %u",s->carea.name,(unsigned)g->game.clock.day+1u,g->game.clock.hour);
}
static void custom_area_leave(HmbtnScenePreview *s)
{
    HmbtnSession *g=s->session;
    HmbtnIntroActor *p=&g->intro.player;
    s->carea_active=false;
    p->position[0]=s->carea_ret_x;p->position[2]=s->carea_ret_z;
    p->facing=(unsigned)s->carea_ret_facing;
    p->sprite=(HmbtnAnimationPlayer){0,(uint16_t)p->facing,0};
    memcpy(g->intro.camera,p->position,sizeof(g->intro.camera));
    s->dirty=true;
}
/* ---- Claire inside the custom areas ---- */
static int carea_where(const HmbtnScenePreview *s)
{
    return !strcmp(s->carea.name,"claire_home") ? HMBTN_CLAIRE_GARDEN : !strcmp(s->carea.name,"claire_house") ? HMBTN_CLAIRE_HOUSE : -1;
}
static void carea_claire_clock(const HmbtnScenePreview *s,HmbtnClaireStop *cur,HmbtnClaireStop *prev)
{
    const HmbtnFarmClock *c=&s->session->game.clock;
    hmbtn_claire_stop(c->weekday,c->hour*60u+c->minute,s->session->game.weather.today!=HMBTN_WEATHER_SUNNY,cur,prev);
}
static void carea_claire_arrive(HmbtnScenePreview *s)
{
    const int where=carea_where(s);
    HmbtnClaireStop cur,prev;
    hmbtn_claire_npc_reset(&s->claire);
    s->carea_talk=0;
    if(where<0) return;
    carea_claire_clock(s,&cur,&prev);
    const HmbtnFarmClock *c=&s->session->game.clock;
    hmbtn_claire_npc_arrive(&s->claire,(HmbtnClaireWhere)where,s->carea.mask,hmbtn_area_w_(s->carea.width),hmbtn_area_h_(s->carea.height),
        &cur,&prev,c->hour*60u+c->minute);
}
static void carea_claire_update(HmbtnScenePreview *s)
{
    const int where=carea_where(s);
    if(where<0) return;
    HmbtnClaireStop cur,prev;
    carea_claire_clock(s,&cur,&prev);
    hmbtn_claire_npc_tick(&s->claire,(HmbtnClaireWhere)where,s->carea.mask,hmbtn_area_w_(s->carea.width),hmbtn_area_h_(s->carea.height),&cur,&prev);
}
static unsigned carea_facing_to(int dx,int dy) { return dx<0 ? (dy>0 ? 0u : 1u) : (dy<0 ? 2u : 3u); }
/* Shows text in the original message box. */
static bool carea_say(HmbtnScenePreview *s,const char *text,char *error,size_t size)
{
    HmbtnSession *g=s->session;
    uint8_t *record=malloc(HMBTN_STORY_TEXT_RECORD);
    if(!record) { snprintf(error,size,"Out of memory for dialogue");return false; }
    const bool ok=hmbtn_story_encode(text,-1,record) && hmbtn_message_open(&g->dialogue.message,record,HMBTN_STORY_TEXT_RECORD,error,size)
        && hmbtn_ui_message_art(s->ui,record,HMBTN_STORY_TEXT_RECORD,error,size);
    free(record);
    if(!ok) { if(!error[0]) snprintf(error,size,"The line could not be encoded");return false; }
    s->carea_talk=1;
    return true;
}
/* Spoken to: she turns to face the player and the original message box shows her line. */
static bool carea_claire_talk(HmbtnScenePreview *s,char *error,size_t size)
{
    HmbtnSession *g=s->session;
    HmbtnClaireStop cur,prev;
    carea_claire_clock(s,&cur,&prev);
    HmbtnVillager *v=&g->village.people[HMBTN_CLAIRE];
    const bool asleep=hmbtn_claire_asleep(&cur);
    const bool first=!(v->talk_flags&HMBTN_VILLAGER_TALKED_TODAY);
    const HmbtnFarmClock *c=&g->game.clock;
    const bool married=hmbtn_village_flag(&g->village,HMBTN_FLAG_CLAIRE_MARRIED);
    const char *text=hmbtn_claire_talk(&cur,c->hour,c->weekday,g->game.weather.today!=HMBTN_WEATHER_SUNNY,v->affection,married,first && !asleep,
        c->day*7u+c->hour+(s->carea_talks++));
    if(!carea_say(s,text,error,size)) return false;
    if(!asleep) {
        s->claire.facing=carea_facing_to(s->carea_x-s->claire.x,s->carea_y-s->claire.y);
        s->claire.anim=0;s->claire.frame=0;s->claire.talking=true;
        if(first) v->talk_flags|=HMBTN_VILLAGER_TALKED_TODAY|HMBTN_VILLAGER_DAILY_GAIN; /* the village counts it at the next dawn */
    } else s->claire.talking=false;
    SDL_Log("Claire talk: spot %s, hour %u, affection %u",hmbtn_claire_spot_name(cur.spot),c->hour,v->affection);
    return true;
}
static bool custom_area_switch(HmbtnScenePreview *s,const char *name,int x,int y)
{
    HmbtnCustomArea next;memset(&next,0,sizeof(next));
    if(!hmbtn_custom_area_load_default(s->data_root,name,&next)) { SDL_Log("Custom area '%s' could not be loaded",name);hmbtn_custom_area_free(&next);return false; }
    hmbtn_custom_area_free(&s->carea);
    s->carea=next;s->carea_key=-1;
    s->carea_x=x>=0 ? x : s->carea.spawn_x;s->carea_y=x>=0 ? y : s->carea.spawn_y;
    s->dirty=true;
    carea_claire_arrive(s);
    SDL_Log("Custom area '%s' entered",name);
    return true;
}
/* Door and exit transitions: kind 1 = walk through an opening door then fade, kind 2 = plain fade. */
/* Nearest piece of furniture the player can look at (-1 when none, or when the door is closer). */
static int carea_interact_index(const HmbtnScenePreview *s)
{
    int best=-1,best_d=0;
    for(int d=0;d<s->carea.door_count;++d) {
        const int dx=s->carea_x-s->carea.doors[d].x,dy=s->carea_y-s->carea.doors[d].y,reach=s->carea.doors[d].radius*3;
        if(dx*dx+dy*dy<=reach*reach) return -1;
    }
    for(int i=0;i<s->carea.interact_count;++i) {
        const int dx=s->carea_x-s->carea.interact[i].x,dy=s->carea_y-s->carea.interact[i].y,reach=s->carea.interact[i].radius*3;
        const int d=dx*dx+dy*dy;
        if(d<=reach*reach && (best<0 || d<best_d)) { best=i;best_d=d; }
    }
    return best;
}
static void custom_area_leave(HmbtnScenePreview *s);
static void custom_area_door_sound(HmbtnScenePreview *s,unsigned id)
{
    const HmbtnFarmSound *fx=hmbtn_farm_sound(id);
    if(fx) (void)hmbtn_sound_key_on(s->audio.sound,fx->bank==1 ? 2u : 0u,fx->program,fx->tone,fx->note,fx->volume);
}
/* Door and exit transitions: kind 1 = the door swings open, the player walks in, the door closes, then fade. */
static bool custom_area_trans_tick(HmbtnScenePreview *s,char *error,size_t size)
{
    HmbtnSession *g=s->session;
    (void)hmbtn_farm_clock_tick(&g->game.clock,false);
    const int t=s->carea_trans_t++;
    if(s->carea_trans==4) { /* fade out, then back to the farm */
        s->carea_fade=(float)(t+1)/14.0f;
        s->dirty=true;
        if(t>=13) { s->carea_trans=0;s->carea_fade=0;custom_area_leave(s);s->carea_post=14; }
        return hmbtn_title_audio_pump(&s->audio,error,size);
    }
    if(s->carea_trans==3) { /* fade in after arriving from the farm */
        s->carea_fade=1.0f-(float)(t+1)/14.0f;
        if(s->carea_fade<=0.0f) { s->carea_fade=0;s->carea_trans=0; }
        s->dirty=true;
        return hmbtn_title_audio_pump(&s->audio,error,size);
    }
    const bool door=s->carea_trans==1;
    const int turn_end=door ? 4 : 0,open_end=door ? turn_end+14 : 0,face_end=door ? open_end+5 : 0,walk_end=door ? face_end+12 : 0,fade_end=walk_end+14;
    s->carea_fade=0;
    if(t<turn_end) { /* turn to face the door first */
        if(t==0) { s->carea_walk_x=s->carea_x;s->carea_walk_y=s->carea_y;SDL_Log("Custom area door: turning at (%d,%d)",s->carea_x,s->carea_y); }
        s->carea_facing=2;s->carea_sprite=(HmbtnAnimationPlayer){0,2,0};
    } else if(t<open_end) {
        if(t==turn_end) custom_area_door_sound(s,0x16);
        hmbtn_world_props_set_door_open(true);
        s->carea_door=(float)(t-turn_end+1)/(float)(open_end-turn_end);
        if(t-turn_end<8) { /* step back out of the way of the outward swinging door */
            s->carea_facing=0;s->carea_x-=4;s->carea_y+=2;
            if(s->carea_sprite.animation!=1) s->carea_sprite=(HmbtnAnimationPlayer){1,0,0};
            if(!hmbtn_animation_tick(&s->player_animation,&s->carea_sprite,error,size)) return false;
        } else { s->carea_facing=2;s->carea_sprite=(HmbtnAnimationPlayer){0,2,0}; }
    } else if(t<face_end) { /* turned to the door again, then in */
        s->carea_door=1;s->carea_facing=2;s->carea_sprite=(HmbtnAnimationPlayer){0,2,0};
        s->carea_walk_x=s->carea_x;s->carea_walk_y=s->carea_y;
    } else if(t<walk_end) {
        const int n=t-face_end+1,steps=walk_end-face_end;
        s->carea_door=1;
        s->carea_x=s->carea_walk_x+(s->carea.door_x-s->carea_walk_x)*n/steps;
        s->carea_y=s->carea_walk_y+(s->carea.door_y-4-s->carea_walk_y)*n/steps;
        s->carea_facing=2;
        if(s->carea_sprite.animation!=3) s->carea_sprite=(HmbtnAnimationPlayer){3,0,0};
        if(!hmbtn_animation_tick(&s->player_animation,&s->carea_sprite,error,size)) return false;
    } else if(t<fade_end) {
        if(door && t==walk_end) custom_area_door_sound(s,0x4c);
        if(door) s->carea_door=1.0f-(float)(t-walk_end)/6.0f;
        if(s->carea_door<0) s->carea_door=0;
        s->carea_fade=(float)(t-walk_end+1)/14.0f;
        if(!door) s->carea_sprite=(HmbtnAnimationPlayer){0,(uint16_t)s->carea_facing,0};
    } else if(t==fade_end) {
        char name[32];snprintf(name,sizeof(name),"%s",s->carea_trans_target);
        hmbtn_world_props_set_door_open(false);s->carea_door=0;
        const bool to_parent=!door;
        char from[32];snprintf(from,sizeof(from),"%s",s->carea.name);
        const int px=to_parent ? s->carea.parent_x : -1,py=to_parent ? s->carea.parent_y : -1;
        if(!custom_area_switch(s,name,px,py)) { s->carea_trans=0;s->carea_fade=0;return true; }
        if(to_parent) {
            for(int d=0;d<s->carea.door_count;++d) if(!strcmp(s->carea.doors[d].target,from)) { hmbtn_custom_area_select_door(&s->carea,d);break; }
        }
        if(to_parent) { s->carea_facing=0;hmbtn_world_props_set_door_open(s->carea.door_target[0]!=0);s->carea_door=s->carea.door_target[0] ? 1.0f : 0.0f; }
        else s->carea_facing=2;
        s->carea_sprite=(HmbtnAnimationPlayer){0,(uint16_t)s->carea_facing,0};
        s->carea_fade=1;
    } else if(t<fade_end+15) {
        s->carea_fade=1.0f-(float)(t-fade_end)/14.0f;
        if(s->carea_fade<0) s->carea_fade=0;
        if(t-fade_end>6 && s->carea_door>0.0f) { s->carea_door-=0.125f;if(s->carea_door<=0.0f) { s->carea_door=0;hmbtn_world_props_set_door_open(false); } }
    } else { s->carea_trans=0;s->carea_fade=0;s->carea_door=0;hmbtn_world_props_set_door_open(false); }
    s->dirty=true;
    return hmbtn_title_audio_pump(&s->audio,error,size);
}
static void custom_area_begin_trans(HmbtnScenePreview *s,int kind,const char *target)
{
    s->carea_trans=kind;s->carea_trans_t=0;
    snprintf(s->carea_trans_target,sizeof(s->carea_trans_target),"%s",target);
}
static bool custom_area_tick(HmbtnScenePreview *s,HmbtnLogicalInput input,char *error,size_t size)
{
    HmbtnSession *g=s->session;
    bool leave=false;
    if(s->carea_talk) { /* a conversation: the clock waits, the message box has the controls */
        HmbtnMessage *m=&g->dialogue.message;
        (void)hmbtn_farm_clock_tick(&g->game.clock,true);
        const int sound=hmbtn_message_tick(m,input.pressed,input.held);
        if(sound>=0) hmbtn_sound_effect(s->audio.sound,(unsigned)sound);
        if(!hmbtn_ui_message_portrait(s->ui,m,error,size)) return false;
        if(m->phase==HMBTN_MESSAGE_CLOSED) { s->carea_talk=0;s->claire.talking=false; }
        s->dirty=true;
        return hmbtn_title_audio_pump(&s->audio,error,size);
    }
    carea_claire_update(s);
    if(s->carea_trans) return custom_area_trans_tick(s,error,size);
    (void)hmbtn_farm_clock_tick(&g->game.clock,false);
    if(g->game.clock.hour>=23) leave=true; /* the rest of the night belongs to the farm: no day rollover in here */
    const unsigned previous_facing=s->carea_facing;
    int next_x=s->carea_x,next_y=s->carea_y;
    bool moved=hmbtn_custom_area_step(&s->carea,&next_x,&next_y,input.held,&s->carea_facing,&leave);
    if(moved) {
        const int32_t to[3]={next_x,0,next_y};
        const int cdx=next_x-s->claire.x,cdy=next_y-s->claire.y,odx=s->carea_x-s->claire.x,ody=s->carea_y-s->claire.y;
        const bool into_claire=s->claire.present && s->claire.anim!=5 && cdx*cdx+cdy*cdy<90*90 && cdx*cdx+cdy*cdy<odx*odx+ody*ody;
        int gate=-1;
        if(leave && s->carea.gate_count) { /* an exit zone with gates: the nearest gate decides where it leads */
            long best=0;
            for(int i=0;i<s->carea.gate_count;++i) {
                const long gx=next_x-s->carea.gate[i].x,gy=next_y-s->carea.gate[i].y;
                const long r=s->carea.gate[i].radius;
                if(r>0 && gx*gx+gy*gy>r*r) continue;
                if(gate<0 || gx*gx+gy*gy<best) { gate=i;best=gx*gx+gy*gy; }
            }
        }
        const bool gate_closed=gate>=0 && !hmbtn_custom_area_exists(s->data_root,s->carea.gate[gate].target);
        if(gate_closed) { /* the neighbouring area is not built yet */
            if(!carea_say(s,"Gerbang ini menuju area yang belum dibuka.\nKembalilah nanti.",error,size)) return false;
            moved=false;leave=false;
        } else if(gate>=0) { /* open gate: it behaves like the parent exit, towards that area */
            snprintf(s->carea.parent,sizeof(s->carea.parent),"%s",s->carea.gate[gate].target);
            s->carea.parent_x=s->carea.gate[gate].tx;s->carea.parent_y=s->carea.gate[gate].ty;
        }
        if(gate_closed) { /* stay where we were */ }
        else if(into_claire || hmbtn_world_props_blocked((unsigned)s->carea.prop_area,to,g->game.clock.year,g->game.clock.season,g->game.clock.day)) { moved=false;leave=false; }
        else { s->carea_x=next_x;s->carea_y=next_y; }
    }
    if(moved) {
        const unsigned walk=s->carea_facing+((input.held&HMBTN_PAD_CIRCLE) ? 6u : 1u);
        if(s->carea_sprite.animation!=walk) s->carea_sprite=(HmbtnAnimationPlayer){(uint16_t)walk,0,0};
        if(!hmbtn_animation_tick(&s->player_animation,&s->carea_sprite,error,size)) return false;
    } else if(s->carea_sprite.animation!=0 || previous_facing!=s->carea_facing)
        s->carea_sprite=(HmbtnAnimationPlayer){0,(uint16_t)s->carea_facing,0};
    s->dirty=true;
    if(leave && s->carea.parent[0] && g->game.clock.hour<23) {
        custom_area_begin_trans(s,2,s->carea.parent);leave=false;
    } else if(!leave && s->claire.present && (input.pressed&HMBTN_PAD_CROSS)
            && (s->claire.x-s->carea_x)*(s->claire.x-s->carea_x)+(s->claire.y-s->carea_y)*(s->claire.y-s->carea_y)<=130*130) {
        if(!carea_claire_talk(s,error,size)) return false;
    } else if(!leave && (input.pressed&HMBTN_PAD_CROSS) && carea_interact_index(s)>=0) {
        if(!carea_say(s,s->carea.interact[carea_interact_index(s)].text,error,size)) return false;
    } else if(!leave && s->carea.door_count>0 && (input.pressed&HMBTN_PAD_CROSS)) {
        int near=-1,near_d=0;
        for(int d=0;d<s->carea.door_count;++d) {
            const int dx=s->carea_x-s->carea.doors[d].x,dy=s->carea_y-s->carea.doors[d].y,reach=s->carea.doors[d].radius*3,dd=dx*dx+dy*dy;
            if(dd<=reach*reach && (near<0 || dd<near_d)) { near=d;near_d=dd; }
        }
        if(near>=0) {
            hmbtn_custom_area_select_door(&s->carea,near);
            HmbtnClaireStop cur,prev;
            carea_claire_clock(s,&cur,&prev);
            const unsigned now=g->game.clock.hour*60u+g->game.clock.minute;
            if(carea_where(s)==HMBTN_CLAIRE_GARDEN && !hmbtn_claire_house_open(now,&cur)) { /* locked: she is out, or it is night */
                s->claire.talking=false;
                if(!carea_say(s,hmbtn_claire_locked_text(now),error,size)) return false;
            } else custom_area_begin_trans(s,1,s->carea.door_target);
        }
    }
    if(leave) custom_area_begin_trans(s,4,"");
    return hmbtn_title_audio_pump(&s->audio,error,size);
}
static void carea_shadow(uint8_t *view,int sx,int sy,int rx,int ry)
{
    if(rx<2 || ry<2) return;
    for(int yy=-ry;yy<=ry;++yy) for(int xx=-rx;xx<=rx;++xx) {
        const float d=(float)(xx*xx)/(float)(rx*rx)+(float)(yy*yy)/(float)(ry*ry);
        if(d>=1.0f) continue;
        const int px=sx+xx,py=sy+yy;
        if(px<0||py<0||px>=HMBTN_HD_WIDTH||py>=HMBTN_HD_HEIGHT) continue;
        const unsigned keep=256u-(unsigned)((1.0f-d)*120.0f);
        uint8_t *q=view+((size_t)py*HMBTN_HD_WIDTH+(size_t)px)*4;
        for(int c=0;c<3;++c) q[c]=(uint8_t)((q[c]*keep)>>8);
    }
}
static bool custom_area_draw(HmbtnScenePreview *s,SDL_Renderer *renderer,char *error,size_t size)
{
    const size_t hd_bytes=(size_t)HMBTN_HD_WIDTH*HMBTN_HD_HEIGHT*4;
    if(!s->hd_pixels) s->hd_pixels=malloc(hd_bytes);
    const int aw=hmbtn_area_w_(s->carea.width),ah=hmbtn_area_h_(s->carea.height);
    if(!s->carea_view) s->carea_view=malloc(hd_bytes);
    if(!s->hd_pixels || !s->carea_view) { snprintf(error,size,"Out of memory for custom area");return false; }
    /* Large areas scroll: the camera follows the player in whole low-resolution pixels. */
    int cam_x=s->carea_x-HMBTN_HD_WIDTH/2,cam_y=s->carea_y-HMBTN_HD_HEIGHT*5/8;
    if(cam_x>aw-HMBTN_HD_WIDTH) cam_x=aw-HMBTN_HD_WIDTH;
    if(cam_y>ah-HMBTN_HD_HEIGHT) cam_y=ah-HMBTN_HD_HEIGHT;
    if(cam_x<0) cam_x=0;
    if(cam_y<0) cam_y=0;
    cam_x-=cam_x%HMBTN_HD_SCALE;cam_y-=cam_y%HMBTN_HD_SCALE;
    if(!s->texture_hd) {
        s->texture_hd=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STREAMING,HMBTN_HD_WIDTH,HMBTN_HD_HEIGHT);
        if(!s->texture_hd) goto sdl_error;
        (void)SDL_SetTextureScaleMode(s->texture_hd,SDL_SCALEMODE_LINEAR);
    }
    const HmbtnFarmClock *clock=&s->session->game.clock;
    { /* only the visible window is blended (the whole picture is far too big to redo every minute) */
        float w[HMBTN_AREA_TIMES];
        hmbtn_custom_area_weights(clock->hour,clock->minute,w);
        hmbtn_custom_area_blend_window(&s->carea,w,s->carea_view,cam_x,cam_y,HMBTN_HD_WIDTH,HMBTN_HD_HEIGHT);
    }
    if(s->carea.dooropen && s->carea_door>0.0f) { /* the door swings outwards; drawn into the backdrop so the player stays in front */
        const float dp=s->carea_door>1.0f ? 1.0f : s->carea_door;
        const float th=dp*1.5f,cs=cosf(th),sn=sinf(th);
        const int hinge=s->carea.doorleaf_hinge,lw=s->carea.doorleaf_w>0 ? s->carea.doorleaf_w : 45;
        const float px=cs*(-(float)lw)+sn*(-0.95f*(float)lw),py=cs*(-0.29f*(float)lw)+sn*(0.33f*(float)lw);
        const unsigned shade=(unsigned)((1.0f-0.25f*dp)*256.0f);
        for(size_t i=0;i<(size_t)HMBTN_HD_WIDTH*HMBTN_HD_HEIGHT;++i) {
            const int dx=cam_x+(int)(i%HMBTN_HD_WIDTH),dy=cam_y+(int)(i/HMBTN_HD_WIDTH);
            const size_t src=((size_t)dy*(size_t)aw+(size_t)dx)*4;
            const unsigned al=s->carea.dooropen[src+3];
            if(al) for(int c=0;c<3;++c) s->carea_view[i*4+c]=(uint8_t)((s->carea.dooropen[src+c]*al+s->carea_view[i*4+c]*(255-al)+127)/255);
            if(s->carea.doorleaf && s->carea.doorleaf_left) { /* hinge on the left: the leaf swings out towards the viewer, to the lower left */
                const float fxe=(float)lw*(cs-0.9f*sn);       /* where the free edge ends up, relative to the hinge */
                const float lo=fxe<0.0f ? fxe : 0.0f,hi=fxe<0.0f ? 0.0f : fxe;
                const float rx=(float)(dx-hinge);
                if(rx<lo || rx>hi || (hi-lo)<1.0f) continue;
                const float u=rx/fxe;
                if(u<0.0f || u>1.0f) continue;
                const int sx=hinge+(int)(u*(float)lw),sy=dy-(int)(u*(float)lw*(0.29f*(cs-1.0f)+0.45f*sn));
                if(sx<0 || sx>=aw || sy<0 || sy>=ah) continue;
                const size_t ls=((size_t)sy*(size_t)aw+(size_t)sx)*4;
                const unsigned la=s->carea.doorleaf[ls+3];
                if(!la) continue;
                for(int c=0;c<3;++c) s->carea_view[i*4+c]=(uint8_t)((((s->carea.doorleaf[ls+c]*shade)>>8)*la+s->carea_view[i*4+c]*(255-la)+127)/255);
                continue;
            }
            if(!s->carea.doorleaf || dx>hinge || px>-1.0f) continue;
            const float u=(float)(hinge-dx)/(-px);
            if(u<0.0f || u>1.0f) continue;
            const int sx=hinge-(int)(u*(float)lw),sy=dy-(int)(u*(py+0.29f*(float)lw));
            if(sx<0 || sx>=aw || sy<0 || sy>=ah) continue;
            const size_t ls=((size_t)sy*(size_t)aw+(size_t)sx)*4;
            const unsigned la=s->carea.doorleaf[ls+3];
            if(!la) continue;
            for(int c=0;c<3;++c) s->carea_view[i*4+c]=(uint8_t)((((s->carea.doorleaf[ls+c]*shade)>>8)*la+s->carea_view[i*4+c]*(255-la)+127)/255);
        }
    }
    /* soft ground shadows under the feet of the player and of Claire */
    carea_shadow(s->carea_view,s->carea_x-cam_x,s->carea_y-cam_y,30*s->carea.player_scale/100,11*s->carea.player_scale/100);
    const bool claire_visible=s->claire.present && carea_where(s)>=0;
    if(claire_visible && s->claire.anim!=5) carea_shadow(s->carea_view,s->claire.x-cam_x,s->claire.y-cam_y,26,10);
    memset(s->pixels,0,FRAME_BYTES); /* alpha 0 = show the HD backdrop */
    /* Props and the player, back to front by feet height; props use backdrop pixels in x and z. */
    HmbtnHdMark marks[HMBTN_HD_MARKS];unsigned mark_count=0;
    struct { int y;int prop; } order[HMBTN_WORLD_PROPS_MAX+1];unsigned order_count=0;
    for(unsigned i=0;i<hmbtn_world_props_count();++i) {
        const HmbtnWorldProp *prop=hmbtn_world_props_get(i);
        if(prop->area!=(unsigned)s->carea.prop_area || !hmbtn_world_prop_image(i)
                || !hmbtn_world_prop_active(prop,clock->year,clock->season,clock->day)) continue;
        unsigned at=order_count++;
        while(at && order[at-1].y>prop->z) { order[at]=order[at-1];--at; }
        order[at].y=prop->z;order[at].prop=(int)i;
    }
    bool player_done=false,claire_done=!claire_visible;
    const HmbtnCustomImage *claire_image=claire_visible ? hmbtn_custom_sprite(HMBTN_CLAIRE,s->claire.facing,s->claire.anim,s->claire.anim ? s->claire.frame : s->claire.facing) /* idle keeps its facing in the frame */ : NULL;
    for(unsigned n=0;n<=order_count;++n) {
        const int limit=n==order_count ? INT32_MAX : order[n].y;
        for(;;) { /* actors standing further back than the next prop go first, nearest to the viewer last */
            const bool p_ready=!player_done && limit>s->carea_y,c_ready=!claire_done && limit>s->claire.y;
            if(!p_ready && !c_ready) break;
            if(c_ready && (!p_ready || s->claire.y<=s->carea_y)) {
                claire_done=true;
                if(claire_image) hmbtn_custom_image_draw(claire_image,(s->claire.x-cam_x)/HMBTN_HD_SCALE,(s->claire.y-cam_y)/HMBTN_HD_SCALE,s->pixels,320,240);
            } else {
                player_done=true;
                if(!hmbtn_animation_draw_scaled(&s->player_animation,s->player_atlas,&s->carea_sprite,(s->carea_x-cam_x)/HMBTN_HD_SCALE,
                        (s->carea_y-cam_y)/HMBTN_HD_SCALE,4096*s->carea.player_scale/100,s->pixels,320,240,FRAME_BYTES,error,size)) return false;
            }
        }
        if(n==order_count) break;
        const HmbtnWorldProp *prop=hmbtn_world_props_get((unsigned)order[n].prop);
        const HmbtnCustomImage *image=hmbtn_world_prop_image((unsigned)order[n].prop);
        const int fx=(prop->x-cam_x)/HMBTN_HD_SCALE,fy=(prop->z-cam_y)/HMBTN_HD_SCALE;
        if(image->hd && mark_count<HMBTN_HD_MARKS) {
            hmbtn_custom_image_draw_marked(image,fx,fy,s->pixels,320,240);
            marks[mark_count++]=(HmbtnHdMark){image,fx,fy};
        } else hmbtn_custom_image_draw(image,fx,fy,s->pixels,320,240);
    }
    static uint8_t nodlg[320*240*4],dlg_hd[HMBTN_HD_WIDTH*HMBTN_HD_HEIGHT*4];
    bool dlg_saved=false;
    if(s->carea_talk) {
        memcpy(nodlg,s->pixels,sizeof(nodlg));
        if(!hmbtn_new_game_ui_draw(s->ui,&s->session->dialogue,s->session->runtime.ticks,s->pixels,error,size)) return false;
    }
    hmbtn_hd_compose_base(s->pixels,marks,mark_count,s->carea_view,s->hd_pixels);
    if(s->carea_talk) { memcpy(dlg_hd,s->hd_pixels,sizeof(dlg_hd));dlg_saved=true; }
    if(s->carea.occlude) for(size_t i=0;i<(size_t)HMBTN_HD_WIDTH*HMBTN_HD_HEIGHT;++i) { /* buildings the player walks behind: put the picture back on top */
        const unsigned a=s->carea.occlude[(size_t)(cam_y+(int)(i/HMBTN_HD_WIDTH))*(size_t)aw+(size_t)(cam_x+(int)(i%HMBTN_HD_WIDTH))];
        if(!a) continue;
        for(int c=0;c<3;++c) s->hd_pixels[i*4+c]=(uint8_t)((s->carea_view[(size_t)(i)*4+c]*a+s->hd_pixels[i*4+c]*(255-a)+127)/255);
    }
    if(s->carea.occsort) for(size_t i=0;i<(size_t)HMBTN_HD_WIDTH*HMBTN_HD_HEIGHT;++i) { /* furniture: covers the player only while he stands behind it */
        const unsigned v=s->carea.occsort[(size_t)(cam_y+(int)(i/HMBTN_HD_WIDTH))*(size_t)aw+(size_t)(cam_x+(int)(i%HMBTN_HD_WIDTH))];
        if(!v || s->carea_y>=(int)v*(s->carea.occsort_scale>0 ? s->carea.occsort_scale : 4)) continue;
        for(int c=0;c<3;++c) s->hd_pixels[i*4+c]=s->carea_view[i*4+c];
    }
    if(s->carea.foreground) for(size_t i=0;i<(size_t)HMBTN_HD_WIDTH*HMBTN_HD_HEIGHT;++i) {
        const size_t src=((size_t)(cam_y+(int)(i/HMBTN_HD_WIDTH))*(size_t)aw+(size_t)(cam_x+(int)(i%HMBTN_HD_WIDTH)))*4;
        const unsigned a=s->carea.foreground[src+3];
        if(!a) continue;
        for(int c=0;c<3;++c) s->hd_pixels[i*4+c]=(uint8_t)((s->carea.foreground[src+c]*a+s->hd_pixels[i*4+c]*(255-a)+127)/255);
    }
    if(dlg_saved) { /* the text box always stays on top of the occluding scenery */
        for(size_t i=0;i<(size_t)HMBTN_HD_WIDTH*HMBTN_HD_HEIGHT;++i) {
            const size_t lo=((i/HMBTN_HD_WIDTH)/HMBTN_HD_SCALE*320+(i%HMBTN_HD_WIDTH)/HMBTN_HD_SCALE)*4;
            if(memcmp(&nodlg[lo],&s->pixels[lo],4)!=0) memcpy(&s->hd_pixels[i*4],&dlg_hd[i*4],4);
        }
    }
    for(int mk=0;mk<s->carea.marker_count;++mk) { /* "here" arrow: bobs above the spot, drawn over everything */
        const int bob=(int)(7.0f*sinf((float)s->session->runtime.ticks*0.11f));
        const int tx=s->carea.marker[mk].x-cam_x,ty=s->carea.marker[mk].y-cam_y-8+bob;
        for(int dy=-62;dy<=3;++dy) for(int dx=-26;dx<=26;++dx) {
            const int px=tx+dx,py=ty+dy;
            if(px<0 || py<0 || px>=HMBTN_HD_WIDTH || py>=HMBTN_HD_HEIGHT) continue;
            const int up=-dy; /* height above the tip */
            const bool head=up>=0 && up<=26 && abs(dx)<=up;
            const bool shaft=up>26 && up<=60 && abs(dx)<=8;
            const bool head_o=up>=-3 && up<=29 && abs(dx)<=up+3,shaft_o=up>26 && up<=63 && abs(dx)<=11;
            if(!(head_o||shaft_o)) continue;
            uint8_t *d=&s->hd_pixels[((size_t)py*HMBTN_HD_WIDTH+(size_t)px)*4];
            if(head||shaft) { d[0]=255;d[1]=(uint8_t)(205+(up>>2));d[2]=40; }
            else { d[0]=70;d[1]=40;d[2]=10; }
        }
    }
    if(s->carea_fade>0.0f) {
        const unsigned keep=(unsigned)((1.0f-(s->carea_fade>1.0f ? 1.0f : s->carea_fade))*256.0f);
        for(size_t i=0;i<(size_t)HMBTN_HD_WIDTH*HMBTN_HD_HEIGHT;++i) for(int c=0;c<3;++c) s->hd_pixels[i*4+c]=(uint8_t)((s->hd_pixels[i*4+c]*keep)>>8);
    }
    if(!SDL_UpdateTexture(s->texture_hd,NULL,s->hd_pixels,HMBTN_HD_WIDTH*4)) goto sdl_error;
    if(!SDL_SetRenderDrawColor(renderer,0,0,0,255) || !SDL_RenderClear(renderer)
            || !SDL_RenderTexture(renderer,s->texture_hd,NULL,NULL)) goto sdl_error;
    return true;
sdl_error:
    snprintf(error,size,"Cannot present custom area: %s",SDL_GetError());return false;
}
/* --dump-maps, part 2: every object of the area's models rendered alone (magenta background) into
 * <dir>/objects/area_N/obj_<model>_<object>.png, with area_N_objects.txt describing them. Local use only. */
static bool dump_objects(HmbtnScenePreview *s,const char *dir,unsigned area,char *error,size_t error_size)
{
    char path[700];
    snprintf(path,sizeof(path),"%s/objects",dir);SDL_CreateDirectory(path);
    snprintf(path,sizeof(path),"%s/objects/area_%u",dir,area);SDL_CreateDirectory(path);
    snprintf(path,sizeof(path),"%s/objects/area_%u_objects.txt",dir,area);
    FILE *list=fopen(path,"w");
    if(!list) { snprintf(error,error_size,"Cannot write %s",path);return false; }
    fprintf(list,"# model object vertices primitives  x0 x1  y0 y1  z0 z1  (world, incl. model position)  picture\n");
    bool ok=true;
    for(int mi=-1;ok && mi<HMBTN_SCENE_MODELS;++mi) {
        const HmbtnModel *m=mi<0 ? &s->scene.terrain : &s->scene.models[mi];
        if(!m->data || (mi>=0 && (s->scene.flags[mi]&0x9000u))) continue;
        const int32_t *pos=mi<0 ? (const int32_t[3]){0,0,0} : s->scene.position[mi];
        for(uint32_t o=0;ok && o<m->object_count;++o) {
            HmbtnModelObject obj;
            if(!hmbtn_model_object(m,o,&obj) || !obj.vertex_count || !obj.primitive_count) continue;
            int32_t lo[3]={INT32_MAX,INT32_MAX,INT32_MAX},hi[3]={INT32_MIN,INT32_MIN,INT32_MIN};
            for(uint32_t v=0;v<obj.vertex_count && v<0xffff;++v) {
                int32_t p[3];hmbtn_model_vertex(m,&obj,(uint16_t)v,p);
                for(int c=0;c<3;++c) { p[c]+=pos[c];if(p[c]<lo[c]) lo[c]=p[c]; if(p[c]>hi[c]) hi[c]=p[c]; }
            }
            const int32_t centre[3]={(lo[0]+hi[0])/2,(lo[1]+hi[1])/2,(lo[2]+hi[2])/2};
            const HmbtnCamera camera=scene_camera(s,centre);
            int minx=9999,maxx=-9999,miny=9999,maxy=-9999;
            for(int k=0;k<8;++k) {
                const int32_t corner[3]={k&1?hi[0]:lo[0],k&2?hi[1]:lo[1],k&4?hi[2]:lo[2]};
                int x,y;
                if(!hmbtn_model_project_point(&camera,corner,&x,&y)) continue;
                if(x<minx) minx=x;
                if(x>maxx) maxx=x;
                if(y<miny) miny=y;
                if(y>maxy) maxy=y;
            }
            const int w=maxx-minx+1,h=maxy-miny+1;
            if(w<4 || h<4 || w>316 || h>236) continue; /* ground-sized or degenerate */
            HmbtnModelInstance one={m,{pos[0],pos[1],pos[2]},{0,0,0},o,o+1};
            if(mi>=0) memcpy(one.angle,s->scene.angle[mi],sizeof(one.angle));
            for(size_t i=0;i<FRAME_BYTES;i+=4) { s->pixels[i]=255;s->pixels[i+1]=0;s->pixels[i+2]=255;s->pixels[i+3]=255; }
            if(!hmbtn_model_render_instances_attached(s->geometry,&one,1,s->atlas,&camera,NULL,0,NULL,0,s->pixels,
                    FRAME_BYTES,NULL,error,error_size)) { ok=false;break; }
            const int x0=minx<0?0:minx,y0=miny<0?0:miny,x1=maxx>319?319:maxx,y1=maxy>239?239:maxy;
            const int cw=x1-x0+1,ch=y1-y0+1;
            uint8_t *crop=malloc((size_t)cw*ch*4);
            if(!crop) { ok=false;snprintf(error,error_size,"Out of memory");break; }
            for(int y=0;y<ch;++y) memcpy(crop+(size_t)y*cw*4,s->pixels+((size_t)(y0+y)*320+x0)*4,(size_t)cw*4);
            snprintf(path,sizeof(path),"%s/objects/area_%u/obj_%d_%u.png",dir,area,mi+1,(unsigned)o);
            SDL_Surface *surface=SDL_CreateSurfaceFrom(cw,ch,SDL_PIXELFORMAT_RGBA32,crop,cw*4);
            if(surface) { (void)SDL_SavePNG(surface,path);SDL_DestroySurface(surface); }
            free(crop);
            fprintf(list,"%d %u %u %u  %d %d  %d %d  %d %d  %dx%d\n",mi+1,(unsigned)o,(unsigned)obj.vertex_count,
                (unsigned)obj.primitive_count,lo[0],hi[0],lo[1],hi[1],lo[2],hi[2],cw,ch);
        }
    }
    fclose(list);
    return ok;
}
/* --dump-maps, part 3: every terrain primitive (world coordinates, texture ids) for planning geometry edits. */
static bool dump_primitives(HmbtnScenePreview *s,const char *dir,unsigned area)
{
    char path[700];
    snprintf(path,sizeof(path),"%s/area_%u_prims.txt",dir,area);
    FILE *f=fopen(path,"w");
    if(!f) return false;
    const HmbtnModel *m=&s->scene.terrain;
    fprintf(f,"# object prim count flags page clut u0 v0 u1 v1 u2 v2 u3 v3 | x y z per vertex\n");
    for(uint32_t o=0;o<m->object_count;++o) {
        HmbtnModelObject obj;
        if(!hmbtn_model_object(m,o,&obj)) continue;
        size_t at=12+(size_t)obj.primitives;
        for(uint32_t j=0;j<obj.primitive_count;++j) {
            HmbtnModelPrimitive prim;
            if(!hmbtn_model_primitive(m,at,&prim)) break;
            at+=prim.bytes;
            fprintf(f,"%u %u %u %04x %04x %04x",(unsigned)o,(unsigned)j,(unsigned)prim.count,(unsigned)prim.flags,(unsigned)prim.page,(unsigned)prim.clut);
            for(unsigned k=0;k<4;++k) fprintf(f," %u %u",k<prim.count ? prim.uv[k][0] : 0u,k<prim.count ? prim.uv[k][1] : 0u);
            fprintf(f," |");
            for(unsigned k=0;k<prim.count;++k) {
                int32_t pos[3];hmbtn_model_vertex(m,&obj,prim.vertex[k],pos);
                fprintf(f," %d %d %d",pos[0],pos[1],pos[2]);
            }
            fputc('\n',f);
        }
    }
    fclose(f);
    return true;
}
/* --dump-maps: renders the whole terrain of the current area as one picture by stitching camera tiles.
 * <dir>/area_N.png plus area_N.txt (world <-> picture mapping, for placing new props). Local use only. */
bool hmbtn_scene_dump_map(HmbtnScenePreview *s,const char *dir,unsigned area,char *error,size_t error_size)
{
    int32_t lo[3]={INT32_MAX,INT32_MAX,INT32_MAX},hi[3]={INT32_MIN,INT32_MIN,INT32_MIN};
    const HmbtnModel *terrain=&s->scene.terrain;
    for(uint32_t o=0;o<terrain->object_count;++o) {
        HmbtnModelObject obj;
        if(!hmbtn_model_object(terrain,o,&obj)) continue;
        for(uint32_t v=0;v<obj.vertex_count && v<0xffff;++v) {
            int32_t p[3];hmbtn_model_vertex(terrain,&obj,(uint16_t)v,p);
            for(int c=0;c<3;++c) { if(p[c]<lo[c]) lo[c]=p[c]; if(p[c]>hi[c]) hi[c]=p[c]; }
        }
    }
    if(lo[0]>hi[0]) { snprintf(error,error_size,"Area %u has no terrain",area);return false; }
    const int32_t zero[3]={0,0,0};
    const HmbtnCamera ref=scene_camera(s,zero);
    int ox,oy,x1,y1,x2,y2;
    const int32_t ex[3]={1000,0,0},ez[3]={0,0,1000};
    if(!hmbtn_model_project_point(&ref,zero,&ox,&oy) || !hmbtn_model_project_point(&ref,ex,&x1,&y1)
            || !hmbtn_model_project_point(&ref,ez,&x2,&y2)) { snprintf(error,error_size,"Cannot project area %u",area);return false; }
    /* screen = origin + M * (x,z)/1000 */
    const double m00=x1-ox,m10=y1-oy,m01=x2-ox,m11=y2-oy,det=m00*m11-m01*m10;
    if(det==0) { snprintf(error,error_size,"Degenerate projection");return false; }
    const int32_t margin=500;
    const int32_t cx[4]={lo[0]-margin,hi[0]+margin,lo[0]-margin,hi[0]+margin},cz[4]={lo[2]-margin,lo[2]-margin,hi[2]+margin,hi[2]+margin};
    double minx=1e9,maxx=-1e9,miny=1e9,maxy=-1e9;
    for(int i=0;i<4;++i) {
        const double sx=m00*cx[i]/1000.0+m01*cz[i]/1000.0,sy=m10*cx[i]/1000.0+m11*cz[i]/1000.0;
        if(sx<minx) minx=sx;
        if(sx>maxx) maxx=sx;
        if(sy<miny) miny=sy;
        if(sy>maxy) maxy=sy;
    }
    const int W=(int)(maxx-minx)+1,H=(int)(maxy-miny)+1;
    if(W<=0 || H<=0 || W>6000 || H>6000) { snprintf(error,error_size,"Area %u picture too large (%dx%d)",area,W,H);return false; }
    uint8_t *canvas=calloc((size_t)W*H,4);
    if(!canvas) { snprintf(error,error_size,"Out of memory");return false; }
    HmbtnModelInstance instances[HMBTN_SCENE_INSTANCES];
    const unsigned model_count=hmbtn_scene_data_instances(&s->scene,instances);
    bool ok=true;
    for(int ty=0;ok && ty<H;ty+=120) for(int tx=0;ok && tx<W;tx+=160) {
        /* cell centre in screen space relative to the origin projection */
        const double sx=minx+tx+80,sy=miny+ty+60;
        const double wx=(sx*m11-sy*m01)/det*1000.0,wz=(sy*m00-sx*m10)/det*1000.0;
        const int32_t centre[3]={(int32_t)wx,0,(int32_t)wz};
        const HmbtnCamera camera=scene_camera(s,centre);
        for(size_t i=0;i<FRAME_BYTES;i+=4) { memcpy(s->pixels+i,s->image_slots.background,3);s->pixels[i+3]=255; }
        if(!hmbtn_model_render_instances_attached(s->geometry,instances,model_count,s->atlas,&camera,NULL,0,
                NULL,0,s->pixels,FRAME_BYTES,NULL,error,error_size)) { ok=false;break; }
        for(int y=0;y<120 && ty+y<H;++y) for(int x=0;x<160 && tx+x<W;++x)
            memcpy(canvas+((size_t)(ty+y)*W+tx+x)*4,s->pixels+((size_t)(60+y)*320+80+x)*4,4);
    }
    if(ok) {
        char path[640];
        SDL_CreateDirectory(dir);
        snprintf(path,sizeof(path),"%s/area_%u.png",dir,area);
        SDL_Surface *surface=SDL_CreateSurfaceFrom(W,H,SDL_PIXELFORMAT_RGBA32,canvas,W*4);
        if(!surface || !SDL_SavePNG(surface,path)) { snprintf(error,error_size,"Cannot write %s: %s",path,SDL_GetError());ok=false; }
        SDL_DestroySurface(surface);
        snprintf(path,sizeof(path),"%s/area_%u.txt",dir,area);
        FILE *f=ok ? fopen(path,"w") : NULL;
        if(f) {
            fprintf(f,"area %u\nterrain_x %d %d\nterrain_y %d %d\nterrain_z %d %d\npicture %d %d\n",area,lo[0],hi[0],lo[1],hi[1],lo[2],hi[2],W,H);
            fprintf(f,"# picture_x = %.3f + (%.5f*x + %.5f*z); picture_y = %.3f + (%.5f*x + %.5f*z)  (y=0 plane)\n",
                -minx,m00/1000.0,m01/1000.0,-miny,m10/1000.0,m11/1000.0);
            fclose(f);
        }
    }
    free(canvas);
    if(ok) ok=dump_objects(s,dir,area,error,error_size);
    if(ok) (void)dump_primitives(s,dir,area);
    return ok;
}
void hmbtn_scene_preview_describe_position(const HmbtnScenePreview *s,char *text,size_t size)
{
    const HmbtnIntroActor *p=&s->session->intro.player;
    snprintf(text,size,"area=%u  x=%d  y=%d  z=%d  facing=%u\nday=%u season=%u",(unsigned)s->session->area,
        p->position[0],p->position[1],p->position[2],(unsigned)p->facing,
        (unsigned)s->session->game.clock.day+1u,(unsigned)s->session->game.clock.season);
}
void hmbtn_scene_preview_adopt_history(HmbtnScenePreview *s,const char *path)
{ hmbtn_save_library_adopt(s->session,path); }
bool hmbtn_scene_preview_save_history(HmbtnScenePreview *s,const char *root,const char *slot,char *error,size_t size)
{ return hmbtn_save_library_write(root,slot,s->session,error,size); }
/* Claire among the villagers: where she stands in the original areas right now (inn terrace, beach). */
static bool carea_world_claire(const HmbtnScenePreview *s,int32_t at[3],unsigned *facing)
{
    if(!s->session->village_ready || !s->session->control.enabled || s->session->visit.active) return false;
    HmbtnClaireStop cur,prev;carea_claire_clock(s,&cur,&prev);
    const bool inn=cur.spot==HMBTN_SPOT_INN && s->session->area==48,beach=cur.spot==HMBTN_SPOT_BEACH && s->session->area==56;
    if(!inn && !beach) return false;
    at[0]=inn ? -1760 : -1576;at[1]=0;at[2]=inn ? -1626 : -1048;
    if(facing) *facing=s->wface ? s->wface-1 : inn ? 3u : 0u;
    return true;
}
bool hmbtn_scene_preview_tick(HmbtnScenePreview *s,HmbtnLogicalInput input,char *error,size_t error_size)
{
    if(!s) { snprintf(error,error_size,"Missing native scene");return false; }
    const uint32_t pressed=input.pressed,held=input.held;
    hmbtn_scene_slots_tick(&s->image_slots,s->atlas,s->session->menu.mode!=HMBTN_MENU_NONE
        || (s->opening && s->session->intro.script.boundary),s->session->village.flags[0x45]);
    if(s->carea_post>0) { --s->carea_post;s->dirty=true; }
    if(s->carea_pre) {
        s->dirty=true;
        if(++s->carea_pre>14) { s->carea_pre=0;custom_area_activate(s); }
        return hmbtn_title_audio_pump(&s->audio,error,error_size);
    }
    if(s->carea_active) return custom_area_tick(s,input,error,error_size);
    if(s->opening && !s->carea_active) { /* a chat with Claire out in the village */
        HmbtnSession *g=s->session;
        if(s->carea_talk) {
            HmbtnMessage *m=&g->dialogue.message;
            (void)hmbtn_farm_clock_tick(&g->game.clock,true);
            const int sound=hmbtn_message_tick(m,pressed,held);
            if(sound>=0) hmbtn_sound_effect(s->audio.sound,(unsigned)sound);
            if(!hmbtn_ui_message_portrait(s->ui,m,error,error_size)) return false;
            if(m->phase==HMBTN_MESSAGE_CLOSED) { s->carea_talk=0;s->wface=0; }
            s->dirty=true;
            return hmbtn_title_audio_pump(&s->audio,error,error_size);
        }
        int32_t at[3];
        if((pressed&HMBTN_PAD_CROSS) && g->menu.mode==HMBTN_MENU_NONE && !g->intro.script.boundary && carea_world_claire(s,at,NULL)) {
            const int64_t dx=g->intro.player.position[0]-at[0],dz=g->intro.player.position[2]-at[2];
            if(dx*dx+dz*dz<=450LL*450LL) {
                if(!carea_claire_talk(s,error,error_size)) return false;
                s->wface=1+((g->intro.player.facing+2u)&3u); /* she turns to look back at the player */
                s->dirty=true;
                return hmbtn_title_audio_pump(&s->audio,error,error_size);
            }
        }
    }
    if(!s->opening && (pressed&HMBTN_PAD_START)) reset_camera(s);
    if (s->session->menu.mode==HMBTN_MENU_NONE && (!s->opening || (!s->session->intro.message && !s->session->intro.script.boundary)))
        hmbtn_scene_data_tick(&s->scene);
    if (!s->opening || !s->session->intro.script.boundary) s->dirty = true;
    if (s->opening) {
        if (!s->session->intro.script.boundary && !runtime_tick(s,input,error,error_size)) return false;
        custom_area_check_entrance(s);
        return hmbtn_title_audio_pump(&s->audio,error,error_size);
    }
    int32_t dx = 0, dz = 0;
    if (held & HMBTN_PAD_UP) { dx -= 100; dz += 100; }
    if (held & HMBTN_PAD_DOWN) { dx += 100; dz -= 100; }
    if (held & HMBTN_PAD_RIGHT) { dx += 100; dz += 100; }
    if (held & HMBTN_PAD_LEFT) { dx -= 100; dz -= 100; }
    if (dx || dz) {
        s->centre_x += dx; s->centre_z += dz;
        if (s->centre_x < -16000) s->centre_x = -16000;
        if (s->centre_x > 16000) s->centre_x = 16000;
        if (s->centre_z < -16000) s->centre_z = -16000;
        if (s->centre_z > 16000) s->centre_z = 16000;
        s->dirty = true;
    }
    return !s->opening || hmbtn_title_audio_pump(&s->audio,error,error_size);
}
bool hmbtn_scene_preview_draw(HmbtnScenePreview *s,SDL_Renderer *renderer,char *error,size_t error_size)
{
    if(s->carea_active) return custom_area_draw(s,renderer,error,error_size);
    if(s->opening) { s->centre_x=s->session->intro.camera[0];s->centre_z=s->session->intro.camera[2]; }
    if (s->dirty) {
        for (size_t i = 0; i < FRAME_BYTES; i += 4) {
            memcpy(s->pixels+i,s->image_slots.background,3); s->pixels[i+3] = 255;
        }
        if (!s->opening || !s->session->intro.cell_actor) {
        const int32_t centre[3]={s->centre_x,s->opening ? s->session->intro.camera[1] : 0,s->centre_z};
        const HmbtnCamera camera=scene_camera(s,centre);
        HmbtnWorldSprite actors[512]; unsigned count = 0;
        if(s->session->area==0 && s->session->apiary.owned) {
            /* estate_items_restore / estate_code_lookup(ITEM_BEEHIVE).
             * The hive remains visible after today's honey was collected. */
            static const unsigned sprites[4]={0x14,0x1a,0x1a,0x0b};
            const bool event=s->session->visit.active && s->session->visit.event==277;
            const HmbtnAnimation *ani=event ? &s->event_prop_animation
                : hmbtn_estate_art_sprite(&s->estate_art,sprites[s->session->game.clock.season]);
            if(!ani || !ani->data) { snprintf(error,error_size,"Original beehive art unavailable");return false; }
            actors[count]=(HmbtnWorldSprite){ani,event ? s->mayor_atlas : s->estate_art.atlas,{0},{0},0,0};
            memcpy(actors[count++].position,hmbtn_farm_gather_record(0)->position,3*sizeof(int32_t));
        }
        if(s->session->area==80 && s->session->construction.house_level) for(unsigned i=0;i<8;++i) {
            if(!(s->session->game.cooking.utensils&(1u<<i))) continue;
            const HmbtnAnimation *ani=hmbtn_estate_art_sprite(&s->estate_art,4+i);
            if(!ani) { snprintf(error,error_size,"Missing original kitchen utensil art %u",i);return false; }
            actors[count]=(HmbtnWorldSprite){ani,s->estate_art.atlas,{0},{0},0,0};
            if(!hmbtn_estate_utensil_position(s->session->construction.house_level,i,actors[count].position)) return false;
            ++count;
        }
        for(unsigned i=0;i<HMBTN_GATHER_RECORDS;++i) {
            /* Apples remain part of the farm during scripted visits too.
             * Keep the established forage visibility in other areas. */
            if(!s->session->control.enabled && !(s->session->completion_reported && i>=1 && i<=3)) continue;
            const unsigned item=hmbtn_farm_gather_item(&s->session->gather,i,hmbtn_read_le16(s->section+2),s->session->game.clock.season);
            const int art=hmbtn_estate_item_art(item);
            const HmbtnAnimation *ani=art>=0 ? hmbtn_estate_art_sprite(&s->estate_art,(unsigned)art) : NULL;
            if(!item || !ani) continue;
            actors[count]=(HmbtnWorldSprite){ani,s->estate_art.atlas,{0},{0},0,0};
            memcpy(actors[count++].position,hmbtn_farm_gather_record(i)->position,sizeof(actors[0].position));
        }
        /* estate.c:estate_record_tables_refresh / estate_code_status and
         * estate_search_records: seasonal table bundles, original ANI 15..17
         * and projection offsets. Greenhouse availability is not implemented. */
        if(s->session->area==180 && s->session->game.clock.season<3) {
            for(unsigned i=0;i<HMBTN_GATHER_RECORDS;++i) {
                const HmbtnGatherRecord *record=hmbtn_farm_gather_record(i);
                if(record->location!=30 || record->item!=0x128+s->session->game.clock.season) continue;
                const HmbtnAnimation *ani=hmbtn_estate_art_sprite(&s->estate_art,15+s->session->game.clock.season);
                if(!ani || count>=512) { snprintf(error,error_size,"Original supermarket seed sprites unavailable");return false; }
                actors[count++]=(HmbtnWorldSprite){ani,s->estate_art.atlas,{0},
                    {record->position[0]+150,record->position[1]-100,record->position[2]-150},0,0};
            }
        }
        /* estate_items_restore/estate_code_status: the same stock record
         * changes from sprite 8 to 9; the cue removes it until this shop closes. */
        const unsigned rucksack=hmbtn_inventory_rucksack_offer(&s->session->game.inventory);
        if(s->session->area==180 && rucksack && !(s->session->feed_shop.rucksack && s->session->feed_shop.phase!=HMBTN_SHOP_OFF)) {
            for(unsigned i=0;i<HMBTN_GATHER_RECORDS;++i) {
                const HmbtnGatherRecord *record=hmbtn_farm_gather_record(i);
                if(record->location!=30 || !(record->flags&0x8000u)) continue;
                const HmbtnAnimation *ani=hmbtn_estate_art_sprite(&s->estate_art,8+rucksack-0x6d);
                if(!ani || count>=512) { snprintf(error,error_size,"Original supermarket rucksack sprite unavailable");return false; }
                actors[count++]=(HmbtnWorldSprite){ani,s->estate_art.atlas,{0},
                    {record->position[0]+150,record->position[1]-100,record->position[2]-150},0,0};
            }
        }
        if(s->session->area==180 && !s->session->game.basket.owned
                && !(s->session->feed_shop.basket && s->session->feed_shop.phase!=HMBTN_SHOP_OFF)) {
            const HmbtnGatherRecord *r=hmbtn_farm_gather_record(117);
            const HmbtnAnimation *ani=hmbtn_estate_art_sprite(&s->estate_art,24);
            if(!ani) { snprintf(error,error_size,"Original basket stock art unavailable");return false; }
            actors[count++]=(HmbtnWorldSprite){ani,s->estate_art.atlas,{0},{r->position[0]+150,r->position[1]-100,r->position[2]-150},0,0};
        }
        if(s->session->area==180 && !(s->session->feed_shop.fish_food && s->session->feed_shop.phase!=HMBTN_SHOP_OFF)) {
            for(unsigned i=0;i<HMBTN_GATHER_RECORDS;++i) {
                const HmbtnGatherRecord *r=hmbtn_farm_gather_record(i);if(r->location!=30 || r->item!=132) continue;
                const HmbtnAnimation *ani=hmbtn_estate_art_sprite(&s->estate_art,7);
                if(!ani || count>=512) { snprintf(error,error_size,"Original fish food stock art unavailable");return false; }
                actors[count++]=(HmbtnWorldSprite){ani,s->estate_art.atlas,{0},{r->position[0]+150,r->position[1]-100,r->position[2]-150},0,0};
            }
        }
        /* shop key 0x177 is the wrapping service; its stock stays published. */
        if(s->session->area==180) {
            const HmbtnGatherRecord *r=hmbtn_farm_gather_record(118);
            const HmbtnAnimation *ani=hmbtn_estate_art_sprite(&s->estate_art,10);
            if(!ani || count>=512) { snprintf(error,error_size,"Original gift wrap stock art unavailable");return false; }
            actors[count++]=(HmbtnWorldSprite){ani,s->estate_art.atlas,{0},
                {r->position[0]+150,r->position[1]-100,r->position[2]-150},0,0};
        }
        /* FLAG_ONLY never unpublishes the grocery stock during its hand cue. */
        if(s->session->area==180) for(unsigned i=0;i<HMBTN_GATHER_RECORDS;++i) {
            const HmbtnGatherRecord *r=hmbtn_farm_gather_record(i);
            if(r->location!=30) continue;
            for(unsigned j=0;hmbtn_grocery_stock(j);++j) {
                const HmbtnGroceryStock *stock=hmbtn_grocery_stock(j);
                if(stock->item!=r->item) continue;
                const HmbtnAnimation *ani=hmbtn_estate_art_sprite(&s->estate_art,stock->sprite);
                if(!ani || count>=512) { snprintf(error,error_size,"Original grocery stock art unavailable");return false; }
                actors[count++]=(HmbtnWorldSprite){ani,s->estate_art.atlas,{0},
                    {r->position[0]+150,r->position[1]-100,r->position[2]-150},0,0};
            }
        }
        const HmbtnBasket *basket=&s->session->game.basket;
        if(basket->owned && basket->placed && basket->area==s->session->area) {
            const HmbtnAnimation *ani;const HmbtnImageAtlas *atlas;
            if(!hmbtn_house_ui_picture_art(s->house_ui,s->data_root,100,&ani,&atlas,error,error_size)) return false;
            actors[count]=(HmbtnWorldSprite){ani,atlas,{0},{0},s->session->basket_action.bounce ? -3 : 0,0};
            memcpy(actors[count++].position,basket->position,sizeof(basket->position));
        }
        const HmbtnHorse *pony=&s->session->horse;
        if(pony->owned && !pony->in_event && pony->area==s->session->area) {
            if(!s->horse_art.animation[pony->adult].data) { snprintf(error,error_size,"Original pony sprite unavailable");return false; }
            actors[count]=(HmbtnWorldSprite){&s->horse_art.animation[pony->adult],s->horse_art.atlas[pony->adult],pony->actor.sprite,{0},0,0};
            memcpy(actors[count++].position,pony->actor.position,sizeof(pony->actor.position));
            if(pony->praise && hmbtn_new_game_ui_cue(s->ui,&actors[count],pony->actor.position,37,pony->praise,-30)) ++count;
        }
        const HmbtnDog *dog=&s->session->dog;
        if(dog->ball.placed && dog->ball.area==s->session->area) {
            const HmbtnAnimation *ani;const HmbtnImageAtlas *atlas;
            if(!hmbtn_house_ui_picture_art(s->house_ui,s->data_root,HMBTN_DOG_BALL,&ani,&atlas,error,error_size)) return false;
            actors[count]=(HmbtnWorldSprite){ani,atlas,{0},{0},0,0};
            memcpy(actors[count++].position,dog->ball.position,sizeof(dog->ball.position));
        }
        /* The geometry preview does not load gameplay actors or pet art. */
        if(s->opening && !dog->held && dog->area==s->session->area) {
            if(!s->dog_art.animation[dog->adult].data) { snprintf(error,error_size,"Original puppy sprite unavailable");return false; }
            actors[count]=(HmbtnWorldSprite){&s->dog_art.animation[dog->adult],s->dog_art.atlas[dog->adult],dog->actor.sprite,{0},0,0};
            memcpy(actors[count++].position,dog->actor.position,sizeof(dog->actor.position));
            if(dog->praise && hmbtn_new_game_ui_cue(s->ui,&actors[count],dog->actor.position,37,dog->praise,-20)) ++count;
        }
        for(unsigned i=0;i<HMBTN_HENS;++i) {
            const HmbtnHen *hen=&s->session->poultry.hens[i];
            if(hen->occupied && !hen->dead && !hen->held && hen->area==s->session->area && hen->stage!=HMBTN_HEN_EGG) {
                actors[count]=(HmbtnWorldSprite){hen->stage==HMBTN_HEN_CHICK ? &s->poultry_art.chick : &s->poultry_art.adult,
                    s->poultry_art.atlas,hen->actor.sprite,{0},0,0};
                memcpy(actors[count++].position,hen->actor.position,sizeof(actors[0].position));
                if(hen->praise && hmbtn_new_game_ui_cue(s->ui,&actors[count],hen->actor.position,37,hen->praise,-20)) ++count;
            }
            if(hen->occupied && hen->area==s->session->area && hen->stage==HMBTN_HEN_EGG) {
                const HmbtnAnimation *ani=hmbtn_estate_art_sprite(&s->estate_art,hen->golden_egg ? 6 : 5);
                if(ani) {
                    actors[count]=(HmbtnWorldSprite){ani,s->estate_art.atlas,{0},{0},0,0};
                    memcpy(actors[count++].position,hen->actor.position,sizeof(actors[0].position));
                }
            }
            const HmbtnCoopEgg *egg=&s->session->poultry.eggs[i];
            /* estate_code_lookup: the outdoor egg sprites are seasonal. */
            static const unsigned farm_egg[4]={0x16,0x1B,0x1B,0x0C};
            const int art=s->session->area==0 ? (int)(farm_egg[s->session->game.clock.season]+(egg->item==0xE8)) : hmbtn_estate_item_art(egg->item);
            const HmbtnAnimation *ani=art>=0 ? hmbtn_estate_art_sprite(&s->estate_art,(unsigned)art) : NULL;
            if(egg->item && egg->area==s->session->area && ani) {
                actors[count]=(HmbtnWorldSprite){ani,s->estate_art.atlas,{0},{0},0,0};
                memcpy(actors[count++].position,egg->position,sizeof(actors[0].position));
            }
        }
        for(unsigned i=0;i<HMBTN_LIVESTOCK;++i) {
            const HmbtnFarmAnimal *a=&s->session->livestock.animals[i];
            if(!a->occupied || a->dead || a->area!=s->session->area) continue;
            actors[count]=(HmbtnWorldSprite){&s->livestock_art.animation[hmbtn_livestock_pack(a)],s->livestock_art.atlas,a->actor.sprite,{0},0,hmbtn_livestock_scale(a)};
            memcpy(actors[count++].position,a->actor.position,sizeof(a->actor.position));
            if(a->praise && hmbtn_new_game_ui_cue(s->ui,&actors[count],a->actor.position,37,a->praise,-20)) ++count;
        }
        if(s->feed_block && (s->session->area==96 || s->session->area==112)) {
            const bool barn=s->session->area==96;const bool *bins=barn ? s->session->feed.barn : s->session->feed.coop;
            const unsigned capacity=barn ? 22 : 10;
            const uint32_t available=hmbtn_farm_feed_bins(s->section,0x2000,barn);
            for(unsigned i=0;i<capacity;++i) if(bins[i] && (available&(1u<<i))) {
                actors[count]=(HmbtnWorldSprite){&s->feed_art[barn ? 0 : 1],s->feed_atlas,{0},{0},0,0};
                hmbtn_farm_feed_position(barn,i,actors[count++].position);
            }
        }
        if((s->session->control.enabled || s->session->visit.active) && s->session->village_ready) for(unsigned id=1;id<37;++id) {
            if((s->session->village.event_actors[id] && s->session->visit.event!=289)
                    || (s->session->village.event_actor && s->session->village.event_actor_id==id)) continue;
            const HmbtnIntroActor *a=hmbtn_village_actor(&s->session->village,id);
            const HmbtnImageAtlas *atlas;
            const HmbtnAnimation *ani=hmbtn_village_art_actor(&s->village_art,id,&atlas);
            if(!a->visible || !ani) continue;
            actors[count]=(HmbtnWorldSprite){ani,atlas,a->sprite,{0},0,0,
                hmbtn_custom_sprite(id,a->facing,a->sprite.animation,a->sprite.frame)};
            memcpy(actors[count++].position,a->position,sizeof(a->position));
        }
        /* Claire among the villagers: at the inn terrace from 09:00 and on the beach from 16:00 (see docs/CLAIRE_LIFE.md). */
        {
            int32_t at[3];unsigned facing;
            if(count<500 && carea_world_claire(s,at,&facing)) {
                const HmbtnImageAtlas *atlas;char detail[256]={0};
                (void)hmbtn_village_art_ensure(&s->village_art,s->data_root,14,detail,sizeof(detail)); /* Mary's art stands in until her own sprite is installed */
                const HmbtnAnimation *ani=hmbtn_village_art_actor(&s->village_art,14,&atlas);
                if(ani) {
                    HmbtnGroundHit hit;
                    for(int yy=0;yy>=-2600;yy-=150) { int32_t probe[3]={at[0],yy,at[2]};if(hmbtn_ground_find(&s->scene.terrain,probe,0xC000,200,&hit)) { at[1]=hit.height;break; } }
                    actors[count]=(HmbtnWorldSprite){ani,atlas,(HmbtnAnimationPlayer){0,(uint16_t)facing,0},{0},0,0,hmbtn_custom_sprite(HMBTN_CLAIRE,facing,0,facing)};
                    memcpy(actors[count++].position,at,sizeof(at));
                }
            }
        }
        unsigned player_sprite=0;bool player_drawn=false;
        if (s->opening && s->session->intro.player.visible) {
            player_sprite=count;player_drawn=true;
            actors[count] = (HmbtnWorldSprite){s->session->intro.action_active ? &s->action_animation : s->session->first_visit_active ? &s->event_player_animation : &s->player_animation,
                s->session->intro.action_active ? s->action_atlas : s->session->first_visit_active ? s->mayor_atlas : s->player_atlas,s->session->intro.player.sprite,{0},0,0};
            memcpy(actors[count++].position,s->session->intro.player.position,sizeof(actors[0].position));
            if(!s->session->horse.riding) hmbtn_new_game_ui_cursor(s->ui,&actors[count++],s->session->intro.player.position,0);
        }
        if (s->opening) for (unsigned id = 1; id < HMBTN_VILLAGERS; ++id) {
            if(s->session->visit.event==289 && s->session->village.event_actors[id]) continue;
            const HmbtnIntroActor *actor = hmbtn_farm_intro_actor(&s->session->intro,(int32_t)id);
            const HmbtnImageAtlas *atlas=s->mayor_atlas;
            const HmbtnAnimation *animation=s->actor_animation[id].data ? &s->actor_animation[id]
                : s->session->visit.active && (s->session->visit.event==130 || s->session->visit.event==289 || s->session->visit.event==140) ? hmbtn_village_art_actor(&s->village_art,id,&atlas) : NULL;
            if (!actor || !actor->visible || !animation) continue;
            actors[count] = (HmbtnWorldSprite){animation,atlas,actor->sprite,{0},0,0,
                hmbtn_custom_sprite(id,actor->facing,actor->sprite.animation,actor->sprite.frame)};
            memcpy(actors[count++].position,actor->position,sizeof(actors[0].position));
            if (actor->marker != 1) hmbtn_new_game_ui_cursor(s->ui,&actors[count++],actor->position,actor->marker == 2);
        }
        for(unsigned i=0;i<hmbtn_world_props_count() && count<500;++i) {
            const HmbtnWorldProp *prop=hmbtn_world_props_get(i);
            const HmbtnCustomImage *image=hmbtn_world_prop_image(i);
            const HmbtnFarmClock *clock=&s->session->game.clock;
            if(!image || prop->area!=s->session->area || !hmbtn_world_prop_active(prop,clock->year,clock->season,clock->day)
                    || prop->x<s->centre_x-3600 || prop->x>=s->centre_x+3600
                    || prop->z>s->centre_z+3600 || prop->z<=s->centre_z-3600) continue;
            actors[count]=(HmbtnWorldSprite){&s->player_animation,s->player_atlas,{0},{prop->x,prop->y,prop->z},0,0,image};
            ++count;
        }
        if(s->opening && s->session->story.active) for(unsigned i=0;i<HMBTN_STORY_ACTORS;++i) {
            const HmbtnIntroActor *a=&s->session->story.actor[i];
            const unsigned id=s->session->story.actor_id[i];
            const HmbtnImageAtlas *atlas;
            /* Claire has no original art: Mary's stands in until her own sprite is installed. */
            const unsigned art_id=id<37 ? id : 14;
            char detail[256]={0};
            if(a->visible) (void)hmbtn_village_art_ensure(&s->village_art,s->data_root,art_id,detail,sizeof(detail));
            const HmbtnAnimation *ani=hmbtn_village_art_actor(&s->village_art,art_id,&atlas);
            if(!a->visible || !ani || count>=510) continue;
            actors[count]=(HmbtnWorldSprite){ani,atlas,a->sprite,{0},0,0,
                hmbtn_custom_sprite(id,a->facing,a->sprite.animation,a->sprite.frame)};
            memcpy(actors[count++].position,a->position,sizeof(a->position));
        }
        if(s->session->visit.active && s->session->visit.prop.visible) {
            if(!s->event_prop_animation.data || count>=512) {
                snprintf(error,error_size,"Staged event item art unavailable");return false;
            }
            actors[count]=(HmbtnWorldSprite){&s->event_prop_animation,s->mayor_atlas,{0},{0},0,0};
            memcpy(actors[count++].position,s->session->visit.prop.position,sizeof(s->session->visit.prop.position));
        }
        const uint16_t *layout = s->field_layout == 1 ? title_layout1_cells
            : s->field_layout == 2 ? title_layout2_cells : title_layout0_cells;
        const HmbtnFarmField *field=hmbtn_session_field_const(s->session);
        if(field) for(unsigned row=0;row<hmbtn_farm_field_rows(field);++row) for(unsigned col=0;col<hmbtn_farm_field_columns(field);++col) {
            int32_t position[3];hmbtn_farm_field_position(field,col,row,position);
            /* greenhouse_draw uses a +170/-170 anchor relative to result coords. */
            if(field->indoor) { position[0]+=170;position[2]-=170; }
            const int32_t x=position[0],z=position[2];
            if (x < s->centre_x-3600 || x >= s->centre_x+3600
                    || z > s->centre_z+3600 || z <= s->centre_z-3600) continue;
            const HmbtnFarmTile *tile=&field->cells[row*hmbtn_farm_field_columns(field)+col];
            if((s->session->control.enabled || s->session->first_visit_started)
                    && hmbtn_farm_crop_supported(tile->value) && tile->value!=0x36 && tile->kind) {
                unsigned sprite,anim;
                if(!(field->indoor ? hmbtn_estate_greenhouse_crop_look(tile->value,tile->kind,&sprite,&anim)
                        : hmbtn_estate_crop_look(tile->value,tile->kind,s->session->game.clock.season,&sprite,&anim))) continue;
                const HmbtnAnimation *ani=hmbtn_estate_art_sprite(&s->estate_art,sprite);
                if(!ani) { snprintf(error,error_size,"Original crop art unavailable");return false; }
                if(count>=512) { snprintf(error,error_size,"Field sprite capacity exceeded");return false; }
                actors[count++]=(HmbtnWorldSprite){ani,s->estate_art.atlas,{(uint16_t)anim,0,0},{x,0,z},0,0};
                continue;
            }
            unsigned art; int lift = 0;
            switch (s->session->control.enabled || s->session->first_visit_started ? tile->value : layout[row*45+col]) {
            case 0x3A: art = 0; break;
            case 0x16D: art = 1; lift = -10; break;
            case 0x170: art = 2; lift = -10; break;
            case 0x173: art = 3; lift = -15; break;
            case 0x3E: art = 4; break;
            case 0x3F: art = 5; break;
            case 0x40: art = 6; break;
            default: continue;
            }
            if (count >= 512) { snprintf(error,error_size,"Field sprite capacity exceeded"); return false; }
            actors[count++] = (HmbtnWorldSprite){&s->field_art[art],s->field_atlas,{0},{x,0,z},lift,0};
        }
        HmbtnModelInstance instances[HMBTN_SCENE_INSTANCES];
        if(field) for(unsigned i=0;i<HMBTN_FIELD_EFFECTS;++i) if(s->session->field_effects[i].active) {
            const HmbtnFieldEffect *e=&s->session->field_effects[i];
            if(count>=512) { snprintf(error,error_size,"Field effect capacity exceeded");return false; }
            const bool grass=e->art==HMBTN_FIELD_EFFECT_GRASS;
            const HmbtnAnimation *ani=grass ? hmbtn_estate_art_sprite(&s->estate_art,
                field->indoor ? 25 : s->session->game.clock.season==0 ? 14 : 19) : &s->field_art[e->art];
            if(!ani) { snprintf(error,error_size,"Original grass cut art unavailable");return false; }
            actors[count]=(HmbtnWorldSprite){ani,grass ? s->estate_art.atlas : s->field_atlas,{1,(uint16_t)(e->tick/3),0},{0},0,0};
            memcpy(actors[count++].position,e->position,sizeof(e->position));
        }
        HmbtnWorldAttachment attachment={0};unsigned attached=0;
        if(player_drawn && s->session->basket_action.phase!=HMBTN_BASKET_SHIP && s->session->event_item.phase!=HMBTN_EVENT_ITEM_RUCKSACK
                && !hmbtn_event_item_drinking(&s->session->event_item) && ((s->session->quick_ticks && s->session->quick_id) || s->session->house.inventory->held_item.id || s->session->fishing.shown || s->session->event_item.shown || s->session->farm_action.phase==HMBTN_FARM_MEDICINE)
                && !(s->session->fishing.phase==HMBTN_FISHING_EAT && s->session->intro.player.sprite.frame>=2)
                && !((s->session->event_item.phase==HMBTN_EVENT_ITEM_EAT || s->session->event_item.phase==HMBTN_EVENT_ITEM_USE_FOOD || s->session->event_item.phase==HMBTN_EVENT_ITEM_SERVE_FOOD)
                    && s->session->intro.player.sprite.frame>=2)) {
            int offset_x=-8,offset_y=-10;
            if(s->session->control.carrying_big && s->session->control.mode!=4) {
                static const int offset[4][2]={{-8,-10},{-6,-18},{6,-18},{8,-10}};
                offset_x=offset[s->session->intro.player.facing&3][0];offset_y=offset[s->session->intro.player.facing&3][1];
            }
            /* player_draw_carried_item fixes the tool-presentation direction
             * to zero, independent of the player's facing. */
            else if((s->session->fishing.shown || s->session->event_item.shown)
                    && s->session->event_item.phase!=HMBTN_EVENT_ITEM_TOOL) {
                static const int offsets[4][2]={{-8,-10},{-6,-18},{6,-18},{8,-10}};
                offset_x=offsets[s->session->intro.player.facing&3][0];offset_y=offsets[s->session->intro.player.facing&3][1];
            }
            else if(s->session->house.inventory->held_item.id && !(s->session->quick_ticks && s->session->quick_tool))
                hmbtn_farm_carried_offset(s->session->intro.player.facing,s->session->control.mode==4,&offset_x,&offset_y);
            attachment.sprite=player_sprite;attachment.screen_x=offset_x;attachment.screen_y=offset_y;
            const unsigned attached_item=s->session->event_item.shown ? s->session->event_item.shown
                : s->session->fishing.shown ? s->session->fishing.shown
                : s->session->quick_ticks && s->session->quick_id ? s->session->quick_id
                : s->session->farm_action.phase==HMBTN_FARM_MEDICINE ? s->session->house.inventory->equipped.id
                : s->session->house.inventory->held_item.id;
            if(attached_item==0x6d || attached_item==0x6e) {
                attachment.animation=hmbtn_estate_art_sprite(&s->estate_art,8+attached_item-0x6d);
                attachment.atlas=s->estate_art.atlas;
                if(s->estate_art.row!=8 || !attachment.animation) {
                    snprintf(error,error_size,"Original carried rucksack sprite unavailable");return false;
                }
            } else if(s->session->visit.active && ((s->session->visit.event==197 && attached_item==294) || (s->session->visit.event==286 && attached_item==101))) {
                /* item_art_address prefers the event's staged item ANI
                 * (0x926 Berry / 0x865 ball), with the event bank/palette. */
                attachment.animation=&s->event_prop_animation;attachment.atlas=s->mayor_atlas;
                if(!attachment.animation->data) { snprintf(error,error_size,"Original staged event item unavailable");return false; }
            } else if(!hmbtn_house_ui_picture_art(s->house_ui,s->data_root,attached_item,
                        &attachment.animation,&attachment.atlas,error,error_size)) return false;
            attached=1;
        }
        if(s->session->goddess.cue_active && s->session->goddess.cue_ticks && count<512
                && hmbtn_new_game_ui_cue(s->ui,&actors[count],s->session->intro.player.position,
                    s->session->goddess.cue,s->session->goddess.cue_ticks,-20)) ++count;
        const unsigned model_count = hmbtn_scene_data_instances(&s->scene,instances);
        if (!hmbtn_model_render_instances_attached(s->geometry,instances,model_count,s->atlas,&camera,actors,count,
                &attachment,attached,s->pixels,FRAME_BYTES,NULL,error,error_size)) return false;
        if(s->session->fishing.marker_visible) {
            int x,y;const HmbtnFishing *f=&s->session->fishing;
            const int32_t point[3]={f->marker[0]+150,f->marker[1]-100,f->marker[2]-150};
            if(hmbtn_model_project_point(&camera,point,&x,&y)) {
                if(f->phase==HMBTN_FISHING_RELEASE_FLIGHT) {
                    if(!hmbtn_house_ui_picture(s->house_ui,s->data_root,s->pixels,f->caught,x,y,error,error_size)) return false;
                } else {
                    const int bob=f->phase==HMBTN_FISHING_WAIT ? (int)(cos(f->bob_phase*6.283185307179586/4096)*4) : (int)(f->bob_frame&3u);
                    if(!hmbtn_ui_icon(s->ui,s->pixels,s->session->house.inventory->equipped.id==0x39 ? 28 : 27,0,x,y+bob,error,error_size)) return false;
                }
            }
        }
        if(s->session->intro.player_marker) {
            int x,y;const int32_t point[3]={s->session->intro.player.position[0]+150,s->session->intro.player.position[1]-100,s->session->intro.player.position[2]-150};
            if(hmbtn_model_project_point(&camera,point,&x,&y)
                    && !hmbtn_ui_icon(s->ui,s->pixels,14,(s->session->runtime.ticks/2)&1u,x,y-50,error,error_size)) return false;
        }
        for(unsigned i=0;i<3;++i) if(s->session->carry.thrown[i].item.id && s->session->carry.thrown[i].area==s->session->area) {
            const HmbtnThrownItem *t=&s->session->carry.thrown[i];int x,y;
            if(t->phase==HMBTN_THROWN_EGG_READY) continue;
            if(t->phase==2 && t->timer==3) continue; /* Original blink cadence. */
            const int32_t point[3]={t->position[0]+150,t->position[1]-100,t->position[2]-150};
            if(hmbtn_model_project_point(&camera,point,&x,&y)) {
                if(t->phase==HMBTN_THROWN_WATER || t->phase==HMBTN_THROWN_EGG_WATER) {
                    if(!hmbtn_ui_icon(s->ui,s->pixels,t->splash.animation,t->splash.frame,x,y,error,error_size)) return false;
                    continue;
                }
                const HmbtnAnimation *art;const HmbtnImageAtlas *atlas;
                if(!hmbtn_house_ui_picture_art(s->house_ui,s->data_root,t->item.id,&art,&atlas,error,error_size)) return false;
                const HmbtnAnimationPlayer picture={.animation=t->phase==2 ? 1 : 0};
                if(!hmbtn_animation_draw(art,atlas,&picture,x,y,s->pixels,320,240,FRAME_BYTES,error,error_size)) return false;
            }
        }
        }
        if (s->opening) {
            if (s->session->intro.cell_actor) {
                const HmbtnIntroActor *cell = hmbtn_farm_intro_actor(&s->session->intro,(int32_t)s->session->intro.cell_actor);
                if (!cell || s->session->intro.cell_actor > 4) { snprintf(error,error_size,"Invalid childhood illustration actor"); return false; }
                for (size_t i = 0; i < FRAME_BYTES; i += 4) memset(s->pixels+i,0,3);
                if (!hmbtn_animation_draw(&s->actor_animation[s->session->intro.cell_actor],s->mayor_atlas,
                        &cell->sprite,80,60,s->pixels,320,240,FRAME_BYTES,error,error_size)) return false;
            }
            if(s->session->completion_reported && hmbtn_world_outdoors(s->section,s->scene.terrain.size+0x2000))
                for(unsigned i=0;i<HMBTN_WEATHER_PARTICLES;++i) {
                    const HmbtnWeatherParticle *p=&s->session->weather_effects.particles[i];
                    if(p->sprite && p->delay<0 && p->x>=-16 && p->x<336 && p->y>=-16 && p->y<256
                        && !hmbtn_ui_icon(s->ui,s->pixels,p->sprite,p->frame,p->x,p->y,error,error_size)) return false;
                }
            /* main_draw_ots: weather sprites are in world OT; screen_fill_quad
             * is in otTags[1], rendered afterwards and before UI in otTags[0].
             * Apply original subtractive weather light to the blue palette too. */
            if(s->session->completion_reported && hmbtn_world_outdoors(s->section,s->scene.terrain.size+0x2000))
                hmbtn_daylight_apply(&s->session->daylight,s->pixels,FRAME_BYTES);
            const unsigned brightness = s->session->morning_fade ? 255*(45-s->session->morning_fade)/45 : s->session->overnight_tick ? 255*(45-s->session->overnight_tick)/45 : s->session->travel_tick ? (s->session->travel_tick<=11 ? 255*(11-s->session->travel_tick)/10 : 255*(s->session->travel_tick-11)/10) : s->session->sleep.active ? 255*(30-s->session->sleep.fade)/30 : hmbtn_farm_intro_brightness(&s->session->intro);
            for (size_t i = 0; i < FRAME_BYTES; ++i)
                if (i%4 != 3) s->pixels[i] = (uint8_t)((s->pixels[i]*brightness+(s->session->intro.fade_white ? 255*(255-brightness) : 0))/255);
            if(s->session->control.enabled && !s->session->travel_tick && !s->session->morning_fade && !s->session->overnight_tick && !hmbtn_house_ui_draw(s->house_ui,s->ui,&s->session->house,
                    s->data_root,s->session->runtime.ticks,s->pixels,error,error_size)) return false;
            if(s->session->menu.mode==HMBTN_MENU_RUCKSACK && !hmbtn_farm_menu_ui_draw(s->menu_ui,s->house_ui,s->ui,&s->session->menu,&s->session->house,&s->session->farm_action,
                    hmbtn_game_registration_const(&s->session->game),s->data_root,s->session->runtime.ticks,s->pixels,error,error_size)) return false;
            if(s->session->feed_shop.phase==HMBTN_SHOP_SELL_LIST || s->session->feed_shop.phase==HMBTN_SHOP_SELL_CONFIRM)
                for(size_t i=0;i<FRAME_BYTES;++i) if(i%4!=3) s->pixels[i]/=2;
            /* fade_start_{out,in}(20,1,2) is below the message/menu OT. */
            const unsigned clinic_shade=s->session->feed_shop.clinic_shade;
            if(clinic_shade) for(size_t i=0;i<FRAME_BYTES;++i) if(i%4!=3)
                s->pixels[i]=(uint8_t)(s->pixels[i]>clinic_shade ? s->pixels[i]-clinic_shade : 0);
            if(!hmbtn_feed_shop_ui_draw(&s->session->feed_shop,hmbtn_game_economy_const(&s->session->game),hmbtn_game_registration_const(&s->session->game),s->ui,s->pixels,s->session->runtime.ticks,error,error_size)) return false;
            if (!hmbtn_new_game_ui_draw(s->ui,s->session->animal_name_active ? &s->session->animal_name : s->session->feed_shop.phase==HMBTN_SHOP_NAME ? &s->session->feed_shop.editor : &s->session->dialogue,
                    s->session->runtime.ticks,s->pixels,error,error_size)) return false;
            if(!hmbtn_mine_ui_draw(&s->session->mine,s->ui,s->pixels,error,error_size)) return false;
            if(s->session->menu.mode==HMBTN_MENU_STATUS && !hmbtn_farm_menu_ui_draw(s->menu_ui,s->house_ui,s->ui,&s->session->menu,&s->session->house,&s->session->farm_action,
                    hmbtn_game_registration_const(&s->session->game),s->data_root,s->session->runtime.ticks,s->pixels,error,error_size)) return false;
        }
        /* The cooking fade covers the background, icons and message together.
         * Progress belongs to the game tick, never to frame presentation. */
        const unsigned cooking_shade=hmbtn_house_kitchen_shade(&s->session->house);
        if(cooking_shade) for(size_t i=0;i<FRAME_BYTES;++i) if(i%4!=3)
            s->pixels[i]=(uint8_t)(s->pixels[i]>cooking_shade ? s->pixels[i]-cooking_shade : 0);
        if(s->carea_pre || s->carea_post>0) {
            const int dark=s->carea_pre ? s->carea_pre : s->carea_post;
            const unsigned keep=255u-(unsigned)(dark*255/14>255 ? 255 : dark*255/14);
            for(unsigned i=0;i<320*240;++i) for(unsigned c=0;c<3;++c) s->pixels[i*4+c]=(uint8_t)(s->pixels[i*4+c]*keep/255u);
        }
        if(s->session->story.fade) { /* story fade to black, applied before the HD layer measures the grading */
            const unsigned keep=255u-(s->session->story.fade>255u ? 255u : s->session->story.fade);
            for(unsigned i=0;i<320*240;++i) for(unsigned c=0;c<3;++c) s->pixels[i*4+c]=(uint8_t)(s->pixels[i*4+c]*keep/255u);
        }
        unsigned hd_count=0;
        const HmbtnHdMark *hd_marks=hmbtn_model_renderer_marks(s->geometry,&hd_count);
        s->hd_active=false;
        if(hd_count && hd_marks && !(s->opening && s->session->intro.cell_actor)) {
            if(!s->hd_pixels) s->hd_pixels=malloc((size_t)HMBTN_HD_WIDTH*HMBTN_HD_HEIGHT*4);
            if(!s->texture_hd && s->hd_pixels) {
                s->texture_hd=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STREAMING,HMBTN_HD_WIDTH,HMBTN_HD_HEIGHT);
                if(s->texture_hd) (void)SDL_SetTextureScaleMode(s->texture_hd,SDL_SCALEMODE_LINEAR);
            }
            if(s->hd_pixels && s->texture_hd) {
                hmbtn_hd_compose(s->pixels,hd_marks,hd_count,s->hd_pixels);
                if(!SDL_UpdateTexture(s->texture_hd,NULL,s->hd_pixels,HMBTN_HD_WIDTH*4)) goto sdl_error;
                s->hd_active=true;
            }
        }
        if (!s->hd_active && !SDL_UpdateTexture(s->texture,NULL,s->pixels,320*4)) goto sdl_error;
        s->dirty = false;
    }
    if (!SDL_SetRenderDrawColor(renderer,0,0,0,255) || !SDL_RenderClear(renderer)
            || !SDL_RenderTexture(renderer,s->hd_active ? s->texture_hd : s->texture,NULL,NULL)) goto sdl_error;
    return true;
sdl_error:
    snprintf(error,error_size,"Cannot present scene preview: %s",SDL_GetError()); return false;
}

HmbtnSession *hmbtn_scene_preview_session(HmbtnScenePreview *s) { return s ? s->session : NULL; }
HmbtnSceneResources hmbtn_scene_preview_resources(HmbtnScenePreview *s)
{
    return (HmbtnSceneResources){s->section,s->schedule_block,&s->scene,s->data_root,s->ui,s->house_ui,s->menu_ui,
        &s->estate_art,&s->village_art,&s->audio,&s->xa,s->atlas};
}
bool hmbtn_scene_preview_load_area(HmbtnScenePreview *s,unsigned area,char *error,size_t size)
{ return load_area(s,s->data_root,area,error,size); }
void hmbtn_scene_preview_invalidate(HmbtnScenePreview *s) { if(s) s->dirty=true; }
bool hmbtn_scene_preview_rebind(HmbtnScenePreview *s,const uint8_t *data,size_t bytes,char *error,size_t size)
{
    if(!s || !data || !bytes) { snprintf(error,size,"Missing schedule resources");return false; }
    uint8_t *copy=malloc(bytes);HmbtnHouseUI *ui=hmbtn_house_ui_create();
    if(!copy || !ui) { free(copy);hmbtn_house_ui_destroy(ui);snprintf(error,size,"Cannot rebind host resources");return false; }
    memcpy(copy,data,bytes);
    if(!hmbtn_session_bind_schedules(s->session,copy,bytes)) { free(copy);hmbtn_house_ui_destroy(ui);return false; }
    free(s->schedule_block);s->schedule_block=copy;
    hmbtn_house_ui_destroy(s->house_ui);s->house_ui=ui;
    s->session->intro.ground=&s->scene.terrain;
    hmbtn_session_runtime_rebind(s->session);s->dirty=true;return true;
}
bool hmbtn_scene_preview_area_location(HmbtnScenePreview *s,unsigned area,unsigned *location,char *error,size_t size)
{
    unsigned logical,resource;uint8_t header[16];
    if(!location || !hmbtn_world_area_buildings(area,s->session->game.clock.season,s->session->poultry.upgraded,s->session->construction.house_level,s->session->construction.barn_level,s->session->construction.greenhouse,&logical,&resource)) return false;
    resource=hmbtn_makers_scene(&s->session->makers,logical,resource);
    if(!hmbtn_resource_read(s->data_root,"A_FILE/00_gf.bin",scene_sections[resource][0],header,sizeof(header),error,size)) return false;
    *location=hmbtn_read_le16(header+2);return true;
}

bool hmbtn_scene_preview_set_weather(HmbtnScenePreview *s,unsigned today,unsigned tomorrow)
{
    if(!s || today>=HMBTN_WEATHER_KINDS || tomorrow>=HMBTN_WEATHER_KINDS) return false;
    s->session->game.weather.today=today;s->session->game.weather.tomorrow=tomorrow;
    hmbtn_village_refresh_weather(&s->session->village);
    hmbtn_daylight_weather_select(&s->session->daylight,&s->session->game.clock,today);
    hmbtn_weather_effects_tick(&s->session->weather_effects,today,true);
    s->session->house.tv_dirty=true;s->dirty=true;return true;
}
