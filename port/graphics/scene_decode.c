/* Serialized FarmModeScriptImage/FarmZoneModel from world/scene.h. */
#include "scene_decode.h"
#include "psx_data.h"
#include <stdio.h>
#include <string.h>

static int16_t signed_half(const uint8_t *p)
{
    const uint16_t v = hmbtn_read_le16(p);
    return (int16_t)(v < 32768 ? (int32_t)v : (int32_t)v-65536);
}
bool hmbtn_scene_data_open(HmbtnSceneData *s, const uint8_t *bytes, size_t size,
    char *error, size_t error_size)
{
    if (!s || !bytes || size < 0x200C) {
        snprintf(error,error_size,"Scene section is truncated"); return false;
    }
    memset(s,0,sizeof(*s));
    if (!hmbtn_model_open(&s->terrain,bytes+0x2000,size-0x2000,error,error_size)) return false;
    s->primitive_capacity = s->terrain.primitive_count;
    for (unsigned i = 0; i < HMBTN_SCENE_MODELS; ++i) {
        const uint8_t *p = bytes+0x948+i*44;
        const uint32_t flags = hmbtn_read_le32(p), offset = hmbtn_read_le32(p+4);
        if (flags > UINT16_MAX) goto invalid;
        s->flags[i] = (uint16_t)flags;
        if (flags&0x8000u) continue;
        if (offset > size-0x2000 || (offset&3u)) goto invalid;
        if (!hmbtn_model_open(&s->models[i],bytes+0x2000+offset,
                size-0x2000-offset,error,error_size)) return false;
        if(flags&0x4000u) {
            HmbtnModel from=s->models[i],to;
            const uint32_t key=hmbtn_read_le32(p+8), output=hmbtn_read_le32(p+12);
            if(key>size-0x2000 || output>size-0x2000 || (key&3u) || (output&3u)) goto invalid;
            if(!hmbtn_model_open(&to,bytes+0x2000+key,size-0x2000-key,error,error_size)
                    || !hmbtn_model_open(&s->models[i],bytes+0x2000+output,size-0x2000-output,error,error_size)) return false;
            if(!hmbtn_model_morph_bind(&s->models[i],&from,&to)) goto invalid;
        }
        for (unsigned axis = 0; axis < 3; ++axis) {
            s->position[i][axis] = signed_half(p+20+axis*2);
            s->angle[i][axis] = hmbtn_read_le16(p+28+axis*2);
            s->spin[i][axis] = signed_half(p+36+axis*2);
        }
        /* Initial slot 0 is visible; upgrade slots 1 and 2 are hidden. */
        if (flags&0x100u) {
            if (flags&15u) s->flags[i] |= 0x1000u;
            else s->flags[i] = (uint16_t)(s->flags[i]&~0x1000u);
        }
        /* Linked bed alternatives can become visible during sleep. Reserve
         * their decoded primitives as well as initially visible models. */
        if (!(s->flags[i]&0x1000u) || (flags&0x80u)) {
            if (s->models[i].primitive_count > 16384-s->primitive_capacity) goto invalid;
            s->primitive_capacity += s->models[i].primitive_count;
        }
    }
    return true;
invalid:
    snprintf(error,error_size,"Scene model flags or primitive capacity outside bounds"); return false;
}
void hmbtn_scene_data_tick(HmbtnSceneData *s)
{
    for (unsigned i = 0; i < HMBTN_SCENE_MODELS; ++i)
        if ((s->flags[i]&0xB000u) == 0x2000u)
            for (unsigned axis = 0; axis < 3; ++axis)
                s->angle[i][axis] = (uint16_t)((s->angle[i][axis]+s->spin[i][axis])&4095);
}
unsigned hmbtn_scene_data_instances(const HmbtnSceneData *s,
    HmbtnModelInstance instances[HMBTN_SCENE_INSTANCES])
{
    unsigned count = 0;
    /* scene_spin_entries runs before scroll_camera_draw; preserve tie ordering. */
    for (unsigned i = 0; i < HMBTN_SCENE_MODELS; ++i) {
        if (s->flags[i]&0x9000u) continue;
        instances[count] = (HmbtnModelInstance){&s->models[i],{0},{0},0,0,{0}}; /* object range must be zero = all objects */
        memcpy(instances[count].position,s->position[i],sizeof(instances[count].position));
        memcpy(instances[count].angle,s->angle[i],sizeof(instances[count].angle));
        ++count;
    }
    if (s->extra.data) instances[count++] = (HmbtnModelInstance){&s->extra,{0},{0},0,0,{0}};
    instances[count] = (HmbtnModelInstance){&s->terrain,{0},{0},0,0,{0}};
    /* Reborn: the added road replaces the terrain tiles under its footprint. */
    if (s->extra.data) { instances[count].cut[0] = 4800; instances[count].cut[1] = 5600; instances[count].cut[2] = -2000; instances[count].cut[3] = -800; }
    ++count;
    return count;
}

/* ---- Reborn: stone road branch (area 48) ------------------------------------
 * The road is a tiny extra TMD built from one real road quad of the area, so it
 * uses the original stone texture. It follows the terrain profile beside it:
 * kerb step, kerb top, slope, meadow plateau. */
static uint8_t road_bytes[2048];
static void put16(uint8_t *p, int v) { p[0] = (uint8_t)(v & 255); p[1] = (uint8_t)((v >> 8) & 255); }
bool hmbtn_scene_data_add_road(HmbtnSceneData *s)
{
    if (!s || s->extra.data) return false;
    const HmbtnModel *t = &s->terrain;
    /* Template: the two road quads beside x 4800..5200 at z -2800..-2400 / -2400..-2000
     * (flat, y 0, ordering flags 0). Season packs may use other texture pages, so the
     * page, palette and UV window are read from the quads instead of being hard-coded. */
    uint8_t tpl[44]; size_t tsz = 32; bool have_a = false, have_b = false;
    int ua0 = 0, ua1 = 0, ub0 = 0, ub1 = 0, vmin = 0, vmax = 0;
    unsigned flat_quads = 0; int base_y = 0;
    for (uint32_t o = 0; o < t->object_count; ++o) {
        HmbtnModelObject obj;
        if (!hmbtn_model_object(t, o, &obj)) continue;
        size_t at = 12 + (size_t)obj.primitives;
        for (uint32_t j = 0; j < obj.primitive_count; ++j) {
            HmbtnModelPrimitive p;
            if (!hmbtn_model_primitive(t, at, &p)) break;
            const size_t here = at; at += p.bytes;
            if (p.count != 4 || (p.bytes != 32 && p.bytes != 44)) continue;
            int32_t lo[3] = {INT32_MAX, INT32_MAX, INT32_MAX}, hi[3] = {INT32_MIN, INT32_MIN, INT32_MIN};
            for (unsigned k = 0; k < 4; ++k) {
                int32_t v[3]; hmbtn_model_vertex(t, &obj, p.vertex[k], v);
                for (unsigned a = 0; a < 3; ++a) { if (v[a] < lo[a]) lo[a] = v[a]; if (v[a] > hi[a]) hi[a] = v[a]; }
            }
            if (lo[1] != hi[1] || hi[0] - lo[0] != 400 || hi[2] - lo[2] != 400) continue;
            ++flat_quads;
            if (lo[0] >= 4800 && lo[2] <= -2000 && lo[2] >= -2800 && flat_quads <= 400) printf("Reborn: quad obj %u flags %04x x %d..%d y %d z %d..%d page %04x clut %04x\n", (unsigned)o, p.flags, lo[0], hi[0], lo[1], lo[2], hi[2], p.page, p.clut);
            if (lo[0] != 4800) continue;
            int umin = 255, umax = 0, vlo = 255, vhi = 0;
            for (unsigned k = 0; k < 4; ++k) {
                if (p.uv[k][0] < umin) umin = p.uv[k][0];
                if (p.uv[k][0] > umax) umax = p.uv[k][0];
                if (p.uv[k][1] < vlo) vlo = p.uv[k][1];
                if (p.uv[k][1] > vhi) vhi = p.uv[k][1];
            }
            if (lo[2] == -2800 && !have_a) { have_a = true; base_y = lo[1]; ua0 = umin; ua1 = umax; vmin = vlo; vmax = vhi; memcpy(tpl, t->data + here, p.bytes); tsz = p.bytes; }
            else if (lo[2] == -2400 && !have_b) { have_b = true; ub0 = umin; ub1 = umax; }
        }
    }
    if (!have_a || !have_b) {
        printf("Reborn: road branch skipped (road quads not found; %u flat quads, a=%d b=%d).\n", flat_quads, have_a, have_b);
        return false;
    }
    static const int xs[3] = {4800, 5200, 5600};
    static const int zs[5] = {-2000, -1900, -1600, -1200, -800};
    static const int ys[5] = {0, -40, -40, -120, -120};
    enum { NV = 15, NP = 16 };
    const size_t vert_at = 28, prim_at = vert_at + NV * 8, total = 12 + prim_at + NP * tsz;
    if (total > sizeof(road_bytes)) return false;
    memset(road_bytes, 0, sizeof(road_bytes));
    put16(road_bytes, 0x42); put16(road_bytes + 8, 1);
    uint8_t *tab = road_bytes + 12;
    put16(tab, (int)vert_at); put16(tab + 4, NV); put16(tab + 16, (int)prim_at); put16(tab + 20, NP);
    uint8_t *vb = tab + vert_at;
    for (int zi = 0; zi < 5; ++zi) for (int xi = 0; xi < 3; ++xi) {
        uint8_t *v = vb + (zi * 3 + xi) * 8;
        put16(v, xs[xi]); put16(v + 2, ys[zi] + base_y); put16(v + 4, zs[zi]);
    }
    uint8_t *pb = tab + prim_at;
    for (int seg = 0; seg < 4; ++seg) for (int col = 0; col < 2; ++col) for (int side = 0; side < 2; ++side) {
        uint8_t *q = pb + ((seg * 2 + col) * 2 + side) * tsz;
        memcpy(q, tpl, tsz);
        const size_t ioff = tsz == 44 ? 36 : 24;
        const int len = zs[seg + 1] - zs[seg];
        int dv = (vmax - vmin) * len / 400; if (dv < 4) dv = 4;
        const int uL = col ? ub0 : ua0, uR = col ? ub1 : ua1, v0 = vmin, v1 = vmin + dv;
        /* order: (xR,z0) (xL,z0) (xR,z1) (xL,z1), same winding as the main road */
        const int idx[4] = {seg * 3 + col + 1, seg * 3 + col, (seg + 1) * 3 + col + 1, (seg + 1) * 3 + col};
        const int uu[4] = {uR, uL, uR, uL}, vv[4] = {v0, v0, v1, v1};
        /* side 1 repeats the quad with reversed winding so it can never be back-face culled */
        static const int rev[4] = {1, 0, 3, 2};
        for (int kk = 0; kk < 4; ++kk) {
            const int k = side ? rev[kk] : kk;
            q[4 + kk * 4] = (uint8_t)uu[k]; q[5 + kk * 4] = (uint8_t)vv[k];
            put16(q + ioff + kk * 2, idx[k]);
        }
    }
    char error[160];
    HmbtnModel m;
    if (!hmbtn_model_open(&m, road_bytes, total, error, sizeof(error))) return false;
    if (m.primitive_count > 16384 - s->primitive_capacity) return false;
    static HmbtnModel road_model;
    road_model = m;
    s->extra = m; s->terrain.overlay = &road_model; s->primitive_capacity += m.primitive_count;
    printf("Reborn: road branch added to area 48 (%u primitives).\n", (unsigned)m.primitive_count);
    return true;
}
