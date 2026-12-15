#define _CRT_SECURE_NO_WARNINGS 1 /* MSVC: the manifest parser uses standard sscanf/strtok. */
#include "custom_sprites.h"
#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_CHARACTERS=16,MAX_VARIANTS=4,DIRECTIONS=4,PHASES=4 };
typedef struct Source { int width,height;uint8_t *rgba; } Source;
typedef struct Character {
    unsigned villager;
    char name[32];
    unsigned variant_count,height[MAX_VARIANTS];
    char variant_name[MAX_VARIANTS][64];
    int facing[4]; /* game facing -> direction index: 0 down,1 up,2 left,3 right */
    Source source[DIRECTIONS][PHASES];
    HmbtnCustomImage image[MAX_VARIANTS][DIRECTIONS][PHASES];
    /* "format strips": original animation layout. anim 0 = idle (frame = facing), anim 1..4 = walk per facing. */
    bool strips;
    unsigned anim_frames[6];
    Source anim_source[6][8];
    HmbtnCustomImage anim_image[MAX_VARIANTS][6][8];
} Character;
static Character characters[MAX_CHARACTERS];
static unsigned character_count,mode;
static bool loaded;

static int direction_index(const char *s)
{
    static const char *names[DIRECTIONS]={"down","up","left","right"};
    for(int i=0;i<DIRECTIONS;++i) if(!strcmp(s,names[i])) return i;
    return -1;
}

static bool load_png(const char *path,Source *out)
{
    SDL_Surface *loaded_surface=SDL_LoadPNG(path);
    if(!loaded_surface) return false;
    SDL_Surface *surface=SDL_ConvertSurface(loaded_surface,SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(loaded_surface);
    if(!surface) return false;
    out->width=surface->w;out->height=surface->h;
    out->rgba=SDL_malloc((size_t)surface->w*surface->h*4);
    if(!out->rgba) { SDL_DestroySurface(surface);return false; }
    for(int y=0;y<surface->h;++y)
        memcpy(out->rgba+(size_t)y*surface->w*4,(const uint8_t *)surface->pixels+(size_t)y*surface->pitch,(size_t)surface->w*4);
    SDL_DestroySurface(surface);
    return true;
}

/* Area-average (box) downscale on premultiplied alpha, then back to straight alpha. */
static bool scale_image(const Source *src,unsigned scaled_height,double factor,HmbtnCustomImage *out)
{
    (void)scaled_height;
    int w=(int)(src->width*factor+0.5),h=(int)(src->height*factor+0.5);
    if(w<1) w=1;
    if(h<1) h=1;
    uint8_t *pixels=SDL_calloc((size_t)w*h,4);
    if(!pixels) return false;
    for(int y=0;y<h;++y) for(int x=0;x<w;++x) {
        const double x0=x/factor,x1=(x+1)/factor,y0=y/factor,y1=(y+1)/factor;
        double sum[4]={0,0,0,0},weight=0;
        for(int sy=(int)y0;sy<src->height && sy<y1;++sy) {
            const double wy=(sy+1<y1 ? sy+1 : y1)-(sy>y0 ? sy : y0);
            for(int sx=(int)x0;sx<src->width && sx<x1;++sx) {
                const double wx=(sx+1<x1 ? sx+1 : x1)-(sx>x0 ? sx : x0);
                const double a=src->rgba[((size_t)sy*src->width+sx)*4+3]/255.0,k=wx*wy;
                const uint8_t *p=&src->rgba[((size_t)sy*src->width+sx)*4];
                sum[0]+=p[0]*a*k;sum[1]+=p[1]*a*k;sum[2]+=p[2]*a*k;sum[3]+=a*k;weight+=k;
            }
        }
        uint8_t *d=&pixels[((size_t)y*w+x)*4];
        if(weight>0 && sum[3]>0) {
            for(int c=0;c<3;++c) d[c]=(uint8_t)(sum[c]/sum[3]+0.5);
            d[3]=(uint8_t)(sum[3]/weight*255+0.5);
        }
    }
    out->width=w;out->height=h;out->anchor_x=w/2;out->anchor_y=h;out->rgba=pixels;
    return true;
}

/* Art is often exported with empty rows under the feet; the feet are where the lowest opaque
 * pixel of the whole set is, so every frame of a variant shares that anchor. */
static void fit_feet(HmbtnCustomImage **images,unsigned count)
{
    int pad=1<<20;
    for(unsigned i=0;i<count;++i) {
        const HmbtnCustomImage *im=images[i];
        if(!im->rgba) continue;
        int p=im->height;
        for(int y=im->height-1;y>=0;--y) {
            bool any=false;
            for(int x=0;x<im->width && !any;++x) any=im->rgba[((size_t)y*im->width+x)*4+3]>40;
            if(any) { p=im->height-1-y;break; }
        }
        if(p<pad) pad=p;
    }
    if(pad==(1<<20)) return;
    for(unsigned i=0;i<count;++i) images[i]->anchor_y=images[i]->height-pad;
}

static void free_character(Character *c)
{
    for(int d=0;d<DIRECTIONS;++d) for(int p=0;p<PHASES;++p) {
        SDL_free(c->source[d][p].rgba);
        for(unsigned v=0;v<MAX_VARIANTS;++v) SDL_free((void *)c->image[v][d][p].rgba);
    }
    for(int a=0;a<6;++a) for(int f=0;f<8;++f) {
        SDL_free(c->anim_source[a][f].rgba);
        for(unsigned v=0;v<MAX_VARIANTS;++v) SDL_free((void *)c->anim_image[v][a][f].rgba);
    }
    memset(c,0,sizeof(*c));
}

static bool load_character(const char *folder,const char *name)
{
    char path[1024];
    snprintf(path,sizeof(path),"%s/%s/manifest.txt",folder,name);
    size_t size=0;char *text=SDL_LoadFile(path,&size);
    if(!text) return false;
    if(character_count>=MAX_CHARACTERS) { SDL_free(text);return false; }
    Character *c=&characters[character_count];
    memset(c,0,sizeof(*c));
    snprintf(c->name,sizeof(c->name),"%s",name);
    for(int i=0;i<4;++i) c->facing[i]=(int[]){1,2,0,3}[i];
    bool have_villager=false,ok=true;
    for(char *line=strtok(text,"\r\n");line && ok;line=strtok(NULL,"\r\n")) {
        char a[64]={0},b[64]={0},file[256]={0};unsigned n=0,m=0;
        if(*line=='#') continue;
        if(sscanf(line,"villager %u",&n)==1) { c->villager=n;have_villager=true; }
        else if(sscanf(line,"variant %63s %u",a,&n)==2 && c->variant_count<MAX_VARIANTS && n>=8 && n<=480) {
            snprintf(c->variant_name[c->variant_count],sizeof(c->variant_name[0]),"%s",a);
            c->height[c->variant_count++]=n;
        } else if(sscanf(line,"facing %u %63s",&n,a)==2 && n<4) {
            const int d=direction_index(a);
            if(d>=0) c->facing[n]=d;
        } else if(!strncmp(line,"format strips",13)) {
            c->strips=true;
        } else if(sscanf(line,"anim %u %u %255s",&n,&m,file)==3 && n<6 && m<8) {
            snprintf(path,sizeof(path),"%s/%s/%s",folder,name,file);
            if(!load_png(path,&c->anim_source[n][m])) { SDL_Log("Custom sprite %s: cannot load %s",name,file);ok=false; }
            else if(m+1>c->anim_frames[n]) c->anim_frames[n]=m+1;
        } else if(sscanf(line,"frame %63s %u %255s",a,&m,file)==3 && m<PHASES) {
            const int d=direction_index(a);
            snprintf(path,sizeof(path),"%s/%s/%s",folder,name,file);
            (void)b;
            if(d<0 || !load_png(path,&c->source[d][m])) { SDL_Log("Custom sprite %s: cannot load %s",name,file);ok=false; }
        }
    }
    SDL_free(text);
    if(c->strips) {
        if(c->anim_frames[0]!=4) ok=false;
        for(int a=1;a<5;++a) if(!c->anim_frames[a]) ok=false;
        for(int a=0;a<6 && ok;++a) for(unsigned f=0;f<c->anim_frames[a];++f) if(!c->anim_source[a][f].rgba) ok=false;
    } else for(int d=0;d<DIRECTIONS && ok;++d) for(int p=0;p<PHASES;++p) if(!c->source[d][p].rgba) ok=false;
    if(!ok || !have_villager || !c->variant_count) { SDL_Log("Custom sprite %s: incomplete manifest",name);free_character(c);return false; }
    int tallest=1;
    if(c->strips) {
        for(int a=0;a<6;++a) for(unsigned f=0;f<c->anim_frames[a];++f) if(c->anim_source[a][f].height>tallest) tallest=c->anim_source[a][f].height;
        for(unsigned v=0;v<c->variant_count && ok;++v) {
            const double factor=(double)c->height[v]/tallest;
            for(int a=0;a<6 && ok;++a) for(unsigned f=0;f<c->anim_frames[a];++f)
                if(!scale_image(&c->anim_source[a][f],c->height[v],factor,&c->anim_image[v][a][f])) { ok=false;break; }
        }
        if(!ok) { free_character(c);return false; }
        for(unsigned v=0;v<c->variant_count;++v) {
            HmbtnCustomImage *list[6*8];unsigned n=0;
            for(int a=0;a<6;++a) for(unsigned f=0;f<c->anim_frames[a];++f) list[n++]=&c->anim_image[v][a][f];
            fit_feet(list,n);
        }
        if(c->variant_count>1 && c->height[c->variant_count-1]>=2*c->height[0]) for(int a=0;a<6;++a) for(unsigned f=0;f<c->anim_frames[a];++f)
            c->anim_image[0][a][f].hd=&c->anim_image[c->variant_count-1][a][f];
        for(int a=0;a<6;++a) for(int f=0;f<8;++f) { SDL_free(c->anim_source[a][f].rgba);c->anim_source[a][f].rgba=NULL; }
        ++character_count;
        return true;
    }
    for(int d=0;d<DIRECTIONS;++d) for(int p=0;p<PHASES;++p) if(c->source[d][p].height>tallest) tallest=c->source[d][p].height;
    for(unsigned v=0;v<c->variant_count && ok;++v) {
        const double factor=(double)c->height[v]/tallest;
        for(int d=0;d<DIRECTIONS && ok;++d) for(int p=0;p<PHASES;++p)
            if(!scale_image(&c->source[d][p],c->height[v],factor,&c->image[v][d][p])) { ok=false;break; }
    }
    if(!ok) { free_character(c);return false; }
    for(unsigned v=0;v<c->variant_count;++v) {
        HmbtnCustomImage *list[DIRECTIONS*PHASES];unsigned n=0;
        for(int d=0;d<DIRECTIONS;++d) for(int p=0;p<PHASES;++p) list[n++]=&c->image[v][d][p];
        fit_feet(list,n);
    }
    if(c->variant_count>1 && c->height[c->variant_count-1]>=2*c->height[0]) for(int d=0;d<DIRECTIONS;++d) for(int p=0;p<PHASES;++p)
        c->image[0][d][p].hd=&c->image[c->variant_count-1][d][p];
    for(int d=0;d<DIRECTIONS;++d) for(int p=0;p<PHASES;++p) { SDL_free(c->source[d][p].rgba);c->source[d][p].rgba=NULL; }
    ++character_count;
    return true;
}

static void scan(const char *folder)
{
    int count=0;
    char **entries=SDL_GlobDirectory(folder,NULL,0,&count);
    if(!entries) return;
    for(int i=0;i<count;++i) {
        char *entry=entries[i];
        if(!entry || strchr(entry,'/') || strchr(entry,'\\')) continue;
        bool duplicate=false;
        for(unsigned k=0;k<character_count;++k) if(!strcmp(characters[k].name,entry)) duplicate=true;
        if(!duplicate && load_character(folder,entry)) SDL_Log("Custom sprites: %s loaded",entry);
    }
    SDL_free(entries);
}

unsigned hmbtn_custom_sprites_load(const char *extra_root)
{
    if(loaded) return character_count;
    loaded=true;
    const char *base=SDL_GetBasePath();
    char folder[1024];
    if(extra_root) { snprintf(folder,sizeof(folder),"%s/custom",extra_root);scan(folder); }
    if(base) {
        snprintf(folder,sizeof(folder),"%scustom",base);scan(folder);
        snprintf(folder,sizeof(folder),"%s../assets/custom",base);scan(folder);
        snprintf(folder,sizeof(folder),"%s../../assets/custom",base);scan(folder);
        snprintf(folder,sizeof(folder),"%s../../../assets/custom",base);scan(folder);
    }
    scan("assets/custom");
    if(character_count) mode=1; /* New art is the default; F6 cycles back to the original. */
    return character_count;
}

const HmbtnCustomImage *hmbtn_custom_sprite(unsigned villager,unsigned facing,unsigned animation,unsigned frame)
{
    if(!mode) return NULL;
    /* The animation itself says where the actor looks: idle keeps the facing in its frame,
     * walking animation N is facing N-1. Event scripts do not always update the facing field. */
    if(animation==0) facing=frame&3;
    else if(animation<=4) facing=animation-1;
    for(unsigned i=0;i<character_count;++i) {
        const Character *c=&characters[i];
        if(c->villager!=villager) continue;
        const unsigned v=mode-1<c->variant_count ? mode-1 : c->variant_count-1;
        if(c->strips) {
            if(animation>5 || !c->anim_frames[animation]) return NULL; /* Other poses keep the original art. */
            const unsigned f=animation ? frame%c->anim_frames[animation] : facing;
            return &c->anim_image[v][animation][f];
        }
        const unsigned phase=animation ? 1+((frame/2)&1)*2 : 0;
        return &c->image[v][c->facing[facing&3]][phase];
    }
    return NULL;
}

unsigned hmbtn_custom_sprites_cycle(char *label,size_t size)
{
    unsigned most=0;
    for(unsigned i=0;i<character_count;++i) if(characters[i].variant_count>most) most=characters[i].variant_count;
    mode=most ? (mode+1)%(most+1) : 0;
    if(label && size) {
        if(!mode || !character_count) snprintf(label,size,"original");
        else snprintf(label,size,"%s %u px",characters[0].variant_name[mode-1<characters[0].variant_count ? mode-1 : 0],
            characters[0].height[mode-1<characters[0].variant_count ? mode-1 : 0]);
    }
    return mode;
}

void hmbtn_custom_sprites_reset(void)
{
    for(unsigned i=0;i<character_count;++i) free_character(&characters[i]);
    character_count=0;mode=0;loaded=false;
}
