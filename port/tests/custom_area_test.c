#include "../game/custom_area.h"
#include "../input/pad_buttons.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(c) do{ if(!(c)){ fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#c);return 1; } }while(0)
int main(void)
{
    HmbtnCustomArea a;
    CHECK(hmbtn_custom_area_parse("name hill\nbackdrop day d.png\nbackdrop night n.png\nmask m.png\nspawn 10 20\nspeed 3\nentrance 32 886 -5927 700\nreturn 1 2 5\n",&a));
    CHECK(!strcmp(a.name,"hill") && !strcmp(a.file[HMBTN_AREA_NIGHT],"n.png") && a.spawn_x==10 && a.speed==3);
    CHECK(a.return_facing==1);
    CHECK(hmbtn_custom_area_at_entrance(&a,32,900,-5900) && !hmbtn_custom_area_at_entrance(&a,31,900,-5900));
    CHECK(!hmbtn_custom_area_at_entrance(&a,32,3000,-5900));
    CHECK(!hmbtn_custom_area_parse("name x\n",&a));
    /* weights sum to 1 and pick the right pair */
    float w[HMBTN_AREA_TIMES];
    for(unsigned h=0;h<24;++h) for(unsigned m=0;m<60;m+=15) {
        hmbtn_custom_area_weights(h,m,w);
        CHECK(w[0]+w[1]+w[2]+w[3]>0.999f && w[0]+w[1]+w[2]+w[3]<1.001f);
    }
    hmbtn_custom_area_weights(12,0,w);CHECK(w[HMBTN_AREA_DAY]==1.0f);
    hmbtn_custom_area_weights(2,0,w);CHECK(w[HMBTN_AREA_NIGHT]==1.0f);
    hmbtn_custom_area_weights(6,0,w);CHECK(w[HMBTN_AREA_DAWN]>0.99f);
    hmbtn_custom_area_weights(18,0,w);CHECK(w[HMBTN_AREA_DUSK]>0.99f);
    /* movement and mask */
    HmbtnCustomArea b;memset(&b,0,sizeof(b));b.speed=2;
    b.mask=calloc((size_t)HMBTN_AREA_W*HMBTN_AREA_H,1);
    for(int y=100;y<200;++y) for(int x=100;x<300;++x) b.mask[(size_t)y*HMBTN_AREA_W+x]=HMBTN_MASK_WALK;
    for(int y=100;y<200;++y) b.mask[(size_t)y*HMBTN_AREA_W+299]=HMBTN_MASK_EXIT;
    int x=150,y=150;unsigned f=9;bool ex;
    CHECK(hmbtn_custom_area_step(&b,&x,&y,HMBTN_PAD_RIGHT,&f,&ex) && x==154 && y==152 && f==3 && !ex);
    CHECK(hmbtn_custom_area_step(&b,&x,&y,HMBTN_PAD_DOWN,&f,&ex) && x==150 && y==154 && f==0);
    CHECK(hmbtn_custom_area_step(&b,&x,&y,HMBTN_PAD_LEFT,&f,&ex) && x==146 && y==152 && f==1);
    CHECK(hmbtn_custom_area_step(&b,&x,&y,HMBTN_PAD_UP,&f,&ex) && x==150 && y==150 && f==2);
    CHECK(!hmbtn_custom_area_step(&b,&x,&y,0,&f,&ex));
    x=100;y=150; /* left edge: blocked move, slide fails on x, y-only slide allowed */
    CHECK(hmbtn_custom_area_step(&b,&x,&y,HMBTN_PAD_LEFT,&f,&ex) && x==100 && y==148);
    x=295;y=150;
    CHECK(hmbtn_custom_area_step(&b,&x,&y,HMBTN_PAD_RIGHT,&f,&ex) && ex);
    free(b.mask);
    puts("custom_area ok");
    return 0;
}
