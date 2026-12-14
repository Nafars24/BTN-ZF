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
typedef enum { OP_SAY, OP_AUTOWALK, OP_WAIT, OP_PLACE, OP_FACE, OP_WALK, OP_HIDE, OP_FLAG, OP_END } Op;
/* Coordinates are relative to the anchor (the player's place when the scene
 * starts): f = units ahead along the player's facing, s = units to the side. */
typedef struct { Op op; unsigned actor; int a, b; const char *text; } Step;
enum { CLAIRE = 0, KAI = 1, DUKE = 2 };
enum { SPEED = 24 };
#define FLAG_CLAIRE_ARRIVED 1185u /* HMBTN_ORIGINAL_VILLAGE_FLAGS + 1: custom flag, saved with the village */

/* Original face banks (A_FILE/01_face.bin index), -1 = no portrait. Filled in once the
 * bank sheet from --dump-sprites is read. */
enum { NOFACE = -1, FACE_MC = NOFACE,
    FACE_KAI_SURPRISED = 166, FACE_KAI_WORRIED = 169,   /* Kai: banks 164..170 */
    FACE_DUKE_ALARMED = 134, FACE_DUKE_CALM = 133 };    /* Duke: banks 132..135 */
static const Step claire_arrival[] = {
    { OP_AUTOWALK, 0, 0, 0, NULL },       /* walk down the stairs to the shore, camera follows */
    { OP_PLACE, CLAIRE, 500, 0, NULL },
    { OP_FACE, CLAIRE, -1, 0, NULL },
    { OP_WAIT, 0, 40, 0, NULL },
    { OP_SAY, 0, FACE_MC, 0, "Ada seseorang... terbaring di atas pasir!" },
    { OP_SAY, 0, FACE_MC, 0, "Hei... kau bisa dengar aku?\n...Dia tidak menjawab. Napasnya lemah sekali." },
    { OP_PLACE, KAI, 500, 3400, NULL },
    { OP_WALK, KAI, 500, 450, NULL },
    { OP_SAY, KAI, FACE_KAI_SURPRISED, 0, "Hei, Kawan! Kau juga lihat itu? Dia terdampar, ya?!" },
    { OP_SAY, KAI, FACE_KAI_WORRIED, 0, "Jangan disentuh dulu! Aku panggil Duke. Tunggu di sini!" },
    { OP_WALK, KAI, 500, 3400, NULL },
    { OP_HIDE, KAI, 0, 0, NULL },
    { OP_WAIT, 0, 90, 0, NULL },
    { OP_SAY, 0, NOFACE, 0, "Beberapa saat kemudian..." },
    { OP_PLACE, DUKE, 500, -3400, NULL },
    { OP_WALK, DUKE, 500, -450, NULL },
    { OP_SAY, DUKE, FACE_DUKE_ALARMED, 0, "Astaga... dia masih bernapas." },
    { OP_SAY, DUKE, FACE_DUKE_CALM, 0, "Tak ada tanda pengenal. Hanya liontin aneh di lehernya." },
    { OP_SAY, DUKE, FACE_DUKE_CALM, 0, "Biar kubawa dia ke penginapan. Kau ikut, ya." },
    { OP_HIDE, CLAIRE, 0, 0, NULL },
    { OP_WALK, DUKE, 500, -3400, NULL },
    { OP_HIDE, DUKE, 0, 0, NULL },
    { OP_WAIT, 0, 30, 0, NULL },
    { OP_SAY, 0, FACE_MC, 0, "Siapa gadis itu...? Dan dari mana dia datang?" },
    { OP_FLAG, 0, (int)FLAG_CLAIRE_ARRIVED, 0, NULL },
    { OP_END, 0, 0, 0, NULL },
};
static const int heading[4][2] = {{0,-1},{-1,0},{0,1},{1,0}};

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
    for (int i = 0; i < 3; ++i) s->anchor[i] = player->position[i];
    s->look = player->facing & 3u;
    s->actor_id[CLAIRE] = 37; s->actor_id[KAI] = 25; s->actor_id[DUKE] = 21;
}
static const Step *step(const HmbtnStory *s) { return &claire_arrival[s->pc]; }
const char *hmbtn_story_pending_text(const HmbtnStory *s)
{ return s->active && s->say_pending && !s->say_open ? step(s)->text : NULL; }
int hmbtn_story_pending_face(const HmbtnStory *s) { return step(s)->a; }
void hmbtn_story_message_opened(HmbtnStory *s) { s->say_open = true; }
void hmbtn_story_message_closed(HmbtnStory *s) { s->say_open = false; s->say_pending = false; ++s->pc; s->timer = 0; }

static void place(HmbtnStory *s, HmbtnIntroActor *a, int f, int side)
{
    const int fx = heading[s->look][0], fz = heading[s->look][1];
    const int sx = heading[(s->look + 1) & 3][0], sz = heading[(s->look + 1) & 3][1];
    a->position[0] = s->anchor[0] + fx * f + sx * side;
    a->position[1] = s->anchor[1];
    a->position[2] = s->anchor[2] + fz * f + sz * side;
}
static unsigned face_toward(int dx, int dz)
{
    if ((dx < 0 ? -dx : dx) > (dz < 0 ? -dz : dz)) return dx < 0 ? 1u : 3u;
    return dz < 0 ? 0u : 2u;
}
bool hmbtn_story_tick(HmbtnStory *s, const HmbtnIntroActor *player, int *set_flag)
{
    *set_flag = -1;
    if (!s->active) return false;
    ++s->timer;
    /* walking frames for anyone moving */
    for (unsigned i = 0; i < HMBTN_STORY_ACTORS; ++i) {
        HmbtnIntroActor *a = &s->actor[i];
        if (a->velocity[0] || a->velocity[2]) {
            a->position[0] += a->velocity[0]; a->position[2] += a->velocity[2];
            a->sprite = (HmbtnAnimationPlayer){(uint16_t)(1 + a->facing), (uint16_t)((s->timer / 3) & 7u), 0};
        }
    }
    const Step *c = step(s);
    switch (c->op) {
    case OP_SAY: s->say_pending = true; break;
    case OP_AUTOWALK: {
        const int dx = player->position[0] - s->last[0], dz = player->position[2] - s->last[2];
        s->walking = true;
        if (s->timer > 1 && (dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz) < 2) ++s->still; else s->still = 0;
        for (int i = 0; i < 3; ++i) s->last[i] = player->position[i];
        if ((s->timer > 30 && s->still >= 10) || s->timer > 450) {
            s->walking = false; s->look = 3;
            for (int i = 0; i < 3; ++i) s->anchor[i] = player->position[i];
            printf("Story: walk ended at x=%d y=%d z=%d after %u ticks\n", player->position[0], player->position[1], player->position[2], s->timer);
            ++s->pc; s->timer = 0;
        }
        break;
    }
    case OP_WAIT: if (s->timer >= (unsigned)c->a) { ++s->pc; s->timer = 0; } break;
    case OP_PLACE: {
        HmbtnIntroActor *a = &s->actor[c->actor];
        memset(a->velocity, 0, sizeof(a->velocity)); place(s, a, c->a, c->b);
        a->visible = true; a->marker = 1;
        if (c->actor != CLAIRE) { /* newcomers face the spot they walk to */ a->facing = (s->look + (c->b > 0 ? 3u : 1u)) & 3u; }
        a->sprite = (HmbtnAnimationPlayer){0, (uint16_t)a->facing, 0}; ++s->pc; s->timer = 0; break;
    }
    case OP_FACE: {
        HmbtnIntroActor *a = &s->actor[c->actor];
        a->facing = (s->look + 2u) & 3u; a->sprite = (HmbtnAnimationPlayer){0, (uint16_t)a->facing, 0}; ++s->pc; break;
    }
    case OP_WALK: {
        HmbtnIntroActor *a = &s->actor[c->actor];
        HmbtnIntroActor goal = *a; place(s, &goal, c->a, c->b);
        const int dx = goal.position[0] - a->position[0], dz = goal.position[2] - a->position[2];
        const int adx = dx < 0 ? -dx : dx, adz = dz < 0 ? -dz : dz;
        if (adx <= SPEED && adz <= SPEED) { /* arrived */
            a->position[0] = goal.position[0]; a->position[2] = goal.position[2];
            memset(a->velocity, 0, sizeof(a->velocity));
            a->sprite = (HmbtnAnimationPlayer){0, (uint16_t)a->facing, 0}; ++s->pc; s->timer = 0; break;
        }
        a->facing = face_toward(dx, dz);
        a->velocity[0] = adx > SPEED ? (dx < 0 ? -SPEED : SPEED) : 0;
        a->velocity[2] = (!a->velocity[0] && adz > SPEED) ? (dz < 0 ? -SPEED : SPEED) : 0;
        break;
    }
    case OP_HIDE: s->actor[c->actor].visible = false; memset(s->actor[c->actor].velocity, 0, sizeof(s->actor[c->actor].velocity)); ++s->pc; s->timer = 0; break;
    case OP_FLAG: *set_flag = c->a; ++s->pc; break;
    case OP_END: s->active = false; return true;
    }
    return false;
}
