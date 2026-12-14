#include "story.h"
#include <stdio.h>
#include <string.h>
#define CHECK(x) do{ if(!(x)){ fprintf(stderr,"FAIL %s:%d %s\n",__FILE__,__LINE__,#x); return 1; } }while(0)
int main(void)
{
    uint8_t rec[HMBTN_STORY_TEXT_RECORD];
    CHECK(hmbtn_story_encode("Hai, Dunia?",rec));
    CHECK(rec[0x1800]==7 && rec[0x1801]==0);
    CHECK(rec[0x1800+2]==0x20);                        /* a */
    const unsigned q=0x1800+10*2;CHECK(rec[q]==0x62);  /* ? */
    const unsigned end=0x1800+11*2;CHECK(rec[end]==0xFF && rec[end+1]==0xFF);
    CHECK(hmbtn_story_encode("Satu dua tiga empat lima enam tujuh delapan sembilan sepuluh sebelas dua belas tiga belas empat belas lima belas enam belas tujuh belas.",rec));
    /* due only on the beach, summer 13, once */
    bool flags[1216]={0};
    CHECK(hmbtn_story_claire_due(flags,56,1,12));
    CHECK(!hmbtn_story_claire_due(flags,55,1,12));
    CHECK(!hmbtn_story_claire_due(flags,56,0,12));
    CHECK(!hmbtn_story_claire_due(flags,56,1,11));
    /* run the whole scene, answering every message immediately */
    HmbtnIntroActor player={0};player.facing=3;
    HmbtnStory s;hmbtn_story_begin(&s,HMBTN_STORY_CLAIRE_ARRIVAL,&player);
    int flag=-1,got=-1;unsigned says=0;bool done=false;
    for(unsigned i=0;i<20000 && !done;++i) {
        done=hmbtn_story_tick(&s,&flag);if(flag>=0) got=flag;
        const char *t=hmbtn_story_pending_text(&s);
        if(t) { CHECK(hmbtn_story_encode(t,rec));++says;hmbtn_story_message_opened(&s);hmbtn_story_message_closed(&s); }
    }
    CHECK(done && says>=6 && got==1185);
    CHECK(!s.actor[0].visible && !s.actor[1].visible && !s.actor[2].visible);
    return 0;
}
