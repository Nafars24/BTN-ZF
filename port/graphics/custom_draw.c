#include "custom_sprites.h"

void hmbtn_custom_image_draw(const HmbtnCustomImage *image,int x,int y,uint8_t *rgba,unsigned width,unsigned height)
{
    if(!image || !rgba) return;
    const int left=x-image->anchor_x,top=y-image->anchor_y;
    for(int iy=0;iy<image->height;++iy) {
        const int py=top+iy;
        if(py<0 || py>=(int)height) continue;
        for(int ix=0;ix<image->width;++ix) {
            const int px=left+ix;
            if(px<0 || px>=(int)width) continue;
            const uint8_t *s=&image->rgba[((size_t)iy*image->width+ix)*4];
            const unsigned a=s[3];
            if(!a) continue;
            uint8_t *d=&rgba[((size_t)py*width+px)*4];
            for(int c=0;c<3;++c) d[c]=(uint8_t)((s[c]*a+d[c]*(255-a)+127)/255);
            d[3]=255;
        }
    }
}

void hmbtn_custom_image_draw_marked(const HmbtnCustomImage *image,int x,int y,uint8_t *rgba,unsigned width,unsigned height)
{
    if(!image || !rgba) return;
    const int left=x-image->anchor_x,top=y-image->anchor_y;
    for(int iy=0;iy<image->height;++iy) {
        const int py=top+iy;
        if(py<0 || py>=(int)height) continue;
        for(int ix=0;ix<image->width;++ix) {
            const int px=left+ix;
            if(px<0 || px>=(int)width) continue;
            const uint8_t *s=&image->rgba[((size_t)iy*image->width+ix)*4];
            if(!s[3]) continue;
            uint8_t *d=&rgba[((size_t)py*width+px)*4];
            if(s[3]==255) { d[0]=s[0];d[1]=s[1];d[2]=s[2]; }
            d[3]=254;
        }
    }
}
