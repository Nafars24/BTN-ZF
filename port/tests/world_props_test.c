#include "../game/world_props.h"
#include <stdio.h>
#include <string.h>
#define CHECK(c) do{ if(!(c)){ fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#c);return 1; } }while(0)
int main(void)
{
    HmbtnWorldProp p[8];
    const char *text="# komentar\nprop bed.png 48 4800 2600 170\nprop f.png 48 100 200 0 seasons PU\n"
        "prop lot.png 48 0 0 0 until 1 2 5\nprop house.png 48 0 0 300 from 1 2 10 y -20\nrusak baris\n";
    CHECK(hmbtn_world_props_parse(text,p,8)==4);
    CHECK(p[0].radius==170 && p[0].seasons==15 && p[0].from<0 && p[0].until<0 && !strcmp(p[0].image,"bed.png"));
    CHECK(p[1].seasons==3 && hmbtn_world_prop_active(&p[1],1,0,0) && hmbtn_world_prop_active(&p[1],1,1,0) && !hmbtn_world_prop_active(&p[1],1,2,0));
    /* lot until fall day 5 (exclusive), house from fall day 10, any later year too */
    CHECK(hmbtn_world_prop_active(&p[2],1,2,3) && !hmbtn_world_prop_active(&p[2],1,2,4));
    CHECK(!hmbtn_world_prop_active(&p[3],1,2,8) && hmbtn_world_prop_active(&p[3],1,2,9) && hmbtn_world_prop_active(&p[3],2,0,0));
    CHECK(p[3].y==-20);
    hmbtn_world_props_set(p,4);
    const int32_t near[3]={4900,0,2650},far[3]={9000,0,0},house[3]={100,0,100};
    CHECK(hmbtn_world_props_blocked(48,near,1,0,0) && !hmbtn_world_props_blocked(48,far,1,0,0));
    CHECK(!hmbtn_world_props_blocked(47,near,1,0,0));
    CHECK(!hmbtn_world_props_blocked(48,house,1,2,0) && hmbtn_world_props_blocked(48,house,1,2,9));
    puts("world_props ok");
    return 0;
}
