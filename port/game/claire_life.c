#include "claire_life.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

/* ---- where things are: backdrop pixels of claire_home (1440x1080) and claire_house (1536x1024) ---- */
typedef struct { HmbtnClaireWhere where;int x,y;unsigned facing;bool lying;const char *name; } SpotInfo;
static const SpotInfo spots[HMBTN_SPOT_COUNT]={
    [HMBTN_SPOT_BED]={HMBTN_CLAIRE_HOUSE,1090,520,0,true,"Tempat tidur"},
    [HMBTN_SPOT_KITCHEN]={HMBTN_CLAIRE_HOUSE,700,478,2,false,"Dapur"},
    [HMBTN_SPOT_TABLE]={HMBTN_CLAIRE_HOUSE,745,712,2,false,"Meja makan"},
    [HMBTN_SPOT_BOOKS]={HMBTN_CLAIRE_HOUSE,458,452,2,false,"Rak buku"},
    [HMBTN_SPOT_DOORSTEP]={HMBTN_CLAIRE_GARDEN,1160,528,2,false,"Depan pintu"},
    [HMBTN_SPOT_MAILBOX]={HMBTN_CLAIRE_GARDEN,1085,470,2,false,"Kotak surat"},
    [HMBTN_SPOT_FLOWERS]={HMBTN_CLAIRE_GARDEN,560,495,0,false,"Taman bunga"},
    [HMBTN_SPOT_ROAD]={HMBTN_CLAIRE_GARDEN,900,575,3,false,"Jalan batu"},
    [HMBTN_SPOT_INN]={HMBTN_CLAIRE_AWAY,0,0,0,false,"Penginapan"},
    [HMBTN_SPOT_BEACH]={HMBTN_CLAIRE_AWAY,0,0,0,false,"Pantai"},
    [HMBTN_SPOT_VILLAGE]={HMBTN_CLAIRE_AWAY,0,0,0,false,"Desa"},
};
const char *hmbtn_claire_spot_name(HmbtnClaireSpot spot) { return spot<HMBTN_SPOT_COUNT ? spots[spot].name : ""; }

/* ---- the three schedules: time of day -> spot ---- */
typedef struct { unsigned char hour,minute,spot; } Entry;
#define E(h,m,s) {h,m,HMBTN_SPOT_##s}
static const Entry normal_day[]={          /* Monday to Saturday */
    E(0,0,BED),E(6,30,KITCHEN),E(7,30,TABLE),E(8,15,DOORSTEP),E(9,0,FLOWERS),E(10,0,INN),
    E(14,0,MAILBOX),E(14,30,FLOWERS),E(16,30,ROAD),E(17,30,BEACH),E(18,45,KITCHEN),
    E(19,45,TABLE),E(20,30,BOOKS),E(22,0,BED)};
static const Entry sunday[]={
    E(0,0,BED),E(7,30,KITCHEN),E(8,30,TABLE),E(9,30,DOORSTEP),E(10,0,VILLAGE),E(15,0,FLOWERS),
    E(17,0,BOOKS),E(18,30,KITCHEN),E(19,30,TABLE),E(20,30,BOOKS),E(22,30,BED)};
static const Entry rainy_day[]={           /* she stays in when it rains or snows */
    E(0,0,BED),E(7,0,KITCHEN),E(8,0,TABLE),E(9,0,BOOKS),E(12,0,KITCHEN),E(13,0,TABLE),E(14,0,BOOKS),
    E(18,30,KITCHEN),E(19,30,TABLE),E(20,30,BOOKS),E(22,0,BED)};
static const struct { const Entry *e;unsigned n; } schedules[3]={
    {normal_day,sizeof(normal_day)/sizeof(normal_day[0])},
    {sunday,sizeof(sunday)/sizeof(sunday[0])},
    {rainy_day,sizeof(rainy_day)/sizeof(rainy_day[0])}};
static void fill(HmbtnClaireStop *s,const Entry *e)
{
    const SpotInfo *p=&spots[e->spot];
    s->where=p->where;s->spot=(HmbtnClaireSpot)e->spot;s->x=p->x;s->y=p->y;s->facing=p->facing;s->lying=p->lying;
    s->start=(unsigned)e->hour*60u+e->minute;
}
unsigned hmbtn_claire_schedule_size(unsigned which) { return which<3 ? schedules[which].n : 0; }
bool hmbtn_claire_schedule_stop(unsigned which,unsigned index,HmbtnClaireStop *out)
{
    if(which>=3 || index>=schedules[which].n) return false;
    fill(out,&schedules[which].e[index]);return true;
}
void hmbtn_claire_stop(unsigned weekday,unsigned minute,bool rainy,HmbtnClaireStop *cur,HmbtnClaireStop *prev)
{
    const unsigned which=rainy ? 2 : weekday%7==0 ? 1 : 0;
    const Entry *e=schedules[which].e;const unsigned n=schedules[which].n;
    unsigned i=0;
    for(unsigned k=0;k<n;++k) if((unsigned)e[k].hour*60u+e[k].minute<=minute) i=k;
    if(cur) fill(cur,&e[i]);
    if(prev) fill(prev,&e[i ? i-1 : n-1]); /* before the first stop of the day she was still in bed */
}
bool hmbtn_claire_asleep(const HmbtnClaireStop *cur) { return cur && cur->lying; }

/* ---- what she says ---- */
static const char *const greet[3][4]={
    {"Oh, selamat pagi.","Selamat siang.","Selamat sore.","Selamat malam."},
    {"Selamat pagi! Kau rajin sekali.","Halo! Siang yang indah, ya.","Selamat sore! Senang kau mampir.","Selamat malam! Masih sempat mampir?"},
    {"Selamat pagi. Kau yang pertama kulihat hari ini.","Hai! Aku baru saja memikirkanmu.","Sore... kau datang di saat yang tepat.","Malam... aku senang kau datang."}};
/* [spot][stage][variant] for the spots she can be found at */
static const char *const line[HMBTN_SPOT_INN][3][2]={
    [HMBTN_SPOT_KITCHEN]={
        {"Aku sedang memasak. Dapur ini masih terasa asing, tapi aku mulai terbiasa.","Maaf, tanganku penuh. Aku masih belajar memasak dengan benar."},
        {"Doug mengajariku resep baru. Mau mencicipinya nanti?","Wanginya enak, kan? Kali ini hampir tidak gosong!"},
        {"Aku memasak sedikit lebih banyak dari biasanya... siapa tahu kau mampir.","Jangan lihat-lihat dulu, ini kejutan. Pura-pura saja kau tidak tahu."}},
    [HMBTN_SPOT_TABLE]={
        {"Maaf, aku sedang makan. Rumah ini terlalu sepi untuk satu orang.","Meja ini muat untuk empat orang, padahal aku sendirian."},
        {"Duduklah, kalau kau tidak keberatan. Makan sendirian itu membosankan.","Aku bersyukur punya rumah ini. Dan teman-teman yang baik."},
        {"Kursi di sebelahku ini selalu kosong. Mungkin suatu hari tidak lagi.","Makan terasa lebih enak kalau ada yang menemani. Seperti sekarang."}},
    [HMBTN_SPOT_BOOKS]={
        {"Aku membaca buku-buku ini. Siapa tahu ada yang mengingatkanku pada sesuatu.","Aku bisa membaca, ternyata. Entah siapa yang mengajariku dulu."},
        {"Buku ini bercerita tentang pelaut. Rasanya aku pernah mendengar ceritanya.","Kadang membaca membuatku merasa semua baik-baik saja."},
        {"Aku membaca sambil menunggu kau lewat. Kebetulan sekali kau datang.","Halaman ini sudah kubaca tiga kali. Tidak ada yang masuk ke kepalaku sejak kau datang."}},
    [HMBTN_SPOT_DOORSTEP]={
        {"Aku menyapu halaman. Tuan Gotz membangun rumah ini dengan sangat baik.","Aku masih belum percaya rumah ini milikku."},
        {"Terima kasih sudah sering mampir. Aku tidak merasa sendirian lagi.","Halaman ini sudah rapi, tapi aku masih mau menyapu sedikit."},
        {"Kau selalu muncul dari arah jalan itu. Aku mulai hafal langkahmu.","Duduk di tangga ini sambil menunggumu, itu kebiasaan baruku."}},
    [HMBTN_SPOT_MAILBOX]={
        {"Belum ada surat untukku. Siapa pula yang akan menulis untukku.","Aku memeriksa kotak surat tiap hari. Kebiasaan aneh, ya."},
        {"Hari ini ada surat dari Doug. Isinya cuma daftar belanja.","Aku suka mengecek kotak surat. Siapa tahu ada kabar baik."},
        {"Surat darimu akan jadi surat pertama yang kusimpan.","Kau tahu, aku selalu berharap ada namamu di amplopnya."}},
    [HMBTN_SPOT_FLOWERS]={
        {"Bunga-bunga ini tumbuh tanpa bertanya siapa aku dulu.","Menyiram bunga membuatku tenang. Entah kenapa."},
        {"Kalau kau suka bunga, lihatlah yang merah muda itu. Itu yang paling bandel.","Bunga-bunga ini kutanam sendiri. Mereka tumbuh lebih cepat kalau diajak bicara."},
        {"Bunga yang ini kutanam di hari pertama kau menyapaku. Masih ingat?","Mereka tumbuh lebih bagus sejak kau sering lewat. Pasti kebetulan."}},
    [HMBTN_SPOT_ROAD]={
        {"Aku suka berdiri di sini dan melihat desa dari kejauhan.","Jalan ini membawaku ke banyak orang baik."},
        {"Dari sini aku bisa melihat ladangmu. Kelihatannya kau bekerja keras.","Setiap sore aku berdiri di sini. Anginnya enak."},
        {"Aku berdiri di sini lebih lama dari yang kubutuhkan. Mungkin menunggu seseorang.","Jalan ini sekarang terasa dekat dengan ladangmu. Aku suka itu."}}};
static const char *const memory[3][3]={
    {"Kadang aku bermimpi tentang laut yang gelap dan sebuah lonceng. Entah apa artinya.","Aku masih tidak ingat siapa diriku. Tapi aku ingat betapa dinginnya air itu.","Liontin ini satu-satunya yang kubawa. Aku tidak berani melepasnya."},
    {"Semalam aku bermimpi lagi tentang laut. Kali ini ada yang memanggil namaku.","Aku mulai berpikir tidak apa-apa kalau aku tidak ingat. Hidupku sekarang cukup baik.","Liontin ini hangat tiap kali aku sedang bahagia. Aneh, ya?"},
    {"Aku tidak keberatan lagi kalau tidak pernah mengingatnya. Kau sudah cukup menjadi alasanku untuk tinggal.","Apa pun yang dulu kulupakan, aku tidak ingin melupakan hari-hari ini.","Liontin ini bersinar tipis waktu kau dekat. Jangan bilang siapa-siapa."}};
static const char *const rain[3]={"Hujan deras, ya. Aku suka suaranya di atap. Entah kenapa terasa familier.",
    "Hujan begini enaknya di dalam rumah. Kau mau berteduh sebentar?","Aku senang kau datang di tengah hujan. Aku sendirian di sini, dan sepi sekali."};
static const char *const sunday_line[3]={"Hari Minggu... desa terasa lebih tenang dari biasanya.",
    "Minggu itu waktunya bersantai. Kau sendiri sudah istirahat?","Kalau Minggu, aku jadi lebih banyak melamun. Terutama tentang kau."};
static const char *const asleep[3]={"Zzz... zzz...\n(Claire tertidur pulas.)","Mmh... sebentar lagi...\n(Dia mengigau dalam tidur.)","...jangan pergi...\n(Dia bergumam dalam tidurnya. Sebaiknya jangan diganggu.)"};

const char *hmbtn_claire_talk(const HmbtnClaireStop *cur,unsigned hour,unsigned weekday,bool rainy,unsigned affection,bool first_today,unsigned seed)
{
    static char text[640];
    const unsigned stage=affection>=1100 ? 2 : affection>=400 ? 1 : 0;
    if(hmbtn_claire_asleep(cur)) { snprintf(text,sizeof(text),"%s",asleep[seed%3]);return text; }
    const unsigned period=hour<11 ? 0 : hour<15 ? 1 : hour<18 ? 2 : 3;
    const HmbtnClaireSpot spot=cur ? cur->spot : HMBTN_SPOT_ROAD;
    const char *body=spot<HMBTN_SPOT_INN ? line[spot][stage][seed&1] : "...";
    if(!body) body="...";
    size_t n=(size_t)snprintf(text,sizeof(text),"%s\n%s",greet[stage][period],body);
    if(rainy && n<sizeof(text)) n+=(size_t)snprintf(text+n,sizeof(text)-n,"\n%s",rain[stage]);
    else if(weekday%7==0 && (seed&2) && n<sizeof(text)) n+=(size_t)snprintf(text+n,sizeof(text)-n,"\n%s",sunday_line[stage]);
    else if(first_today && n<sizeof(text)) n+=(size_t)snprintf(text+n,sizeof(text)-n,"\n%s",memory[stage][(seed/2)%3]);
    return text;
}

/* ---- walking ---- */
void hmbtn_claire_gate(HmbtnClaireWhere area,HmbtnClaireWhere other,int *x,int *y)
{
    if(area==HMBTN_CLAIRE_GARDEN) {
        if(other==HMBTN_CLAIRE_HOUSE) { *x=1195;*y=500; } else { *x=780;*y=1010; }
    } else { *x=675;*y=770; }
}
void hmbtn_claire_npc_reset(HmbtnClaireNpc *n) { memset(n,0,sizeof(*n)); }
static unsigned stop_key(const HmbtnClaireStop *s) { return s->start*16u+(unsigned)s->spot+1u; }
static void plan(HmbtnClaireNpc *n,const uint8_t *mask,int w,int h,int tx,int ty)
{
    (void)hmbtn_npc_path_find(mask,w,h,n->x,n->y,tx,ty,&n->path);
    n->path_i=0;
}
static void place(HmbtnClaireNpc *n,int x,int y) { n->x=x;n->y=y;n->fx=(float)x;n->fy=(float)y; }
static unsigned facing_of(float dx,float dy)
{
    if(dx<0) return dy>0 ? 0u : 1u;
    return dy<0 ? 2u : 3u;
}
void hmbtn_claire_npc_arrive(HmbtnClaireNpc *n,HmbtnClaireWhere area,const uint8_t *mask,int w,int h,
    const HmbtnClaireStop *cur,const HmbtnClaireStop *prev,unsigned minute)
{
    (void)mask;(void)w;(void)h;
    hmbtn_claire_npc_reset(n);
    n->key=stop_key(cur);
    if(cur->where!=area) { n->key_valid=true;return; }
    const unsigned since=minute>=cur->start ? minute-cur->start : minute+1440u-cur->start;
    if(prev->where!=area && since<25) { n->key_valid=false;return; } /* she is just about to come in: tick lets her walk in */
    n->present=true;n->key_valid=true;
    place(n,cur->x,cur->y);
    n->facing=cur->facing;n->anim=cur->lying ? 5u : 0u;
}
void hmbtn_claire_npc_tick(HmbtnClaireNpc *n,HmbtnClaireWhere area,const uint8_t *mask,int w,int h,
    const HmbtnClaireStop *cur,const HmbtnClaireStop *prev)
{
    ++n->clock;
    const unsigned key=stop_key(cur);
    if(cur->where==area) {
        if(!n->present) {
            int gx,gy;hmbtn_claire_gate(area,prev->where==area ? HMBTN_CLAIRE_AWAY : prev->where,&gx,&gy);
            place(n,gx,gy);n->present=true;n->leaving=false;n->key=key;n->key_valid=true;
            plan(n,mask,w,h,cur->x,cur->y);
        } else if(!n->key_valid || n->key!=key) {
            n->leaving=false;n->key=key;n->key_valid=true;
            plan(n,mask,w,h,cur->x,cur->y);
        }
    } else if(n->present && !n->leaving) {
        int gx,gy;hmbtn_claire_gate(area,cur->where,&gx,&gy);
        n->leaving=true;n->key=key;n->key_valid=true;
        plan(n,mask,w,h,gx,gy);
    }
    if(!n->present) return;
    if(n->talking) { n->anim=n->anim>=1 && n->anim<=4 ? 0u : n->anim;return; }
    if(n->path_i<n->path.count) {
        const float tx=(float)n->path.point[n->path_i][0],ty=(float)n->path.point[n->path_i][1];
        float dx=tx-n->fx,dy=ty-n->fy;
        const float dist=sqrtf(dx*dx+dy*dy);
        const float step=3.0f;
        if(dist<=step) { place(n,(int)tx,(int)ty);++n->path_i; }
        else { n->fx+=dx/dist*step;n->fy+=dy/dist*step;n->x=(int)n->fx;n->y=(int)n->fy; }
        if(dist>0.5f) { n->facing=facing_of(dx,dy);n->anim=1u+n->facing;n->frame=(n->clock/3u)%8u; }
        return;
    }
    if(n->leaving) { n->present=false;n->leaving=false;return; }
    /* arrived */
    n->facing=cur->facing;
    if(cur->lying) { place(n,cur->x,cur->y);n->anim=5;n->frame=0; }
    else { n->anim=0;n->frame=0; }
}
