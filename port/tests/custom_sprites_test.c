#include "../graphics/custom_sprites.h"
#include <stdio.h>
#include <string.h>
#define CHECK(x) do { if(!(x)) { fprintf(stderr,"Custom sprites line %d: %s\n",__LINE__,#x);return 1; } } while(0)
int main(void)
{
    CHECK(hmbtn_custom_sprites_load(HMBTN_CUSTOM_ASSETS "/..")>=1);
    /* New art is the default (44 px); F6 cycles large -> original -> small. */
    char label[48];
    CHECK(hmbtn_custom_sprite(17,2,0,0) && hmbtn_custom_sprite(17,2,1,0));
    CHECK(hmbtn_custom_sprite(17,0,0,0)->rgba!=hmbtn_custom_sprite(4,0,0,0)->rgba);
    const HmbtnCustomImage *small=hmbtn_custom_sprite(4,2,0,0);
    CHECK(small && small->height>=42 && small->height<=46 && small->rgba);
    CHECK(hmbtn_custom_sprite(17,2,0,0)->height>=36 && hmbtn_custom_sprite(17,2,0,0)->height<=46);
    /* Thomas uses the original layout: idle frame = facing, walk animation = facing + 1, 8 frames. */
    CHECK(hmbtn_custom_sprite(17,0,0,0)->rgba!=hmbtn_custom_sprite(17,1,0,0)->rgba);
    CHECK(hmbtn_custom_sprite(17,0,1,0)->rgba!=hmbtn_custom_sprite(17,0,1,3)->rgba);
    CHECK(hmbtn_custom_sprite(17,0,1,8)->rgba==hmbtn_custom_sprite(17,0,1,0)->rgba);
    CHECK(!hmbtn_custom_sprite(17,0,9,0));
    CHECK(hmbtn_custom_sprites_cycle(label,sizeof(label))==2 && strstr(label,"132"));
    const HmbtnCustomImage *large=hmbtn_custom_sprite(4,2,0,0);
    CHECK(large && large->height>=128 && large->height<=136 && large->height>small->height*2);
    /* Walking uses different frames from standing; other villagers stay original. */
    CHECK(hmbtn_custom_sprite(4,0,1,0)->rgba!=hmbtn_custom_sprite(4,0,0,0)->rgba);
    CHECK(hmbtn_custom_sprite(4,1,0,0)->rgba!=hmbtn_custom_sprite(4,3,0,0)->rgba);
    CHECK(!hmbtn_custom_sprite(5,0,0,0));
    /* Drawing blends inside bounds and clips outside. */
    static uint8_t frame[320*240*4];
    hmbtn_custom_image_draw(small,160,200,frame,320,240);
    unsigned painted=0;for(unsigned i=3;i<sizeof(frame);i+=4) painted+=frame[i]==255;
    CHECK(painted>200);
    hmbtn_custom_image_draw(large,-10,5,frame,320,240);
    CHECK(hmbtn_custom_sprites_cycle(label,sizeof(label))==0 && !hmbtn_custom_sprite(4,2,0,0) && !hmbtn_custom_sprite(17,2,0,0));
    hmbtn_custom_sprites_reset();
    puts("Custom sprites: manifest, variants, facing, walk phases, drawing and clipping passed");
    return 0;
}
