#include "hd_layer.h"

static double measure(const uint8_t *frame,const HmbtnHdMark *m,double ratio[3])
{
    double sum_frame[3]={0,0,0},sum_sprite[3]={0,0,0};
    const HmbtnCustomImage *low=m->image;
    const int left=m->x-low->anchor_x,top=m->y-low->anchor_y;
    for(int iy=0;iy<low->height;++iy) {
        const int py=top+iy;
        if(py<0 || py>=240) continue;
        for(int ix=0;ix<low->width;++ix) {
            const int px=left+ix;
            if(px<0 || px>=320) continue;
            const uint8_t *s=&low->rgba[((size_t)iy*low->width+ix)*4],*f=&frame[((size_t)py*320+px)*4];
            if(s[3]!=255 || f[3]!=254) continue;
            for(int c=0;c<3;++c) { sum_frame[c]+=f[c];sum_sprite[c]+=s[c]; }
        }
    }
    double total=sum_sprite[0]+sum_sprite[1]+sum_sprite[2];
    if(total<=0) return 0;
    const double overall=(sum_frame[0]+sum_frame[1]+sum_frame[2])/total;
    for(int c=0;c<3;++c) {
        /* A channel that is nearly absent in the sprite gives a noisy ratio: use the overall one. */
        ratio[c]=sum_sprite[c]>0.15*total/3 ? sum_frame[c]/sum_sprite[c] : overall;
        if(ratio[c]<0) ratio[c]=0;
        if(ratio[c]>1.5) ratio[c]=1.5;
    }
    return total;
}

void hmbtn_hd_compose_base(const uint8_t *frame,const HmbtnHdMark *marks,unsigned count,const uint8_t *base,uint8_t *out)
{
    const int S=HMBTN_HD_SCALE;
    for(int y=0;y<HMBTN_HD_HEIGHT;++y) {
        const uint8_t *row=frame+(size_t)(y/S)*320*4;
        uint8_t *dst=out+(size_t)y*HMBTN_HD_WIDTH*4;
        for(int x=0;x<HMBTN_HD_WIDTH;++x) {
            const uint8_t *s=row+(size_t)(x/S)*4;
            if(base && !s[3]) s=base+((size_t)y*HMBTN_HD_WIDTH+x)*4; /* untouched frame pixel: show the HD backdrop */
            dst[x*4]=s[0];dst[x*4+1]=s[1];dst[x*4+2]=s[2];dst[x*4+3]=255;
        }
    }
    for(unsigned i=0;i<count;++i) {
        const HmbtnHdMark *m=&marks[i];
        const HmbtnCustomImage *low=m->image,*hd=low ? low->hd : NULL;
        double ratio[3];
        if(!hd || !measure(frame,m,ratio)) continue;
        /* hd pixel per output pixel: the HD frame is F times the low-res frame. */
        const double F=(double)hd->height/low->height;
        const int ox=S*(m->x-low->anchor_x),oy=S*(m->y-low->anchor_y);
        const int ow=(int)(low->width*S+0.5),oh=(int)(low->height*S+0.5);
        for(int y=0;y<oh;++y) {
            const int py=oy+y;
            if(py<0 || py>=HMBTN_HD_HEIGHT) continue;
            int hy=(int)((y+0.5)*F/S);
            if(hy>=hd->height) hy=hd->height-1;
            for(int x=0;x<ow;++x) {
                const int px=ox+x;
                if(px<0 || px>=HMBTN_HD_WIDTH) continue;
                if(frame[((size_t)(py/S)*320+(size_t)(px/S))*4+3]!=254) continue; /* hidden by later drawing */
                int hx=(int)((x+0.5)*F/S);
                if(hx>=hd->width) hx=hd->width-1;
                const uint8_t *s=&hd->rgba[((size_t)hy*hd->width+hx)*4];
                const unsigned a=s[3];
                if(!a) continue;
                uint8_t *d=&out[((size_t)py*HMBTN_HD_WIDTH+px)*4];
                for(int c=0;c<3;++c) {
                    double v=s[c]*ratio[c];if(v>255) v=255;
                    d[c]=(uint8_t)(((int)v*(int)a+d[c]*(255-(int)a)+127)/255);
                }
            }
        }
    }
}

void hmbtn_hd_compose(const uint8_t *frame,const HmbtnHdMark *marks,unsigned count,uint8_t *out)
{ hmbtn_hd_compose_base(frame,marks,count,NULL,out); }
