#include "hd_layer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{ if(!(x)){ fprintf(stderr,"FAIL %s:%d %s\n",__FILE__,__LINE__,#x); return 1; } }while(0)
int main(void)
{
    /* low: 4x6 red sprite, hd: 12x18 green sprite, feet at bottom centre */
    uint8_t low_px[4*6*4],hd_px[12*18*4];
    for(int i=0;i<24;++i) { low_px[i*4]=200;low_px[i*4+1]=0;low_px[i*4+2]=0;low_px[i*4+3]=255; }
    for(int i=0;i<216;++i) { hd_px[i*4]=0;hd_px[i*4+1]=200;hd_px[i*4+2]=0;hd_px[i*4+3]=255; }
    HmbtnCustomImage hd={12,18,6,18,hd_px,NULL},low={4,6,2,6,low_px,&hd};
    uint8_t *frame=calloc(320*240,4),*out=malloc((size_t)HMBTN_HD_WIDTH*HMBTN_HD_HEIGHT*4);
    for(int i=0;i<320*240;++i) { frame[i*4]=10;frame[i*4+1]=20;frame[i*4+2]=30;frame[i*4+3]=255; }
    const int fx=100,fy=100;
    extern void hmbtn_custom_image_draw_marked(const HmbtnCustomImage *,int,int,uint8_t *,unsigned,unsigned);
    hmbtn_custom_image_draw_marked(&low,fx,fy,frame,320,240);
    /* Half the sprite is then hidden by an opaque later draw. */
    for(int y=94;y<100;++y) for(int x=100;x<102;++x) { uint8_t *q=frame+((size_t)y*320+x)*4;q[0]=10;q[1]=20;q[2]=30;q[3]=255; }
    /* grading: darken the frame (night) */
    for(int i=0;i<320*240;++i) { frame[i*4]/=2;frame[i*4+1]/=2;frame[i*4+2]/=2; }
    HmbtnHdMark mark={&low,fx,fy};
    hmbtn_hd_compose(frame,&mark,1,out);
    /* visible half: dark green (200 * 0.5 = 100), hidden half: background */
    const uint8_t *vis=out+((size_t)(97*3)*HMBTN_HD_WIDTH+(size_t)(98*3+1))*4;
    CHECK(vis[1]>=95 && vis[1]<=105 && vis[0]==0);
    const uint8_t *hid=out+((size_t)(97*3)*HMBTN_HD_WIDTH+(size_t)(100*3+1))*4;
    CHECK(hid[1]==10 && hid[0]==5);
    const uint8_t *bg=out+((size_t)10*HMBTN_HD_WIDTH+10)*4;
    CHECK(bg[0]==5 && bg[3]==255);
    free(frame);free(out);
    return 0;
}
