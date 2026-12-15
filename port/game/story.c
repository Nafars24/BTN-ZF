#include "story.h"
#include <stdio.h>
#include <string.h>

/* ---- text -> original glyph codes (see docs/STORY_TEXT.md) ---- */
static int glyph(unsigned char c)
{
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return 0x20 + (c - 'a');
    if (c >= '0' && c <= '9') return 0x40 + (c - '0');
    switch (c) {
    case ' ': return 0xFFD;
    case '?': return 0x62; case '!': return 0x63; case '.': return 0x6C;
    case ',': return 0x8C; case '-': return 0x60; case ':': return 0x66;
    case ';': return 0x67; case '(': return 0x6A; case ')': return 0x6B;
    case '\'': return 0x8D; case '"': return 0x8E;
    default: return 0xFFD;
    }
}
enum { LINE_CHARS = 30, PAGE_LINES = 4 };
bool hmbtn_story_encode(const char *text, int face_bank, uint8_t record[HMBTN_STORY_TEXT_RECORD])
{
    if (!text || !record) return false;
    memset(record, 0, HMBTN_STORY_TEXT_RECORD);
    record[0] = record[1] = record[2] = record[3] = 0xFF; /* no face/art bank */
    uint16_t words[1024];
    unsigned n = 0, col = 0, lines = 1;
    if (face_bank >= 0 && face_bank <= 0x1AF) { words[n++] = (uint16_t)(0xFEF - face_bank); words[n++] = 0xFF7; words[n++] = 0xFF4; }
    const unsigned limit = 1024 - 8;
    for (const char *p = text; *p;) {
        if (*p == '\n') { /* explicit break */
            if (lines >= PAGE_LINES) { words[n++] = 0xFFC; words[n++] = 0xFFFE; lines = 1; }
            else { words[n++] = 0xFFFE; ++lines; }
            col = 0; ++p; continue;
        }
        if (*p == ' ') { ++p; if (col) { words[n++] = 0xFFD; ++col; } if (n >= limit) return false; continue; }
        const char *q = p; unsigned len = 0;
        while (q[len] && q[len] != ' ' && q[len] != '\n') ++len;
        if (col && col + len > LINE_CHARS) { /* wrap before this word; drop trailing space */
            if (n && words[n-1] == 0xFFD) --n;
            if (lines >= PAGE_LINES) { words[n++] = 0xFFC; words[n++] = 0xFFFE; lines = 1; }
            else { words[n++] = 0xFFFE; ++lines; }
            col = 0;
        }
        for (unsigned i = 0; i < len; ++i) { words[n++] = (uint16_t)glyph((unsigned char)p[i]); ++col; if (n >= limit) return false; }
        p += len;
    }
    while (n && words[n-1] == 0xFFD) --n;
    words[n++] = 0xFFFF;
    for (unsigned i = 0; i < n; ++i) { record[0x1800 + i*2] = (uint8_t)words[i]; record[0x1800 + i*2 + 1] = (uint8_t)(words[i] >> 8); }
    return true;
}

/* ---- scene script ---- */
typedef enum { OP_SAY, OP_AUTOWALK, OP_WAIT, OP_PLACE, OP_POSE, OP_TURNTO, OP_GO, OP_ARRIVE, OP_FADE,
    OP_HIDE, OP_FLAG, OP_END, OP_CLAIRE_EARLY, OP_CLAIRE_LATE } Op;
/* Coordinates are relative to the anchor (the player's place when the walk to the shore
 * ended): f = units along the player's facing (toward the sea, away from the stairs),
 * s = units to the side (positive = toward the bottom-left of the screen). */
typedef struct { Op op; unsigned actor; int a, b; const char *text; } Step;
enum { CLAIRE = 0, KAI = 1, DOUG = 2 };
enum { SPEED = 24, POSE_LYING = 5 };
#define FLAG_CLAIRE_ARRIVED 1185u /* HMBTN_ORIGINAL_VILLAGE_FLAGS + 1: custom flag, saved with the village */

/* Original face banks (A_FILE/01_face.bin index), -1 = no portrait. */
enum { NOFACE = -1, FACE_MC = NOFACE,
    FACE_KAI_SURPRISED = 154, FACE_KAI_WORRIED = 157, FACE_KAI_CALM = 156,   /* Kai: banks 152..158 */
    FACE_DOUG_ALARMED = 33, FACE_DOUG_CALM = 32 };                           /* Doug (Ann's father): 32..36 */
/* Where people come from: the stairs lie behind the player (-f); Kai's beach house is up
 * the screen, toward back-right/back-left (f -2400, s -2400). */
static const Step claire_arrival[] = {
    { OP_CLAIRE_EARLY, 0, 0, 0, NULL },   /* on repeat runs she is already on the shore while the player is on the stairs */
    { OP_AUTOWALK, 0, 0, 0, NULL },       /* walk down the stairs to the shore, camera follows */
    { OP_CLAIRE_LATE, 0, 0, 0, NULL },    /* first run on this machine: placed where the walk ended */
    { OP_WAIT, 0, 40, 0, NULL },
    { OP_SAY, 0, FACE_MC, 0, "Ada seseorang... terbaring di atas pasir!" },
    { OP_SAY, 0, FACE_MC, 0, "Hei... kau bisa dengar aku?\n...Dia tidak menjawab. Napasnya lemah sekali." },
    { OP_PLACE, KAI, -2400, -2400, NULL },
    { OP_GO, KAI, 250, -450, NULL },
    { OP_ARRIVE, 0, 0, 0, NULL },
    { OP_TURNTO, KAI, 500, 0, NULL },
    { OP_SAY, KAI, FACE_KAI_SURPRISED, 0, "Hei, Kawan! Kau juga lihat itu? Dia terdampar, ya?!" },
    { OP_SAY, KAI, FACE_KAI_WORRIED, 0, "Jangan disentuh dulu! Aku panggil Doug di penginapan. Tunggu di sini!" },
    { OP_GO, KAI, -3400, -450, NULL },
    { OP_ARRIVE, 0, 0, 0, NULL },
    { OP_HIDE, KAI, 0, 0, NULL },
    { OP_FADE, 0, 255, 25, NULL },
    { OP_WAIT, 0, 40, 0, NULL },
    { OP_FADE, 0, 0, 25, NULL },
    { OP_PLACE, DOUG, -3400, 150, NULL },
    { OP_PLACE, KAI, -3400, -300, NULL },
    { OP_GO, DOUG, 250, 400, NULL },
    { OP_GO, KAI, 100, -450, NULL },
    { OP_ARRIVE, 0, 0, 0, NULL },
    { OP_TURNTO, DOUG, 500, 0, NULL },
    { OP_TURNTO, KAI, 500, 0, NULL },
    { OP_SAY, DOUG, FACE_DOUG_ALARMED, 0, "Astaga... dia masih bernapas." },
    { OP_SAY, DOUG, FACE_DOUG_CALM, 0, "Tak ada tanda pengenal. Hanya liontin aneh di lehernya." },
    { OP_SAY, KAI, FACE_KAI_CALM, 0, "Dari mana dia datang, ya? Lautnya tenang sekali pagi ini." },
    { OP_SAY, DOUG, FACE_DOUG_CALM, 0, "Biar kubawa dia ke penginapan. Kai, bantu aku." },
    { OP_FADE, 0, 255, 20, NULL },
    { OP_HIDE, CLAIRE, 0, 0, NULL },
    { OP_HIDE, DOUG, 0, 0, NULL },
    { OP_HIDE, KAI, 0, 0, NULL },
    { OP_WAIT, 0, 30, 0, NULL },
    { OP_FADE, 0, 0, 25, NULL },
    { OP_SAY, 0, FACE_MC, 0, "Siapa gadis itu...? Dan dari mana dia datang?" },
    { OP_FLAG, 0, (int)FLAG_CLAIRE_ARRIVED, 0, NULL },
    { OP_END, 0, 0, 0, NULL },
};
static const int heading[4][2] = {{0,-1},{-1,0},{0,1},{1,0}};

static char cache_dir[512];
void hmbtn_story_set_cache_dir(const char *dir) { snprintf(cache_dir, sizeof(cache_dir), "%s", dir ? dir : ""); }
static bool cache_path(char *out, size_t n) { if (!cache_dir[0]) return false; snprintf(out, n, "%sclaire_shore.txt", cache_dir); return true; }
/* start x z end x y z; valid when the start matches this run's start. */
static bool cache_read(const int32_t start[3], int32_t end[3])
{
    char path[640]; if (!cache_path(path, sizeof(path))) return false;
    FILE *f = fopen(path, "r"); if (!f) return false;
    int sx, sz, ex, ey, ez; const int n = fscanf(f, "%d %d %d %d %d", &sx, &sz, &ex, &ey, &ez); fclose(f);
    if (n != 5 || (sx - start[0]) > 100 || (sx - start[0]) < -100 || (sz - start[2]) > 100 || (sz - start[2]) < -100) return false;
    end[0] = ex; end[1] = ey; end[2] = ez; return true;
}
static void cache_write(const HmbtnStory *s, const int32_t end[3])
{
    char path[640]; if (!cache_path(path, sizeof(path))) return;
    FILE *f = fopen(path, "w"); if (!f) return;
    fprintf(f, "%d %d %d %d %d\n", s->start[0], s->start[2], end[0], end[1], end[2]); fclose(f);
}
bool hmbtn_story_debug_always=false;
bool hmbtn_story_claire_due(const bool *flags, unsigned area, unsigned season, unsigned day)
{
    if (hmbtn_story_debug_always) return flags && area == 56;
    return flags && !flags[FLAG_CLAIRE_ARRIVED] && area == 56 && season == 1 && day == 12; /* day is 0-based */
}
void hmbtn_story_begin(HmbtnStory *s, unsigned scene, const HmbtnIntroActor *player)
{
    memset(s, 0, sizeof(*s));
    s->active = true; s->scene = scene;
    /* The walk heads +x (pad right) from the top of the stairs. Everybody is placed relative to
     * the anchor, the spot where the walk ends; Claire lies 500 units ahead of it. */
    s->look = 3;
    for (int i = 0; i < 3; ++i) s->anchor[i] = s->start[i] = s->last[i] = player->position[i];
    printf("Story: start at x=%d y=%d z=%d\n", player->position[0], player->position[1], player->position[2]);
    int32_t c[5];
    if (cache_read(player->position, c)) {
        s->claire_known = true;
        s->anchor[0] = c[0]; s->anchor[1] = c[1]; s->anchor[2] = c[2];
        printf("Story: remembered shore spot x=%d y=%d z=%d\n", c[0], c[1], c[2]);
    }
    s->actor_id[CLAIRE] = 37; s->actor_id[KAI] = 25; s->actor_id[DOUG] = 6;
}
static const Step *step(const HmbtnStory *s) { return &claire_arrival[s->pc]; }
const char *hmbtn_story_pending_text(const HmbtnStory *s)
{ return s->active && s->say_pending && !s->say_open ? step(s)->text : NULL; }
int hmbtn_story_pending_face(const HmbtnStory *s) { return step(s)->a; }
void hmbtn_story_message_opened(HmbtnStory *s) { s->say_open = true; }
void hmbtn_story_message_closed(HmbtnStory *s) { s->say_open = false; s->say_pending = false; ++s->pc; s->timer = 0; }

static void place(const HmbtnStory *s, int32_t pos[3], int f, int side)
{
    const int fx = heading[s->look][0], fz = heading[s->look][1];
    const int sx = heading[(s->look + 1) & 3][0], sz = heading[(s->look + 1) & 3][1];
    pos[0] = s->anchor[0] + fx * f + sx * side;
    pos[1] = s->anchor[1];
    pos[2] = s->anchor[2] + fz * f + sz * side;
}
static unsigned face_toward(int dx, int dz)
{
    if ((dx < 0 ? -dx : dx) > (dz < 0 ? -dz : dz)) return dx < 0 ? 1u : 3u;
    return dz < 0 ? 0u : 2u;
}
static void idle(HmbtnIntroActor *a) { a->sprite = (HmbtnAnimationPlayer){0, (uint16_t)a->facing, 0}; }

/* Move one actor toward its goal along one axis at a time; true when it arrived. */
static bool move_actor(HmbtnStory *s, unsigned i)
{
    HmbtnIntroActor *a = &s->actor[i];
    const int dx = s->goal[i][0] - a->position[0], dz = s->goal[i][1] - a->position[2];
    const int adx = dx < 0 ? -dx : dx, adz = dz < 0 ? -dz : dz;
    if (adx <= SPEED && adz <= SPEED) {
        a->position[0] = s->goal[i][0]; a->position[2] = s->goal[i][1];
        memset(a->velocity, 0, sizeof(a->velocity)); idle(a);
        return true;
    }
    a->facing = face_toward(adx > SPEED ? dx : 0, adx > SPEED ? 0 : dz);
    a->velocity[0] = adx > SPEED ? (dx < 0 ? -SPEED : SPEED) : 0;
    a->velocity[2] = (!a->velocity[0] && adz > SPEED) ? (dz < 0 ? -SPEED : SPEED) : 0;
    a->position[0] += a->velocity[0]; a->position[2] += a->velocity[2];
    a->sprite = (HmbtnAnimationPlayer){(uint16_t)(1 + a->facing), (uint16_t)((s->timer / 3) & 7u), 0};
    return false;
}

bool hmbtn_story_tick(HmbtnStory *s, const HmbtnIntroActor *player, int *set_flag)
{
    *set_flag = -1;
    if (!s->active) return false;
    ++s->timer;
    for (unsigned i = 0; i < HMBTN_STORY_ACTORS; ++i)
        if (s->has_goal[i] && move_actor(s, i)) s->has_goal[i] = false;
    const Step *c = step(s);
    switch (c->op) {
    case OP_SAY: s->say_pending = true; break;
    case OP_AUTOWALK: {
        const int dx = player->position[0] - s->last[0], dz = player->position[2] - s->last[2];
        s->walking = true;
        if (s->timer > 1 && (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz) < 2) ++s->still; else s->still = 0;
        for (int i = 0; i < 3; ++i) s->last[i] = player->position[i];
        const bool arrived = s->claire_known && player->position[0] >= s->anchor[0];
        if ((s->timer > 30 && s->still >= 10) || s->timer > 450 || arrived) {
            s->walking = false;
            if (!s->claire_known) for (int i = 0; i < 3; ++i) s->anchor[i] = player->position[i];
            if (!arrived || !s->claire_known) cache_write(s, s->anchor);
            printf("Story: walk ended at x=%d y=%d z=%d after %u ticks\n", player->position[0], player->position[1], player->position[2], s->timer);
            ++s->pc; s->timer = 0;
        }
        break;
    }
    case OP_CLAIRE_EARLY:
        if (s->claire_known) {
            HmbtnIntroActor *a = &s->actor[CLAIRE];
            place(s, a->position, 500, 0); a->visible = true; a->marker = 1; a->facing = (s->look + 2u) & 3u;
            a->sprite = (HmbtnAnimationPlayer){POSE_LYING, 0, 0};
        }
        ++s->pc; s->timer = 0; break;
    case OP_CLAIRE_LATE:
        if (!s->claire_known) {
            HmbtnIntroActor *a = &s->actor[CLAIRE];
            place(s, a->position, 500, 0); a->visible = true; a->marker = 1; a->facing = (s->look + 2u) & 3u;
            a->sprite = (HmbtnAnimationPlayer){POSE_LYING, 0, 0};
        }
        ++s->pc; s->timer = 0; break;
    case OP_WAIT: if (s->timer >= (unsigned)c->a) { ++s->pc; s->timer = 0; } break;
    case OP_PLACE: {
        HmbtnIntroActor *a = &s->actor[c->actor];
        memset(a->velocity, 0, sizeof(a->velocity)); s->has_goal[c->actor] = false;
        place(s, a->position, c->a, c->b);
        a->visible = true; a->marker = 1;
        a->facing = c->actor == CLAIRE ? (s->look + 2u) & 3u : (s->look + 1u) & 3u;
        idle(a); ++s->pc; s->timer = 0; break;
    }
    case OP_POSE: { HmbtnIntroActor *a = &s->actor[c->actor]; a->sprite = (HmbtnAnimationPlayer){(uint16_t)c->a, 0, 0}; ++s->pc; break; }
    case OP_TURNTO: {
        HmbtnIntroActor *a = &s->actor[c->actor]; int32_t goal[3];
        place(s, goal, c->a, c->b);
        a->facing = face_toward(goal[0] - a->position[0], goal[2] - a->position[2]); idle(a); ++s->pc; break;
    }
    case OP_GO: {
        int32_t goal[3]; place(s, goal, c->a, c->b);
        s->goal[c->actor][0] = goal[0]; s->goal[c->actor][1] = goal[2]; s->has_goal[c->actor] = true; ++s->pc; break;
    }
    case OP_ARRIVE: {
        bool moving = false;
        for (unsigned i = 0; i < HMBTN_STORY_ACTORS; ++i) moving = moving || s->has_goal[i];
        if (!moving) { ++s->pc; s->timer = 0; }
        break;
    }
    case OP_FADE: {
        if (s->timer == 1) s->fade_from = s->fade;
        const unsigned total = c->b ? (unsigned)c->b : 1u;
        if (s->timer >= total) { s->fade = (unsigned)c->a; ++s->pc; s->timer = 0; }
        else s->fade = (unsigned)((int)s->fade_from + ((c->a - (int)s->fade_from) * (int)s->timer) / (int)total);
        break;
    }
    case OP_HIDE: s->actor[c->actor].visible = false; s->has_goal[c->actor] = false; ++s->pc; s->timer = 0; break;
    case OP_FLAG: *set_flag = c->a; ++s->pc; break;
    case OP_END: s->active = false; s->fade = 0; return true;
    }
    return false;
}
