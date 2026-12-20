#include "npc_path.h"
#include <stdlib.h>
#include <string.h>

static bool open_cell(const uint8_t *mask,int w,int h,int cx,int cy)
{
    const int x=cx*HMBTN_NPC_CELL+HMBTN_NPC_CELL/2,y=cy*HMBTN_NPC_CELL+HMBTN_NPC_CELL/2;
    return x>=0 && y>=0 && x<w && y<h && mask[(size_t)y*(size_t)w+(size_t)x]>=128;
}
static bool snap(const uint8_t *mask,int w,int h,int cols,int rows,int *cx,int *cy)
{
    if(*cx<0) *cx=0;
    if(*cy<0) *cy=0;
    if(*cx>=cols) *cx=cols-1;
    if(*cy>=rows) *cy=rows-1;
    if(open_cell(mask,w,h,*cx,*cy)) return true;
    for(int r=1;r<64;++r) {
        int best=-1,bx=0,by=0;
        for(int dy=-r;dy<=r;++dy) for(int dx=-r;dx<=r;++dx) {
            if(abs(dx)!=r && abs(dy)!=r) continue;
            const int x=*cx+dx,y=*cy+dy;
            if(x<0 || y<0 || x>=cols || y>=rows || !open_cell(mask,w,h,x,y)) continue;
            const int d=dx*dx+dy*dy;
            if(best<0 || d<best) { best=d;bx=x;by=y; }
        }
        if(best>=0) { *cx=bx;*cy=by;return true; }
    }
    return false;
}
bool hmbtn_npc_path_find(const uint8_t *mask,int width,int height,int sx,int sy,int gx,int gy,HmbtnNpcPath *path)
{
    path->count=0;
    if(!mask || width<=0 || height<=0) {
        path->point[0][0]=(int16_t)gx;path->point[0][1]=(int16_t)gy;path->count=1;return false;
    }
    const int cols=(width+HMBTN_NPC_CELL-1)/HMBTN_NPC_CELL,rows=(height+HMBTN_NPC_CELL-1)/HMBTN_NPC_CELL;
    int ax=sx/HMBTN_NPC_CELL,ay=sy/HMBTN_NPC_CELL,bx=gx/HMBTN_NPC_CELL,by=gy/HMBTN_NPC_CELL;
    int16_t *prev=malloc((size_t)cols*(size_t)rows*sizeof(int16_t));
    int *queue=malloc((size_t)cols*(size_t)rows*sizeof(int));
    bool ok=false;
    if(!prev || !queue || !snap(mask,width,height,cols,rows,&ax,&ay) || !snap(mask,width,height,cols,rows,&bx,&by)) goto fail;
    for(int i=0;i<cols*rows;++i) prev[i]=-2;
    unsigned head=0,tail=0;
    queue[tail++]=ay*cols+ax;prev[ay*cols+ax]=-1;
    static const int dir[8][2]={{1,0},{-1,0},{0,1},{0,-1},{1,1},{-1,1},{1,-1},{-1,-1}};
    while(head<tail && prev[by*cols+bx]==-2) {
        const int cur=queue[head++],cx=cur%cols,cy=cur/cols;
        for(int d=0;d<8;++d) {
            const int nx=cx+dir[d][0],ny=cy+dir[d][1];
            if(nx<0 || ny<0 || nx>=cols || ny>=rows || prev[ny*cols+nx]!=-2 || !open_cell(mask,width,height,nx,ny)) continue;
            if(d>=4 && (!open_cell(mask,width,height,cx+dir[d][0],cy) || !open_cell(mask,width,height,cx,cy+dir[d][1]))) continue; /* no corner cutting */
            prev[ny*cols+nx]=(int16_t)(d+1);queue[tail++]=ny*cols+nx;
        }
    }
    if(prev[by*cols+bx]==-2) goto fail;
    {   /* walk back from the goal, then reverse */
        int pts[HMBTN_NPC_PATH_MAX][2];unsigned n=0;
        int cx=bx,cy=by;
        while(prev[cy*cols+cx]!=-1 && n<HMBTN_NPC_PATH_MAX) {
            pts[n][0]=cx;pts[n][1]=cy;++n;
            const int d=prev[cy*cols+cx]-1;
            cx-=dir[d][0];cy-=dir[d][1];
        }
        for(unsigned i=0;i<n;++i) {
            path->point[i][0]=(int16_t)(pts[n-1-i][0]*HMBTN_NPC_CELL+HMBTN_NPC_CELL/2);
            path->point[i][1]=(int16_t)(pts[n-1-i][1]*HMBTN_NPC_CELL+HMBTN_NPC_CELL/2);
        }
        path->count=n;
        ok=true;
    }
fail:
    if(!ok) { path->point[0][0]=(int16_t)gx;path->point[0][1]=(int16_t)gy;path->count=1; }
    free(prev);free(queue);
    return ok;
}
