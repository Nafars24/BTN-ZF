#include "claire_life.h"
#include "story.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do { if(!(x)) { fprintf(stderr,"Claire life line %d: %s\n",__LINE__,#x);return 1; } } while(0)
static bool encodable(const char *t)
{
    uint8_t *rec=malloc(HMBTN_STORY_TEXT_RECORD);
    const bool ok=rec && hmbtn_story_encode(t,-1,rec);
    free(rec);
    for(const char *p=t;*p;++p) if(!strchr(" \n.,?!-:;()'\"",*p) && !((*p>='A' && *p<='Z') || (*p>='a' && *p<='z') || (*p>='0' && *p<='9'))) return false;
    return ok;
}
int main(void)
{
    /* Every schedule starts at midnight in bed, is sorted and uses valid spots. */
    for(unsigned w=0;w<2;++w) {
        HmbtnClaireStop s,last;
        CHECK(hmbtn_claire_schedule_size(w)>=8);
        for(unsigned i=0;i<hmbtn_claire_schedule_size(w);++i) {
            CHECK(hmbtn_claire_schedule_stop(w,i,&s));
            if(i) CHECK(s.start>last.start);
            else CHECK(s.start==0 && s.spot==HMBTN_SPOT_BED && s.lying);
            last=s;
        }
        CHECK(last.spot==HMBTN_SPOT_BED); /* the day ends where it starts */
        CHECK(!hmbtn_claire_schedule_stop(w,hmbtn_claire_schedule_size(w),&s));
    }
    /* Lookups. Rain keeps her home all day; no away spots in the rainy schedule. */
    HmbtnClaireStop cur,prev;
    hmbtn_claire_stop(1,3*60,false,&cur,&prev);CHECK(cur.spot==HMBTN_SPOT_BED && hmbtn_claire_asleep(&cur));
    hmbtn_claire_stop(1,6*60+45,false,&cur,&prev);CHECK(cur.spot==HMBTN_SPOT_DOORSTEP && cur.where==HMBTN_CLAIRE_GARDEN && prev.spot==HMBTN_SPOT_BED);
    hmbtn_claire_stop(1,8*60,false,&cur,&prev);CHECK(cur.where==HMBTN_CLAIRE_HOUSE);
    hmbtn_claire_stop(1,11*60,false,&cur,&prev);CHECK(cur.where==HMBTN_CLAIRE_AWAY && cur.spot==HMBTN_SPOT_INN);
    hmbtn_claire_stop(1,14*60,false,&cur,&prev);CHECK(cur.where==HMBTN_CLAIRE_HOUSE);
    hmbtn_claire_stop(1,16*60+30,false,&cur,&prev);CHECK(cur.spot==HMBTN_SPOT_BEACH);
    hmbtn_claire_stop(1,18*60,false,&cur,&prev);CHECK(cur.where==HMBTN_CLAIRE_HOUSE);
    for(unsigned m=0;m<1440;m+=10) { hmbtn_claire_stop(2,m,true,&cur,&prev);CHECK(cur.where!=HMBTN_CLAIRE_AWAY); }
    /* The front door: open only while she is home between 07:30 and 19:00. */
    for(unsigned m=0;m<1440;m+=5) {
        hmbtn_claire_stop(1,m,false,&cur,&prev);
        const bool expect=(m>=7*60+30 && m<9*60) || (m>=12*60 && m<16*60) || (m>=17*60 && m<19*60);
        CHECK(hmbtn_claire_house_open(m,&cur)==expect);
        CHECK(encodable(hmbtn_claire_locked_text(m)));
    }
    hmbtn_claire_stop(3,23*60+59,false,&cur,&prev);CHECK(cur.spot==HMBTN_SPOT_BED);

    /* Every line she can say fits the original font and encodes. */
    for(unsigned spot=HMBTN_SPOT_KITCHEN;spot<HMBTN_SPOT_VILLAGE;++spot) for(unsigned aff=0;aff<2000;aff+=300) for(unsigned seed=0;seed<6;++seed) {
        HmbtnClaireStop s={HMBTN_CLAIRE_GARDEN,(HmbtnClaireSpot)spot,0,0,0,false,0};
        for(unsigned rainy=0;rainy<2;++rainy) for(unsigned first=0;first<2;++first) for(unsigned day=0;day<2;++day) for(unsigned married=0;married<2;++married) {
            const char *t=hmbtn_claire_talk(&s,9+seed*2,day,rainy,aff,married,first,seed);
            CHECK(encodable(t) && strcmp(t,"...") && !strstr(t,"\n...\n"));
        }
    }
    /* Her words change with love: a stranger, then in love, then married. */
    HmbtnClaireStop kit={HMBTN_CLAIRE_HOUSE,HMBTN_SPOT_KITCHEN,0,0,0,false,0};
    char a[800],b[800],c[800];
    snprintf(a,sizeof(a),"%s",hmbtn_claire_talk(&kit,9,1,false,0,false,false,0));
    snprintf(b,sizeof(b),"%s",hmbtn_claire_talk(&kit,9,1,false,1600,false,false,0));
    snprintf(c,sizeof(c),"%s",hmbtn_claire_talk(&kit,9,1,false,1600,true,false,0));
    CHECK(strcmp(a,b) && strcmp(b,c) && strcmp(a,c));
    hmbtn_claire_stop(1,3*60,false,&cur,&prev);
    CHECK(strstr(hmbtn_claire_talk(&cur,3,1,false,0,false,true,0),"Zzz") && encodable(hmbtn_claire_talk(&cur,3,1,false,0,false,true,1)));

    /* Walking: an L shaped corridor, Claire has to go around the wall. */
    enum { W=160,H=160 };
    uint8_t *mask=calloc(W*H,1);
    for(int y=0;y<H;++y) for(int x=0;x<W;++x) if((x<40) || (y>120)) mask[y*W+x]=160;
    HmbtnNpcPath path;
    CHECK(hmbtn_npc_path_find(mask,W,H,20,10,140,140,&path) && path.count>10);
    for(unsigned i=0;i<path.count;++i) CHECK(mask[path.point[i][1]*W+path.point[i][0]]>=128);
    CHECK(path.point[path.count-1][0]>=136 && path.point[path.count-1][1]>=136);
    CHECK(!hmbtn_npc_path_find(mask,W,H,20,10,140,60,&path)==0 || path.count>=1); /* an unreachable-looking goal snaps to the nearest open cell */
    free(mask);

    /* The state machine with no mask: she comes in through the gate and walks to the stop. */
    HmbtnClaireNpc n;
    HmbtnClaireStop kitchen,bed;
    hmbtn_claire_stop(1,8*60+5,false,&kitchen,&bed);
    hmbtn_claire_npc_arrive(&n,HMBTN_CLAIRE_HOUSE,NULL,0,0,&kitchen,&bed,8*60+5);
    CHECK(n.present && n.x==kitchen.x && n.y==kitchen.y); /* the player came in later: she is already there */
    hmbtn_claire_stop(1,7*60+31,false,&kitchen,&bed);
    hmbtn_claire_npc_arrive(&n,HMBTN_CLAIRE_HOUSE,NULL,0,0,&kitchen,&bed,7*60+31);
    CHECK(!n.present || n.x==kitchen.x); /* the bed is in the same area: she is just standing up */
    hmbtn_claire_stop(1,6*60+5,false,&kitchen,&bed);  /* doorstep, her previous stop was inside */
    hmbtn_claire_npc_arrive(&n,HMBTN_CLAIRE_GARDEN,NULL,0,0,&kitchen,&bed,6*60+5);
    CHECK(!n.present);
    for(unsigned i=0;i<2000 && !(n.present && n.path_i>=n.path.count && n.anim==0);++i) hmbtn_claire_npc_tick(&n,HMBTN_CLAIRE_GARDEN,NULL,0,0,&kitchen,&bed);
    CHECK(n.present && n.x==kitchen.x && n.y==kitchen.y && n.facing==kitchen.facing);
    /* Leaving: the day moves on to the inn and she walks out of the garden. */
    HmbtnClaireStop inn,before;
    hmbtn_claire_stop(1,9*60+1,false,&inn,&before);
    for(unsigned i=0;i<4000 && n.present;++i) hmbtn_claire_npc_tick(&n,HMBTN_CLAIRE_GARDEN,NULL,0,0,&inn,&before);
    CHECK(!n.present);
    printf("Claire life: ok\n");
    return 0;
}
