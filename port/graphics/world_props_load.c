#include "world_props_art.h"
#include "../game/world_props.h"
#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

static HmbtnCustomImage g_low[HMBTN_WORLD_PROPS_MAX],g_hd[HMBTN_WORLD_PROPS_MAX];
static bool g_has[HMBTN_WORLD_PROPS_MAX];

static void free_images(void)
{
    for(unsigned i=0;i<HMBTN_WORLD_PROPS_MAX;++i) {
        free((void *)g_low[i].rgba);free((void *)g_hd[i].rgba);
        memset(&g_low[i],0,sizeof(g_low[i]));memset(&g_hd[i],0,sizeof(g_hd[i]));g_has[i]=false;
    }
}

/* Loads a PNG, crops it to a multiple of 3 and builds the low-resolution copy (box filter). */
static bool load_prop_image(const char *path,HmbtnCustomImage *low,HmbtnCustomImage *hd)
{
    SDL_Surface *loaded=SDL_LoadPNG(path);
    if(!loaded) return false;
    SDL_Surface *c=SDL_ConvertSurface(loaded,SDL_PIXELFORMAT_RGBA32);SDL_DestroySurface(loaded);
    if(!c) return false;
    const int w=c->w/3*3,h=c->h/3*3;
    if(w<3 || h<3) { SDL_DestroySurface(c);return false; }
    uint8_t *big=malloc((size_t)w*h*4),*small=malloc((size_t)(w/3)*(h/3)*4);
    if(!big || !small) { free(big);free(small);SDL_DestroySurface(c);return false; }
    for(int y=0;y<h;++y) memcpy(big+(size_t)y*w*4,(const uint8_t *)c->pixels+(size_t)y*c->pitch,(size_t)w*4);
    SDL_DestroySurface(c);
    for(int y=0;y<h/3;++y) for(int x=0;x<w/3;++x) {
        unsigned sum[4]={0},weight=0;
        for(int dy=0;dy<3;++dy) for(int dx=0;dx<3;++dx) {
            const uint8_t *s=big+((size_t)(y*3+dy)*w+x*3+dx)*4;
            sum[0]+=s[0]*s[3];sum[1]+=s[1]*s[3];sum[2]+=s[2]*s[3];sum[3]+=s[3];weight+=s[3];
        }
        uint8_t *d=small+((size_t)y*(w/3)+x)*4;
        for(int k=0;k<3;++k) d[k]=weight ? (uint8_t)(sum[k]/weight) : 0;
        d[3]=(uint8_t)(sum[3]/9);
        if(d[3]<96) d[3]=0; /* crisp low-res silhouette, like the original sprites */
        else d[3]=255;
    }
    *low=(HmbtnCustomImage){w/3,h/3,w/6,h/3-1,small,hd};
    *hd=(HmbtnCustomImage){w,h,w/2,h-3,big,NULL};
    return true;
}

unsigned hmbtn_world_props_load(const char *extra_root,const char *set)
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
    free_images();
    for(unsigned i=0;i<n;++i) {
        char dir[640],path[700];
        SDL_snprintf(dir,sizeof(dir),"%s/custom_props/%s",roots[i],set);
        SDL_snprintf(path,sizeof(path),"%s/props.txt",dir);
        size_t size=0;char *text=SDL_LoadFile(path,&size);
        if(!text) continue;
        char *z=SDL_malloc(size+1);memcpy(z,text,size);z[size]=0;SDL_free(text);
        static HmbtnWorldProp list[HMBTN_WORLD_PROPS_MAX];
        const unsigned count=hmbtn_world_props_parse(z,list,HMBTN_WORLD_PROPS_MAX);
        SDL_free(z);
        for(unsigned k=0;k<count;++k) {
            SDL_snprintf(path,sizeof(path),"%s/%s",dir,list[k].image);
            g_has[k]=load_prop_image(path,&g_low[k],&g_hd[k]);
            if(!g_has[k]) SDL_Log("World props: cannot load %s",path);
        }
        hmbtn_world_props_set(list,count);
        SDL_Log("World props '%s': %u placed (from %s)",set,count,dir);
        return count;
    }
    hmbtn_world_props_set(NULL,0);
    return 0;
}

const HmbtnCustomImage *hmbtn_world_prop_image(unsigned index)
{ return index<HMBTN_WORLD_PROPS_MAX && g_has[index] ? &g_low[index] : NULL; }
