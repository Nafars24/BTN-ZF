#define _CRT_SECURE_NO_WARNINGS 1
#include "custom_area.h"
#include "../input/pad_buttons.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static void copy(char *dst,size_t size,const char *src) { snprintf(dst,size,"%s",src); }

bool hmbtn_custom_area_parse(const char *text,HmbtnCustomArea *a)
{
    if(!text || !a) return false;
    memset(a,0,sizeof(*a));
    a->width=HMBTN_AREA_W;a->height=HMBTN_AREA_H;a->speed=4;a->player_scale=100;a->prop_area=HMBTN_CUSTOM_AREA_PROP_ID;a->entrance_area=-1;a->entrance_radius=600;a->return_facing=2;
    static const char *times[HMBTN_AREA_TIMES]={"dawn","day","dusk","night"};
    char line[256];const char *p=text;
    while(*p) {
        size_t n=0;while(p[n] && p[n]!='\n' && n<sizeof(line)-1) ++n;
        memcpy(line,p,n);line[n]=0;
        p+=n;while(*p && *p!='\n') ++p;
        if(*p=='\n') ++p;
        if(line[0]=='#' || !line[0]) continue;
        char key[32],arg[96],name2[32];int v[6];
        if(sscanf(line,"%31s %95s",key,arg)<2) continue;
        if(!strcmp(key,"name")) copy(a->name,sizeof(a->name),arg);
        else if(!strcmp(key,"backdrop") && sscanf(line,"%*s %31s %95s",name2,arg)==2) {
            for(int i=0;i<HMBTN_AREA_TIMES;++i) if(!strcmp(name2,times[i])) copy(a->file[i],sizeof(a->file[i]),arg);
        }
        else if(!strcmp(key,"mask")) copy(a->mask_file,sizeof(a->mask_file),arg);
        else if(!strcmp(key,"foreground")) copy(a->foreground_file,sizeof(a->foreground_file),arg);
        else if(!strcmp(key,"marker") && a->marker_count<4 && sscanf(line,"%*s %d %d",&v[0],&v[1])==2) { a->marker[a->marker_count].x=v[0];a->marker[a->marker_count++].y=v[1]; }
        else if(!strcmp(key,"occludesort")) { char f[64];int sc=4;if(sscanf(line,"%*s %63s %d",f,&sc)>=1) { copy(a->occsort_file,sizeof(a->occsort_file),f);a->occsort_scale=sc>0 ? sc : 4; } }
        else if(!strcmp(key,"occlude")) copy(a->occlude_file,sizeof(a->occlude_file),arg);
        else if(!strcmp(key,"spawn") && sscanf(line,"%*s %d %d",&v[0],&v[1])==2) { a->spawn_x=v[0];a->spawn_y=v[1]; }
        else if(!strcmp(key,"speed") && sscanf(line,"%*s %d",&v[0])==1) a->speed=v[0]<1 ? 1 : v[0]>8 ? 8 : v[0];
        else if(!strcmp(key,"playerscale") && sscanf(line,"%*s %d",&v[0])==1) a->player_scale=v[0]<30 ? 30 : v[0]>200 ? 200 : v[0];
        else if(!strcmp(key,"size") && sscanf(line,"%*s %d %d",&v[0],&v[1])==2) { a->width=v[0]<HMBTN_AREA_W ? HMBTN_AREA_W : v[0]>6000 ? 6000 : v[0];a->height=v[1]<HMBTN_AREA_H ? HMBTN_AREA_H : v[1]>2400 ? 2400 : v[1]; }
        else if(!strcmp(key,"doorleaf") && sscanf(line,"%*s %63s %d",name2,&v[0])==2) { copy(a->doorleaf_file,sizeof(a->doorleaf_file),name2);a->doorleaf_hinge=v[0]; }
        else if(!strcmp(key,"dooropen")) copy(a->dooropen_file,sizeof(a->dooropen_file),arg);
        else if(!strcmp(key,"props") && sscanf(line,"%*s %d",&v[0])==1) a->prop_area=v[0];
        else if(!strcmp(key,"parent") && sscanf(line,"%*s %31s %d %d",name2,&v[0],&v[1])==3) { copy(a->parent,sizeof(a->parent),name2);a->parent_x=v[0];a->parent_y=v[1]; }
        else if(!strcmp(key,"interact") && a->interact_count<12) {
            int off=0;
            if(sscanf(line,"%*s %d %d %d %n",&v[0],&v[1],&v[2],&off)>=3 && off>0 && line[off]) {
                const int i=a->interact_count++;
                a->interact[i].x=v[0];a->interact[i].y=v[1];a->interact[i].radius=v[2];
                copy(a->interact[i].text,sizeof(a->interact[i].text),line+off);
                for(char *c=a->interact[i].text;*c;++c) if(*c=='|') *c='\n';
            }
        }
        else if(!strcmp(key,"gate") && a->gate_count<4) {
            v[4]=0;
            if(sscanf(line,"%*s %d %d %31s %d %d %d",&v[0],&v[1],name2,&v[2],&v[3],&v[4])>=5) { a->gate[a->gate_count].x=v[0];a->gate[a->gate_count].y=v[1];copy(a->gate[a->gate_count].target,32,name2);a->gate[a->gate_count].tx=v[2];a->gate[a->gate_count].ty=v[3];a->gate[a->gate_count].radius=v[4];++a->gate_count; }
        }
        else if(!strcmp(key,"door") && a->door_count<3 && sscanf(line,"%*s %d %d %d %31s",&v[0],&v[1],&v[2],name2)==4) {
            const int i=a->door_count++;
            a->doors[i].x=v[0];a->doors[i].y=v[1];a->doors[i].radius=v[2];copy(a->doors[i].target,sizeof(a->doors[i].target),name2);
            copy(a->doors[i].open_file,sizeof(a->doors[i].open_file),a->dooropen_file);copy(a->doors[i].leaf_file,sizeof(a->doors[i].leaf_file),a->doorleaf_file);
            a->doors[i].hinge=a->doorleaf_hinge;a->dooropen_file[0]=0;a->doorleaf_file[0]=0;a->doorleaf_hinge=0;
            if(i==0) hmbtn_custom_area_select_door(a,0);
        }
        else if(!strcmp(key,"entrance") && sscanf(line,"%*s %d %d %d %d",&v[0],&v[1],&v[2],&v[3])==4) {
            a->entrance_area=v[0];a->entrance_x=v[1];a->entrance_z=v[2];a->entrance_radius=v[3];
        }
        else if(!strcmp(key,"return") && sscanf(line,"%*s %d %d %d",&v[0],&v[1],&v[2])==3) {
            a->return_x=v[0];a->return_z=v[1];a->return_facing=v[2]&3;
        }
    }
    return a->name[0] && a->file[HMBTN_AREA_DAY][0] && a->mask_file[0];
}

void hmbtn_custom_area_select_door(HmbtnCustomArea *a,int i)
{
    if(i<0 || i>=a->door_count) return;
    a->door_x=a->doors[i].x;a->door_y=a->doors[i].y;a->door_radius=a->doors[i].radius;
    copy(a->door_target,sizeof(a->door_target),a->doors[i].target);
    a->dooropen=a->doors[i].open;a->doorleaf=a->doors[i].leaf;a->doorleaf_hinge=a->doors[i].hinge;a->doorleaf_w=a->doors[i].leaf_w;a->doorleaf_left=a->doors[i].left;
}
void hmbtn_custom_area_free(HmbtnCustomArea *a)
{
    if(!a) return;
    for(int i=0;i<HMBTN_AREA_TIMES;++i) free(a->rgba[i]);
    free(a->foreground);free(a->occlude);free(a->occsort);for(int i=0;i<a->door_count;++i) { free(a->doors[i].open);free(a->doors[i].leaf); }free(a->mask);
    memset(a,0,sizeof(*a));
}

bool hmbtn_custom_area_step(const HmbtnCustomArea *a,int *x,int *y,uint32_t held,unsigned *facing,bool *exit)
{
    int dx=0,dy=0;
    /* Same pad directions as the original isometric walk: right = +x, down = -z, left = -x, up = +z.
     * With two directions held the character keeps looking the way it already faced, so the
     * sprite does not flicker between the two. */
    unsigned want[4];unsigned wants=0;
    if(held&HMBTN_PAD_RIGHT) { dx+=2;dy+=1;want[wants++]=3; }
    if(held&HMBTN_PAD_DOWN) { dx-=2;dy+=1;want[wants++]=0; }
    if(held&HMBTN_PAD_LEFT) { dx-=2;dy-=1;want[wants++]=1; }
    if(held&HMBTN_PAD_UP) { dx+=2;dy-=1;want[wants++]=2; }
    if(wants && facing) {
        bool keep=false;
        for(unsigned i=0;i<wants;++i) if(want[i]==*facing) keep=true;
        if(!keep) *facing=want[wants-1];
    }
    if(exit) *exit=false;
    if(!dx && !dy) return false;
    /* Same ratio as the original: run (circle) moves 73 per tick, walk 41. */
    const int sp=(held&HMBTN_PAD_CIRCLE) ? a->speed*73/41 : a->speed;
    dx*=sp;dy*=sp;
    const int tries[3][2]={{dx,dy},{dx,0},{0,dy}};
    for(int i=0;i<3;++i) {
        const int nx=*x+tries[i][0],ny=*y+tries[i][1];
        if((!tries[i][0] && !tries[i][1]) || nx<0 || ny<0 || nx>=hmbtn_area_w_(a->width) || ny>=hmbtn_area_h_(a->height)) continue;
        const uint8_t m=a->mask ? a->mask[(size_t)ny*(size_t)hmbtn_area_w_(a->width)+(size_t)nx] : HMBTN_MASK_WALK;
        if(m<HMBTN_MASK_WALK) continue;
        *x=nx;*y=ny;
        if(exit && m==HMBTN_MASK_EXIT) *exit=true;
        return true;
    }
    return false;
}

void hmbtn_custom_area_weights(unsigned hour,unsigned minute,float w[HMBTN_AREA_TIMES])
{
    /* Keyframes in hours: night 0..4:30, dawn 6, day 9..16, dusk 18, night 20..24. Linear between. */
    static const struct { float t;int id; } key[]={{0,3},{4.5f,3},{6,0},{9,1},{16,1},{18,2},{20,3},{24,3}};
    const float t=(float)(hour%24)+(float)minute/60.0f;
    for(int i=0;i<HMBTN_AREA_TIMES;++i) w[i]=0;
    for(unsigned i=0;i+1<sizeof(key)/sizeof(key[0]);++i) if(t>=key[i].t && t<=key[i+1].t) {
        const float f=(t-key[i].t)/(key[i+1].t-key[i].t);
        w[key[i].id]+=1-f;w[key[i+1].id]+=f;
        return;
    }
    w[HMBTN_AREA_DAY]=1;
}

void hmbtn_custom_area_blend(const HmbtnCustomArea *a,const float weights[HMBTN_AREA_TIMES],uint8_t *out)
{
    float use[HMBTN_AREA_TIMES],total=0;
    for(int i=0;i<HMBTN_AREA_TIMES;++i) { use[i]=a->rgba[i] ? weights[i] : 0;total+=use[i]; }
    const size_t pixels=(size_t)hmbtn_area_w_(a->width)*(size_t)hmbtn_area_h_(a->height);
    if(total<=0) { /* nothing matching: fall back to day, then to any picture */
        for(int i=0;i<HMBTN_AREA_TIMES;++i) use[i]=0;
        int pick=a->rgba[HMBTN_AREA_DAY] ? HMBTN_AREA_DAY : -1;
        for(int i=0;pick<0 && i<HMBTN_AREA_TIMES;++i) if(a->rgba[i]) pick=i;
        if(pick<0) { memset(out,0,pixels*4);return; }
        use[pick]=total=1;
    }
    int idx[HMBTN_AREA_TIMES],n=0;
    for(int i=0;i<HMBTN_AREA_TIMES;++i) if(use[i]>0.001f) idx[n++]=i;
    if(n==1) { memcpy(out,a->rgba[idx[0]],pixels*4);return; }
    unsigned fixed[HMBTN_AREA_TIMES];
    for(int k=0;k<n;++k) fixed[k]=(unsigned)(use[idx[k]]/total*256.0f+0.5f);
    for(size_t i=0;i<pixels;++i) for(int c=0;c<3;++c) {
        unsigned v=0;
        for(int k=0;k<n;++k) v+=fixed[k]*a->rgba[idx[k]][i*4+c];
        v>>=8;out[i*4+c]=(uint8_t)(v>255 ? 255 : v);
    }
    for(size_t i=0;i<pixels;++i) out[i*4+3]=255;
}

void hmbtn_custom_area_blend_window(const HmbtnCustomArea *a,const float weights[HMBTN_AREA_TIMES],uint8_t *out,int x0,int y0,int w,int h)
{
    const size_t aw=(size_t)hmbtn_area_w_(a->width);
    float use[HMBTN_AREA_TIMES],total=0;
    for(int i=0;i<HMBTN_AREA_TIMES;++i) { use[i]=a->rgba[i] ? weights[i] : 0;total+=use[i]; }
    if(total<=0) {
        for(int i=0;i<HMBTN_AREA_TIMES;++i) use[i]=0;
        int pick=a->rgba[HMBTN_AREA_DAY] ? HMBTN_AREA_DAY : -1;
        for(int i=0;pick<0 && i<HMBTN_AREA_TIMES;++i) if(a->rgba[i]) pick=i;
        if(pick<0) { memset(out,0,(size_t)w*(size_t)h*4);return; }
        use[pick]=total=1;
    }
    int idx[HMBTN_AREA_TIMES],n=0;
    for(int i=0;i<HMBTN_AREA_TIMES;++i) if(use[i]>0.001f) idx[n++]=i;
    unsigned fixed[HMBTN_AREA_TIMES];
    for(int k=0;k<n;++k) fixed[k]=(unsigned)(use[idx[k]]/total*256.0f+0.5f);
    for(int row=0;row<h;++row) {
        const size_t src=((size_t)(y0+row)*aw+(size_t)x0)*4;
        uint8_t *dst=out+(size_t)row*(size_t)w*4;
        if(n==1) { memcpy(dst,a->rgba[idx[0]]+src,(size_t)w*4);continue; }
        for(int i=0;i<w;++i) {
            for(int c=0;c<3;++c) {
                unsigned v=0;
                for(int k=0;k<n;++k) v+=fixed[k]*a->rgba[idx[k]][src+(size_t)i*4+(size_t)c];
                v>>=8;dst[i*4+c]=(uint8_t)(v>255 ? 255 : v);
            }
            dst[i*4+3]=255;
        }
    }
}

bool hmbtn_custom_area_at_entrance(const HmbtnCustomArea *a,unsigned game_area,int x,int z)
{
    if(a->entrance_area<0 || (int)game_area!=a->entrance_area) return false;
    return abs(x-a->entrance_x)<=a->entrance_radius && abs(z-a->entrance_z)<=a->entrance_radius;
}
