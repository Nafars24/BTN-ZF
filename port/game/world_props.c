#define _CRT_SECURE_NO_WARNINGS 1
#include "world_props.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static HmbtnWorldProp g_props[HMBTN_WORLD_PROPS_MAX];
static unsigned g_count;

unsigned hmbtn_world_props_day_index(unsigned year,unsigned season,unsigned day)
{ return (year ? year-1u : 0u)*120u+season*30u+day; }

unsigned hmbtn_world_props_parse(const char *text,HmbtnWorldProp *out,unsigned capacity)
{
    unsigned count=0;
    char line[300];const char *p=text;
    while(p && *p && count<capacity) {
        size_t n=0;while(p[n] && p[n]!='\n' && n<sizeof(line)-1) ++n;
        memcpy(line,p,n);line[n]=0;
        p+=n;while(*p && *p!='\n') ++p;
        if(*p=='\n') ++p;
        char file[48];int area,x,z,radius;int used=0;
        if(sscanf(line,"prop %47s %d %d %d %d%n",file,&area,&x,&z,&radius,&used)<5) continue;
        HmbtnWorldProp prop={.area=(unsigned)area,.x=x,.z=z,.radius=radius<0 ? 0 : radius,.seasons=15,.from=-1,.until=-1};
        snprintf(prop.image,sizeof(prop.image),"%s",file);
        const char *rest=line+used;
        for(;;) {
            while(*rest==' ' || *rest=='\t') ++rest;
            if(!*rest || *rest=='#' || *rest=='\r') break;
            char word[16];int adv=0;
            if(sscanf(rest,"%15s%n",word,&adv)<1) break;
            rest+=adv;
            int y,s,d,a=0;char letters[16];
            if(!strcmp(word,"y") && sscanf(rest,"%d%n",&y,&a)==1) prop.y=y;
            else if(!strcmp(word,"door")) { prop.door_only=true;a=0; }
            else if(!strcmp(word,"seasons") && sscanf(rest,"%15s%n",letters,&a)==1) {
                prop.seasons=0;
                for(const char *c=letters;*c;++c) prop.seasons|=*c=='S' ? 1u : *c=='P' ? 1u : *c=='U' ? 2u
                    : *c=='F' ? 4u : *c=='W' ? 8u : 0u;
            }
            else if((!strcmp(word,"from") || !strcmp(word,"until")) && sscanf(rest,"%d %d %d%n",&y,&s,&d,&a)==3) {
                const int idx=(int)hmbtn_world_props_day_index((unsigned)y,(unsigned)s&3u,(unsigned)(d>0 ? d-1 : 0));
                if(word[0]=='f') prop.from=idx; else prop.until=idx;
            }
            else break;
            rest+=a;
        }
        out[count++]=prop;
    }
    return count;
}

void hmbtn_world_props_set(const HmbtnWorldProp *props,unsigned count)
{
    if(count>HMBTN_WORLD_PROPS_MAX) count=HMBTN_WORLD_PROPS_MAX;
    if(count) memcpy(g_props,props,count*sizeof(*props));
    g_count=count;
}
unsigned hmbtn_world_props_count(void) { return g_count; }
const HmbtnWorldProp *hmbtn_world_props_get(unsigned i) { return i<g_count ? &g_props[i] : NULL; }

static bool g_door_open;
void hmbtn_world_props_set_door_open(bool open) { g_door_open=open; }
bool hmbtn_world_props_door_open(void) { return g_door_open; }
bool hmbtn_world_prop_active(const HmbtnWorldProp *p,unsigned year,unsigned season,unsigned day)
{
    if(p->door_only && !g_door_open) return false;
    if(!(p->seasons&(1u<<(season&3u)))) return false;
    const int now=(int)hmbtn_world_props_day_index(year,season&3u,day);
    return (p->from<0 || now>=p->from) && (p->until<0 || now<p->until);
}

bool hmbtn_world_props_blocked(unsigned area,const int32_t to[3],unsigned year,unsigned season,unsigned day)
{
    for(unsigned i=0;i<g_count;++i) {
        const HmbtnWorldProp *p=&g_props[i];
        if(p->area!=area || p->radius<=0 || !hmbtn_world_prop_active(p,year,season,day)) continue;
        const int64_t dx=(int64_t)to[0]-p->x,dz=(int64_t)to[2]-p->z;
        if(dx*dx+dz*dz<(int64_t)p->radius*p->radius) return true;
    }
    return false;
}
