#include "../game/custom_area.h"
#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *load_rgba(const char *const *roots,unsigned count,const char *name,const char *file,bool gray,int aw,int ah)
{
    /* Your own pictures (made from your disc) may sit in an earlier root than the area.txt that names them. */
    char path[512];SDL_Surface *s=NULL;
    for(unsigned r=0;r<count && !s;++r) {
        if(!roots[r]) continue;
        SDL_snprintf(path,sizeof(path),"%s/custom_areas/%s/%s",roots[r],name,file);
        s=SDL_LoadPNG(path);
    }
    if(!s) { SDL_Log("Custom area: cannot find %s/%s",name,file);return NULL; }
    SDL_Surface *c=SDL_ConvertSurface(s,SDL_PIXELFORMAT_RGBA32);SDL_DestroySurface(s);
    if(!c) return NULL;
    if(c->w!=aw || c->h!=ah) {
        SDL_Log("Custom area: %s must be %dx%d (is %dx%d)",path,aw,ah,c->w,c->h);
        SDL_DestroySurface(c);return NULL;
    }
    const size_t pixels=(size_t)aw*(size_t)ah;
    uint8_t *out=malloc(pixels*(gray ? 1 : 4));
    if(out) for(size_t i=0;i<pixels;++i) {
        const uint8_t *p=(const uint8_t *)c->pixels+(size_t)(i/(size_t)aw)*c->pitch+(i%(size_t)aw)*4;
        if(gray) out[i]=p[3]<128 ? 0 : p[0]; /* transparent = blocked */
        else memcpy(out+i*4,p,4);
    }
    SDL_DestroySurface(c);
    return out;
}

bool hmbtn_custom_area_load(const char *const *roots,unsigned count,const char *name,HmbtnCustomArea *area)
{
    for(unsigned r=0;r<count;++r) {
        if(!roots[r]) continue;
        char dir[512],path[600];
        SDL_snprintf(dir,sizeof(dir),"%s/custom_areas/%s",roots[r],name);
        SDL_snprintf(path,sizeof(path),"%s/area.txt",dir);
        size_t size=0;char *text=SDL_LoadFile(path,&size);
        if(!text) continue;
        char *z=SDL_malloc(size+1);memcpy(z,text,size);z[size]=0;SDL_free(text);
        const bool ok=hmbtn_custom_area_parse(z,area);SDL_free(z);
        if(!ok) { SDL_Log("Custom area %s: bad area.txt",path);continue; }
        area->mask=load_rgba(roots,count,name,area->mask_file,true,area->width,area->height);
        for(int i=0;i<HMBTN_AREA_TIMES;++i) if(area->file[i][0]) area->rgba[i]=load_rgba(roots,count,name,area->file[i],false,area->width,area->height);
        for(int d=0;d<area->door_count;++d) {
            if(area->doors[d].open_file[0]) area->doors[d].open=load_rgba(roots,count,name,area->doors[d].open_file,false,area->width,area->height);
            if(area->doors[d].leaf_file[0]) area->doors[d].leaf=load_rgba(roots,count,name,area->doors[d].leaf_file,false,area->width,area->height);
            const uint8_t *leaf=area->doors[d].leaf;const int hinge=area->doors[d].hinge;
            if(!leaf) continue;
            int minx=area->width,maxx=0; /* width of the cut-out leaf, counted from the hinge */
            for(int y=0;y<area->height;++y) {
                for(int x=0;x<area->width && x<minx;++x) if(leaf[((size_t)y*(size_t)area->width+(size_t)x)*4+3]) { minx=x;break; }
            }
            if(minx<hinge) area->doors[d].leaf_w=hinge-minx;
            else { /* hinge on the left edge: the leaf lies to the right of it */
                for(int y=0;y<area->height;++y) for(int x=area->width-1;x>maxx;--x) if(leaf[((size_t)y*(size_t)area->width+(size_t)x)*4+3]) { maxx=x;break; }
                area->doors[d].leaf_w=maxx>hinge ? maxx-hinge+1 : 0;
                area->doors[d].left=true;
            }
        }
        if(area->door_count) hmbtn_custom_area_select_door(area,0);
        if(area->foreground_file[0]) area->foreground=load_rgba(roots,count,name,area->foreground_file,false,area->width,area->height);
        if(area->occsort_file[0]) area->occsort=load_rgba(roots,count,name,area->occsort_file,true,area->width,area->height);
        if(area->occlude_file[0]) area->occlude=load_rgba(roots,count,name,area->occlude_file,true,area->width,area->height);
        if(!area->mask || !area->rgba[HMBTN_AREA_DAY]) { hmbtn_custom_area_free(area);continue; }
        SDL_Log("Custom area '%s' loaded from %s",area->name,dir);
        return true;
    }
    return false;
}

bool hmbtn_custom_area_load_default(const char *extra_root,const char *name,HmbtnCustomArea *area)
{
    const char *base=SDL_GetBasePath();
    char r[5][600];const char *roots[7];unsigned n=0;
    if(extra_root) roots[n++]=extra_root;
    if(base) {
        SDL_snprintf(r[0],sizeof(r[0]),"%s",base);
        SDL_snprintf(r[1],sizeof(r[1]),"%sassets",base);
        SDL_snprintf(r[2],sizeof(r[2]),"%s../assets",base);
        SDL_snprintf(r[3],sizeof(r[3]),"%s../../assets",base);
        SDL_snprintf(r[4],sizeof(r[4]),"%s../../../assets",base);
        for(int i=0;i<5;++i) roots[n++]=r[i];
    }
    roots[n++]="assets";
    return hmbtn_custom_area_load(roots,n,name,area);
}

bool hmbtn_custom_area_exists(const char *extra_root,const char *name)
{
    const char *base=SDL_GetBasePath();
    char r[6][700];unsigned n=0;
    if(extra_root) SDL_snprintf(r[n++],sizeof(r[0]),"%s",extra_root);
    if(base) {
        SDL_snprintf(r[n++],sizeof(r[0]),"%s",base);SDL_snprintf(r[n++],sizeof(r[0]),"%sassets",base);
        SDL_snprintf(r[n++],sizeof(r[0]),"%s../assets",base);SDL_snprintf(r[n++],sizeof(r[0]),"%s../../assets",base);SDL_snprintf(r[n++],sizeof(r[0]),"%s../../../assets",base);
    }
    for(unsigned i=0;i<n;++i) {
        char path[800];
        SDL_snprintf(path,sizeof(path),"%s/custom_areas/%s/area.txt",r[i],name);
        SDL_IOStream *f=SDL_IOFromFile(path,"rb");if(f) { SDL_CloseIO(f);return true; }
        SDL_snprintf(path,sizeof(path),"%s/%s/area.txt",r[i],name);
        f=SDL_IOFromFile(path,"rb");if(f) { SDL_CloseIO(f);return true; }
    }
    return false;
}
