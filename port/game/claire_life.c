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

/* ---- the schedules: time of day -> spot. Long blocks: she is somewhere for hours, not minutes. ---- */
typedef struct { unsigned char hour,minute,spot; } Entry;
#define E(h,m,s) {h,m,HMBTN_SPOT_##s}
static const Entry normal_day[]={
    E(0,0,BED),                       /* 00:00 asleep, the house is locked */
    E(6,0,DOORSTEP),                  /* 06:00-07:30 in front of her house (locked: she is outside) */
    E(7,30,KITCHEN),E(8,15,TABLE),    /* 07:30-09:00 at home */
    E(9,0,INN),                       /* 09:00-12:00 at the inn, the house is locked */
    E(12,0,TABLE),E(13,0,BOOKS),E(15,0,KITCHEN), /* 12:00-16:00 at home */
    E(16,0,BEACH),                    /* 16:00-17:00 on the beach */
    E(17,0,KITCHEN),E(18,0,TABLE),    /* 17:00-19:00 at home */
    E(19,0,BOOKS),                    /* from 19:00 the door is locked for the night */
    E(22,0,BED)};
static const Entry rainy_day[]={      /* she stays in when it rains or snows (the door still follows the clock) */
    E(0,0,BED),E(6,0,KITCHEN),E(7,30,TABLE),E(8,30,BOOKS),E(12,0,TABLE),E(13,0,BOOKS),E(15,0,KITCHEN),
    E(17,0,KITCHEN),E(18,0,TABLE),E(19,0,BOOKS),E(22,0,BED)};
static const struct { const Entry *e;unsigned n; } schedules[2]={
    {normal_day,sizeof(normal_day)/sizeof(normal_day[0])},
    {rainy_day,sizeof(rainy_day)/sizeof(rainy_day[0])}};
static void fill(HmbtnClaireStop *s,const Entry *e)
{
    const SpotInfo *p=&spots[e->spot];
    s->where=p->where;s->spot=(HmbtnClaireSpot)e->spot;s->x=p->x;s->y=p->y;s->facing=p->facing;s->lying=p->lying;
    s->start=(unsigned)e->hour*60u+e->minute;
}
unsigned hmbtn_claire_schedule_size(unsigned which) { return which<2 ? schedules[which].n : 0; }
bool hmbtn_claire_schedule_stop(unsigned which,unsigned index,HmbtnClaireStop *out)
{
    if(which>=2 || index>=schedules[which].n) return false;
    fill(out,&schedules[which].e[index]);return true;
}
void hmbtn_claire_stop(unsigned weekday,unsigned minute,bool rainy,HmbtnClaireStop *cur,HmbtnClaireStop *prev)
{
    (void)weekday;
    const unsigned which=rainy ? 1 : 0;
    const Entry *e=schedules[which].e;const unsigned n=schedules[which].n;
    unsigned i=0;
    for(unsigned k=0;k<n;++k) if((unsigned)e[k].hour*60u+e[k].minute<=minute) i=k;
    if(cur) fill(cur,&e[i]);
    if(prev) fill(prev,&e[i ? i-1 : n-1]); /* before the first stop of the day she was still in bed */
}
bool hmbtn_claire_house_open(unsigned minute,const HmbtnClaireStop *cur)
{
    return cur && cur->where==HMBTN_CLAIRE_HOUSE && minute>=7u*60u+30u && minute<19u*60u;
}
const char *hmbtn_claire_locked_text(unsigned minute)
{
    if(minute<7u*60u+30u) return "Pintunya dikunci.\nMasih terlalu pagi. Mungkin Claire belum mau menerima tamu.";
    if(minute>=19u*60u) return "Pintunya dikunci.\nSudah malam. Claire pasti sedang beristirahat.";
    return "Pintunya dikunci.\nSepertinya Claire sedang tidak di rumah.";
}
bool hmbtn_claire_asleep(const HmbtnClaireStop *cur) { return cur && cur->lying; }

/* ---- what she says ----
 * Five stages: 0 stranger, 1 friend, 2 fond, 3 in love (affection >= 1500: she says it out loud), 4 married. */
#define STAGES 5
static const char *const greet[STAGES][4]={
    {"Oh, selamat pagi.","Selamat siang.","Selamat sore.","Selamat malam."},
    {"Selamat pagi! Kau rajin sekali.","Halo! Siang yang indah, ya.","Selamat sore! Senang kau mampir.","Selamat malam! Masih sempat mampir?"},
    {"Selamat pagi. Kau yang pertama kulihat hari ini.","Hai! Aku baru saja memikirkanmu.","Sore... kau datang di saat yang tepat.","Malam... aku senang kau datang."},
    {"Pagi, sayangku... eh, maksudku, pagi! Wajahku merah, ya?","Kau datang! Hari ini langsung terasa lebih terang.","Sore, kamu. Aku sudah menunggu dari tadi.","Malam, kamu. Aku selalu berharap kau datang di jam seperti ini."},
    {"Selamat pagi, sayang. Tidurmu nyenyak?","Sayang! Kau pulang untuk makan siang?","Selamat sore, suamiku. Hari ini melelahkan?","Selamat malam, sayang. Akhirnya kita berdua saja."}};
/* [spot][stage][variant] for every place she can be found at */
static const char *const line[HMBTN_SPOT_COUNT][STAGES][2]={
    [HMBTN_SPOT_KITCHEN]={
        {"Aku sedang memasak. Dapur ini masih terasa asing, tapi aku mulai terbiasa.","Maaf, tanganku penuh. Aku masih belajar memasak dengan benar."},
        {"Doug mengajariku resep baru. Mau mencicipinya nanti?","Wanginya enak, kan? Kali ini hampir tidak gosong!"},
        {"Aku memasak sedikit lebih banyak dari biasanya... siapa tahu kau mampir.","Jangan lihat-lihat dulu, ini kejutan. Pura-pura saja kau tidak tahu."},
        {"Aku memasak makanan kesukaanmu. Jangan tertawa, aku belajar dari Doug demi kamu.","Kalau suatu hari kita punya dapur bersama, aku ingin memasak untukmu tiap hari."},
        {"Masakan hari ini spesial. Kau yang kupikirkan waktu memotong sayurnya.","Duduk saja, sayang. Biar aku yang menyiapkan semuanya."}},
    [HMBTN_SPOT_TABLE]={
        {"Maaf, aku sedang makan. Rumah ini terlalu sepi untuk satu orang.","Meja ini muat untuk empat orang, padahal aku sendirian."},
        {"Duduklah, kalau kau tidak keberatan. Makan sendirian itu membosankan.","Aku bersyukur punya rumah ini. Dan teman-teman yang baik."},
        {"Kursi di sebelahku ini selalu kosong. Mungkin suatu hari tidak lagi.","Makan terasa lebih enak kalau ada yang menemani. Seperti sekarang."},
        {"Kursi ini selalu kusisakan untukmu. Entah kapan kau menyadarinya.","Aku tidak butuh meja besar. Cukup ada kamu di seberangku."},
        {"Meja ini tidak sepi lagi sejak kau di sini. Terima kasih, sayang.","Setiap makan bersamamu rasanya seperti hari pertama."}},
    [HMBTN_SPOT_BOOKS]={
        {"Aku membaca buku-buku ini. Siapa tahu ada yang mengingatkanku pada sesuatu.","Aku bisa membaca, ternyata. Entah siapa yang mengajariku dulu."},
        {"Buku ini bercerita tentang pelaut. Rasanya aku pernah mendengar ceritanya.","Kadang membaca membuatku merasa semua baik-baik saja."},
        {"Aku membaca sambil menunggu kau lewat. Kebetulan sekali kau datang.","Halaman ini sudah kubaca tiga kali. Tidak ada yang masuk ke kepalaku sejak kau datang."},
        {"Aku membaca kisah cinta, dan semua tokohnya mirip kamu. Konyol, ya.","Aku tidak bisa fokus membaca kalau kau di dekatku. Tetaplah di sini."},
        {"Maukah kau membacakannya untukku? Suaramu membuatku tenang.","Buku ini kubaca ulang karena ada namamu di margin. Kau yang menulisnya, kan?"}},
    [HMBTN_SPOT_DOORSTEP]={
        {"Aku menyapu halaman. Tuan Gotz membangun rumah ini dengan sangat baik.","Aku masih belum percaya rumah ini milikku."},
        {"Terima kasih sudah sering mampir. Aku tidak merasa sendirian lagi.","Halaman ini sudah rapi, tapi aku masih mau menyapu sedikit."},
        {"Kau selalu muncul dari arah jalan itu. Aku mulai hafal langkahmu.","Duduk di tangga ini sambil menunggumu, itu kebiasaan baruku."},
        {"Tiap pagi aku berdiri di sini berharap kau lewat. Sekarang kau di sini, jadi aku bahagia.","Aku punya sesuatu yang ingin kukatakan sejak lama. Aku suka padamu. Sungguh."},
        {"Selamat pagi, sayang. Aku menunggumu di depan pintu seperti biasa.","Rumah ini sekarang rumah kita. Aku masih suka mengucapkannya."}},
    [HMBTN_SPOT_MAILBOX]={
        {"Belum ada surat untukku. Siapa pula yang akan menulis untukku.","Aku memeriksa kotak surat tiap hari. Kebiasaan aneh, ya."},
        {"Hari ini ada surat dari Doug. Isinya cuma daftar belanja.","Aku suka mengecek kotak surat. Siapa tahu ada kabar baik."},
        {"Surat darimu akan jadi surat pertama yang kusimpan.","Kau tahu, aku selalu berharap ada namamu di amplopnya."},
        {"Aku menyimpan setiap catatan kecil darimu. Semuanya, tanpa terkecuali.","Aku ingin menulis surat untukmu, tapi tiap kali aku malu."},
        {"Ada tagihan dan satu surat dari Doug. Tidak ada yang sepenting kau.","Kita punya kotak surat bersama sekarang. Aneh, tapi menyenangkan."}},
    [HMBTN_SPOT_FLOWERS]={
        {"Bunga-bunga ini tumbuh tanpa bertanya siapa aku dulu.","Menyiram bunga membuatku tenang. Entah kenapa."},
        {"Kalau kau suka bunga, lihatlah yang merah muda itu. Itu yang paling bandel.","Bunga-bunga ini kutanam sendiri. Mereka tumbuh lebih cepat kalau diajak bicara."},
        {"Bunga yang ini kutanam di hari pertama kau menyapaku. Masih ingat?","Mereka tumbuh lebih bagus sejak kau sering lewat. Pasti kebetulan."},
        {"Ambillah satu. Aku menanamnya sambil memikirkanmu.","Kalau bunga bisa bicara, mereka pasti sudah membocorkan perasaanku padamu."},
        {"Bunga-bunga ini tumbuh subur. Mungkin karena kita merawatnya bersama.","Satu untukmu, sayang. Seperti biasa."}},
    [HMBTN_SPOT_ROAD]={
        {"Aku suka berdiri di sini dan melihat desa dari kejauhan.","Jalan ini membawaku ke banyak orang baik."},
        {"Dari sini aku bisa melihat ladangmu. Kelihatannya kau bekerja keras.","Setiap sore aku berdiri di sini. Anginnya enak."},
        {"Aku berdiri di sini lebih lama dari yang kubutuhkan. Mungkin menunggu seseorang.","Jalan ini sekarang terasa dekat dengan ladangmu. Aku suka itu."},
        {"Aku menunggumu di sini. Jangan tanya sudah berapa lama.","Dari jalan ini aku melihatmu bekerja. Aku bangga padamu."},
        {"Aku datang menjemputmu pulang. Ayo, kita jalan bersama.","Setiap kali melihat ladangmu dari sini, aku ingat kita punya rumah."}},
    [HMBTN_SPOT_INN]={
        {"Aku membantu di penginapan. Doug baik sekali padaku.","Banyak orang lewat di sini. Siapa tahu ada yang mengenaliku."},
        {"Doug bilang aku cepat belajar. Aku senang bisa berguna.","Ann bercerita tentang desa ini. Seru sekali, aku suka mendengarnya."},
        {"Aku bekerja sambil menoleh ke pintu. Siapa tahu kau masuk.","Kalau lelah, aku ingat kau pernah tersenyum padaku di sini."},
        {"Semua orang di sini menggodaku soal kau. Aku pura-pura tidak dengar. Wajahku panas.","Aku bekerja lebih semangat sejak tahu kau mungkin mampir."},
        {"Aku bekerja separuh hari saja. Sisanya milikmu, sayang.","Doug menggodaku terus. Katanya aku selalu tersenyum sendiri di sini."}},
    [HMBTN_SPOT_BEACH]={
        {"Aku datang ke sini karena laut terasa tidak asing. Entah kenapa.","Ombak ini yang membawaku ke desa. Aku tidak tahu harus benci atau berterima kasih."},
        {"Aku suka mendengar ombak sebelum matahari terbenam.","Kau tahu, di sini aku merasa hampir mengingat sesuatu."},
        {"Pantai ini lebih indah kalau ada teman bicara. Seperti sekarang.","Laut ini mengambil masa laluku, tapi membawamu padaku. Kurasa itu adil."},
        {"Di sini pertama kali aku sadar aku jatuh cinta padamu. Aku tidak akan lupa.","Berjalanlah denganku sebentar. Aku tidak ingin sore ini cepat habis."},
        {"Laut ini membawaku padamu. Aku tidak pernah menyesalinya.","Sayang, mari kita pulang bersama setelah matahari terbenam."}}};
static const char *const memory[STAGES][3]={
    {"Kadang aku bermimpi tentang laut yang gelap dan sebuah lonceng. Entah apa artinya.","Aku masih tidak ingat siapa diriku. Tapi aku ingat betapa dinginnya air itu.","Liontin ini satu-satunya yang kubawa. Aku tidak berani melepasnya."},
    {"Semalam aku bermimpi lagi tentang laut. Kali ini ada yang memanggil namaku.","Aku mulai berpikir tidak apa-apa kalau aku tidak ingat. Hidupku sekarang cukup baik.","Liontin ini hangat tiap kali aku sedang bahagia. Aneh, ya?"},
    {"Aku tidak keberatan lagi kalau tidak pernah mengingatnya. Kau sudah cukup menjadi alasanku untuk tinggal.","Apa pun yang dulu kulupakan, aku tidak ingin melupakan hari-hari ini.","Liontin ini bersinar tipis waktu kau dekat. Jangan bilang siapa-siapa."},
    {"Aku tidak peduli lagi siapa aku dulu. Aku peduli siapa aku di sisimu.","Kalau suatu hari ingatanku kembali, tolong tetap genggam tanganku.","Liontin ini bersinar tiap kau menatapku. Mungkin itu jawabannya."},
    {"Aku sudah berdamai dengan masa laluku. Masa depanku ada di sini, bersamamu.","Kalau ingatanku kembali, aku tahu aku akan tetap memilihmu.","Liontin ini bersinar tiap kau dekat. Sekarang aku tahu artinya: pulang."}};
static const char *const rain[STAGES]={"Hujan deras, ya. Aku suka suaranya di atap. Entah kenapa terasa familier.",
    "Hujan begini enaknya di dalam rumah. Kau mau berteduh sebentar?","Aku senang kau datang di tengah hujan. Aku sendirian di sini, dan sepi sekali.",
    "Hujan begini, aku malah berharap kau datang. Dan kau datang. Kau selalu begitu.","Hujan di atap dan kau di sampingku. Aku tidak minta apa-apa lagi."};
static const char *const sunday_line[STAGES]={"Hari Minggu... desa terasa lebih tenang dari biasanya.",
    "Minggu itu waktunya bersantai. Kau sendiri sudah istirahat?","Kalau Minggu, aku jadi lebih banyak melamun. Terutama tentang kau.",
    "Minggu ini temani aku, ya? Aku tidak butuh ke mana-mana, asal bersamamu.","Hari Minggu paling kusuka. Seharian bersamamu."};
static const char *const asleep[STAGES]={"Zzz... zzz...\n(Claire tertidur pulas.)","Mmh... sebentar lagi...\n(Dia mengigau dalam tidur.)",
    "...jangan pergi...\n(Dia bergumam dalam tidurnya. Sebaiknya jangan diganggu.)",
    "...aku juga suka padamu...\n(Dia tersenyum dalam tidurnya.)","Mmh... sayang... selamat malam...\n(Dia tidur nyenyak.)"};

const char *hmbtn_claire_talk(const HmbtnClaireStop *cur,unsigned hour,unsigned weekday,bool rainy,unsigned affection,bool married,bool first_today,unsigned seed)
{
    static char text[768];
    const unsigned stage=married ? 4 : affection>=1500 ? 3 : affection>=900 ? 2 : affection>=400 ? 1 : 0;
    if(hmbtn_claire_asleep(cur)) { snprintf(text,sizeof(text),"%s",asleep[stage]);return text; }
    const unsigned period=hour<11 ? 0 : hour<15 ? 1 : hour<18 ? 2 : 3;
    const HmbtnClaireSpot spot=cur ? cur->spot : HMBTN_SPOT_ROAD;
    const char *body=spot<HMBTN_SPOT_COUNT ? line[spot][stage][seed&1] : NULL;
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
