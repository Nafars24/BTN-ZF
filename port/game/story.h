#ifndef HMBTN_STORY_H
#define HMBTN_STORY_H
/* Back To Nature Reborn: custom story scenes. A scene is a small data-driven
 * script (see story.c) layered on the exploration scene. It owns a few
 * temporary actors and shows Indonesian text through the original message box.
 * Nothing here reads or alters the original event bytecode. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "farm_intro.h"

enum { HMBTN_STORY_ACTORS = 3, HMBTN_STORY_TEXT_RECORD = 8192 };
typedef struct HmbtnStory {
    bool active;
    unsigned scene, pc, timer;
    bool say_pending;          /* A message record is wanted for the current step. */
    bool say_open;             /* The message is on screen. */
    bool walking;              /* The player is being walked by synthetic input (real exploration). */
    int32_t last[3];
    unsigned still;
    bool claire_known;         /* Claire was placed from the remembered shore spot before the walk. */
    int32_t start[3];
    int32_t goal[HMBTN_STORY_ACTORS][2];
    bool has_goal[HMBTN_STORY_ACTORS];
    unsigned fade, fade_from;  /* 0 = clear, 255 = black; drawn over the frame */
    int32_t anchor[3];
    unsigned look;             /* Player facing when the scene began (0..3). */
    unsigned actor_id[HMBTN_STORY_ACTORS];
    HmbtnIntroActor actor[HMBTN_STORY_ACTORS];
} HmbtnStory;

/* Story scene ids. */
enum { HMBTN_STORY_NONE = 0, HMBTN_STORY_CLAIRE_ARRIVAL = 1 };

/* Encode ASCII text (\n = new line, wrapped to the message box) as a 8192-byte
 * message record using the original font glyph codes. face_bank < 0: no portrait,
 * otherwise the original face bank (A_FILE/01_face.bin index) shown above the box. */
bool hmbtn_story_encode(const char *text, int face_bank, uint8_t record[HMBTN_STORY_TEXT_RECORD]);

/* Folder where the shore spot is remembered between runs (a few numbers in a text file). */
void hmbtn_story_set_cache_dir(const char *dir);
/* Debug (--story-test): Claire's arrival starts on any day, every time the beach is entered. */
extern bool hmbtn_story_debug_always;
/* True when the Claire arrival should start now (beach, summer 13, once). */
bool hmbtn_story_claire_due(const bool *village_flags, unsigned area, unsigned season, unsigned day);
void hmbtn_story_begin(HmbtnStory *s, unsigned scene, const HmbtnIntroActor *player);
/* Text for the pending message, or NULL. */
const char *hmbtn_story_pending_text(const HmbtnStory *s);
int hmbtn_story_pending_face(const HmbtnStory *s);
/* Mark the pending message as shown / finished. */
void hmbtn_story_message_opened(HmbtnStory *s);
void hmbtn_story_message_closed(HmbtnStory *s);
/* Advance the script by one tick (not while a message is open). Returns true
 * when the scene just finished; *set_flag receives a village flag to raise (or -1). */
bool hmbtn_story_tick(HmbtnStory *s, const HmbtnIntroActor *player, int *set_flag);
#endif
