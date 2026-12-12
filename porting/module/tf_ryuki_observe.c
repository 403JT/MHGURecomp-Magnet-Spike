/* W25/W30: internal solo shadow transaction. Delivery OFF except --tonfa-ryuki-delivery prototype.
 * Current native BDD is observed AFTER accepted queue paths, never slot37.
 * Candidate anatomy remains labelled in the fixed diagnostic block. */
#if defined(WP_TF_RYUKI_OBSERVE) || defined(WP_TF_RYUKI_PRODUCTION)
#include "ms.h"
#include "tf_ryuki_observe.h"
#ifdef WP_TF_RYUKI_DELIVERY
#include "tf_ryuki_delivery.h"
#include "tf_kaihou_delivery.h"
#endif
#include "tf_enemy.h"
#include "tf_fx_sound.h"
#include "tf_procs.h"
#include "tf_hits.h"
#include "tf_mechanics.h"
#include "tf_ryuki_anatomy.inc"
volatile uint32_t g_tf_ryuki_observe[576];
#ifdef WP_TF_RYUKI_TEST_READY
static uint32_t g_test_ready_mon;
static void tf_ryuki_test_ready_apply(TfRyEnemy *enemy) {
    if (!enemy || g_test_ready_mon == enemy->key.enemy)
        return;
    g_test_ready_mon = enemy->key.enemy;
    for (TfRyBucket *b = enemy->buckets; b; b = b->next) {
        if (!b->active)
            continue;
        b->buildup = b->threshold;
    }
    logf("tonfa-ryuki-delivery: TEST-READY mon=%x buckets primed", enemy->key.enemy);
}
#endif
static uint32_t counters[80];
/* Schema2: words544..574 preserve the LAST failed gate and native operands.
 * 30 display buckets suffice: the observer permits only actual parts0..7. */
static uint32_t reject_context[31],probe[31];
static void begin_probe(unsigned route,uint32_t bdd){
 for(unsigned i=0;i<31;i++)probe[i]=0;
 probe[1]=route;probe[2]=probe[8]=probe[18]=probe[20]=probe[27]=0xffffffffu;probe[29]=bdd;
}
static int reject(unsigned reason){
 unsigned previous=counters[47];counters[47]=reason;probe[0]=reason;probe[30]=reject_context[30]+1;
 for(unsigned i=0;i<31;i++)reject_context[i]=probe[i];
#ifdef WP_TF_RYUKI_OBSERVE
 if(previous!=reason)logf("tonfa-ryuki-observe: REJECT reason=%u volume=%u bdd=%x flags=%x state=%x hz=%u ko=%u",reason,probe[2],probe[3],probe[4],probe[7],probe[11],probe[16]);
#endif
 return 0;
}
static void publish(uint32_t mon);
static unsigned owned_slot_hint;
static uint8_t arena[1024][256] __attribute__((aligned(8)));static uint8_t used[1024];
typedef struct {TfEnemyKey key;uint32_t revision,kyomei; } Life;
typedef struct {uint32_t hunter,token,arm[2],action_gen[2],hit[2],event[2],emission[2];uint16_t stamp[2];uint8_t stamped[2];} Owner;
typedef struct {uint32_t arm,stamp,emission;} Accepted;
static Life lives[10];static Owner owners[4];static TfRyVolume volumes[256];
static Accepted accepted[4][2][10][8];
/* VFX3: the hurt-volume row (+1) of each monster part's latest accepted hit; the key (arm,stamp) of a finisher contact's effect. */
static uint16_t last_row[10][8];static uint32_t fin_fx_key[4][2];
static uint32_t initialized,quest=1,spawn,token,serial,frame,tick,remainder,dt,last_mon,town;
static unsigned finisher_row(unsigned hit){return hit==12u||hit==14u||hit==27u||hit==28u;}
#define NATIVE_SKIP_BASE 200u
static void native_skip(unsigned gate,unsigned route,uint32_t attack){
 if(gate<16u)counters[64u+gate]++;
 probe[0]=NATIVE_SKIP_BASE+gate;probe[1]=route;probe[3]=attack;probe[6]=owned_slot_hint;probe[30]=reject_context[30]+1u;
 for(unsigned i=0;i<31;i++)reject_context[i]=probe[i];
 publish(last_mon);
}
static void zero(void *p,unsigned n){uint8_t *b=p;while(n--)*b++=0;}
static int pointer(uint32_t p){return p>=MS_HEAP_POINTER_MIN&&p<MS_HEAP_POINTER_END;}
static int member(uint32_t mon){uint8_t *m=*(uint8_t **)(uintptr_t)MAIN(0x1851fe0);
 if(!pointer((uint32_t)(uintptr_t)m)||!pointer(mon))return -1;
 for(unsigned i=0;i<10;i++)if(FIELD(uint32_t,m,0x1c+4*i)==mon)return (int)i;return -1;
}
static int sample(uint32_t mon,TfRyNativeSample *out){int slot=member(mon);if(slot<0){counters[13]++;return 0;}
 uint8_t *m=(void *)(uintptr_t)mon,*r=FIELD(uint8_t *,m,0x1428);if(!pointer((uint32_t)(uintptr_t)r))return 0;
 uint32_t id=FIELD(uint16_t,r,0x1b6),species=FIELD(uint16_t,m,0xb5f0);Life *life=&lives[slot];
 if(life->key.enemy!=mon||life->key.record!=(uint32_t)(uintptr_t)r||life->key.serial!=id||life->key.species!=species||life->key.quest!=quest){
  if(life->key.enemy)tf_ry_destroy(tf_enemy_world(),life->key.enemy);
  if(spawn==0xffffffffu)return 0;
  *life=(Life){ {mon,(uint32_t)(uintptr_t)r,id,species,quest,++spawn},0,0};counters[14]++;
 }
 *out=(TfRyNativeSample){life->key,frame,dt,tick,FIELD(uint8_t,m,0x1054),FIELD(int32_t,r,0x370)>0};return 1;
}
static void *allocate(uint32_t n){if(n>256)return 0;for(unsigned i=0;i<1024;i++)if(!used[i]){used[i]=1;zero(arena[i],256);return arena[i];}return 0;}
static void release(void *p){uintptr_t at=(uintptr_t)p,base=(uintptr_t)arena;if(at>=base&&at<base+sizeof arena&&(at-base)%256==0)used[(at-base)/256]=0;}
static void diagnostic(unsigned kind,uint32_t count){
#ifdef WP_TF_RYUKI_OBSERVE
 if(count==1)logf("tonfa-ryuki-observe: adapter %u count %u",kind,count);
#else
 (void)kind;(void)count;
#endif
}
static int authority(const TfEnemyKey *key,TfRyAuthority *a){TfRyNativeSample s;if(town||!sample(key->enemy,&s)||s.key.spawn!=key->spawn)return 0;*a=(TfRyAuthority){0,0,1,1};return 1;}
static int journal(const TfRyEnemy *s,unsigned op,const void *payload){(void)op;(void)payload;int slot=member(s->key.enemy);if(slot<0)return 0;Life *l=&lives[slot];
 if(l->key.spawn!=s->key.spawn||l->revision!=s->revision||l->revision==0xffffffffu)return 0;l->revision++;return 1;
}
static int checkpoint(const TfEnemyKey *k,const void *p,uint32_t n,unsigned e,unsigned o){(void)k;(void)p;(void)n;(void)e;(void)o;return 0;}
static void publish(uint32_t mon){
#ifndef WP_TF_RYUKI_OBSERVE
 (void)mon;
 return;
#endif
 TfRyWorld *w=tf_enemy_world();TfRyEnemy *s=0;
 for(TfRyEnemy *v=w->enemies;v;v=v->next)if(v->key.enemy==mon){s=v;break;}
 volatile uint32_t *d=g_tf_ryuki_observe;d[62]++;for(unsigned c=0;c<62;c++)d[c]=counters[c];d[63]=counters[63];d[0]=0x36595254;d[1]=2;d[2]=sizeof g_tf_ryuki_observe;d[3]=0xfu|(frame?16u:0u)|(town?32u:0u);
 d[4]=quest;d[5]=frame;d[6]=tick;d[7]=remainder;d[44]=w->missed[TF_RY_ALLOC];d[45]=w->missed[TF_RY_FX];d[46]=w->missed[TF_RY_HUD];d[51]=dt;
 for(unsigned i=64;i<576;i++)d[i]=0;for(unsigned i=0;i<31;i++)d[544+i]=reject_context[i];
 if(!s){d[16]=d[17]=d[32]=d[33]=d[34]=0;d[62]++;d[575]=d[62];return;}
 d[16]=s->key.enemy;d[17]=s->key.record;d[18]=s->key.serial;d[19]=s->key.species;d[20]=s->key.spawn;d[21]=s->area;
 d[32]=s->bucket_count;d[33]=s->locked_count;d[34]=s->countdown;d[35]=s->sequence;d[36]=s->submitted;d[37]=s->in_doubt;d[57]=s->revision;
 int live=member(mon)>=0;uint8_t *rec=(void *)(uintptr_t)s->key.record;
 if(live){d[48]=FIELD(uint32_t,rec,0x374);d[49]=FIELD(uint32_t,rec,0x370);}
 unsigned i=0;for(TfRyBucket *b=s->buckets;b&&i<30;b=b->next,i++){
  volatile uint32_t *v=d+64+16*i;v[0]=b->part;v[1]=b->proc;v[2]=b->active;v[3]=b->threshold;v[4]=b->buildup;v[5]=b->detonations;
  v[6]=b->locked;v[7]=b->pending;v[8]=b->proc_ticks;v[9]=b->bleed_remainder;v[10]=b->locked?tf_ry_burst_amount(d[48],b->proc):0;
  v[11]=b->ordinal;v[12]=b->revision;v[13]=b->fx_owner;v[14]=s->source_tick;
 }
 d[52]=counters[65];d[53]=counters[66];d[54]=counters[67];
 d[62]++;d[575]=d[62];
}
static int preview(const TfRyEnemy *s,const TfRyNonce *nonce){
 unsigned max=FIELD(uint32_t,(void *)(uintptr_t)s->key.record,0x374),total=0;
 for(TfRyBucket *b=s->buckets;b;b=b->next)if(b->locked)total+=tf_ry_burst_amount(max,b->proc);
 counters[38]++;counters[39]=total;
#ifdef WP_TF_RYUKI_DELIVERY
 enum TfRyDeliveryOutcome outcome=tf_ryuki_delivery_burst(s,nonce,total);
 counters[40]+=outcome==TF_RY_DELIVERY_QUEUED;
#ifdef WP_TF_RYUKI_OBSERVE
 logf("tonfa-ryuki-observe: BURST-QUEUE mon=%x seq=%u parts=%u hp=%u outcome=%u tick=%u",s->key.enemy,s->sequence,s->locked_count,total,(unsigned)outcome,s->source_tick);
#endif
 return outcome==TF_RY_DELIVERY_QUEUED?1:0;
#else
 (void)nonce;
 logf("tonfa-ryuki-observe: WOULD-BURST mon=%x seq=%u parts=%u hp=%u delivery=OFF tick=%u frame=%u",s->key.enemy,s->sequence,s->locked_count,total,s->source_tick,frame);
 return 0;
#endif
}
static int kyomei(const TfRyEnemy *s,const TfRyNonce *n,unsigned ticks){(void)ticks;int i=member(s->key.enemy);if(i<0)return 0;
 Life *l=&lives[i];if(l->kyomei==n->sequence)return 1;l->kyomei=n->sequence;
 for(unsigned j=0;j<4;j++)if(owners[j].hunter){uint8_t *p=(void *)(uintptr_t)owners[j].hunter;struct tf_state *hunter=wp_tf_find(p);
  if(hunter&&FIELD(uint8_t,p,0x1054)==s->area){tf_mechanics_kyomei(hunter,s->locked_count);counters[41]++;}}
 return 1;
}
/* VFX3: Ryuki monster-side effects (Frontier FX 32..46). Every one is a world post at a point ON the monster, found from
 * the monster's own hurt volumes: bodydata rows (FN 0x710b0, 44 B, until bone 0xffff) built into world shapes by
 * FN 0x16de70 (the recipe of the Magnet Spike marker shot), then the point of the shape's surface toward the hunter. */
struct shape_in{int16_t a,b,shape;uint16_t flag;float radius;uint32_t pad0;float o1[4],o2[4];uint8_t attach,pad1[3];float scale;};
typedef int (*shape_fn)(uint32_t,void *,struct shape_in *,float *);
#define FX_LIFT 15.0f /* cm in front of the surface, so the effect is not buried in the mesh */
static float ry_root(float x){float r;__asm__("vsqrt.f32 %0, %1":"=t"(r):"t"(x));return r;}
static int row_shape(uint8_t *m,uint8_t *r,float out[12]){
 uint16_t fl=FIELD(uint16_t,r,0xa);struct shape_in in;zero(&in,sizeof in);
 in.a=FIELD(int16_t,r,0);in.b=FIELD(int16_t,r,2);in.shape=FIELD(int16_t,r,4);in.flag=(uint16_t)((fl>>12)&1u);in.radius=FIELD(float,r,16);
 for(unsigned k=0;k<3;k++){in.o1[k]=FIELD(float,r,20+4*k);in.o2[k]=FIELD(float,r,32+4*k);}
 in.attach=1;in.scale=1.0f;for(unsigned k=0;k<12;k++)out[k]=0.0f;
 return FN(shape_fn,0x16de70)((fl&0x1fffu)>>12,m,&in,out);
}
/* the point of a shape's surface toward `to`; returns the squared distance from `to` to that axis */
static float surface_point(const float o[12],int ty,const float *to,float out[3]){
 const float *p0=o,*p1=ty==1?o:o+4;float d[3],w[3],dd=0.0f,wd=0.0f,t=0.0f,ax[3],n[3],l2=0.0f;
 for(unsigned k=0;k<3;k++){d[k]=p1[k]-p0[k];w[k]=to[k]-p0[k];dd+=d[k]*d[k];wd+=w[k]*d[k];}
 if(dd>1e-6f){t=wd/dd;t=t<0.0f?0.0f:t>1.0f?1.0f:t;}
 for(unsigned k=0;k<3;k++){ax[k]=p0[k]+d[k]*t;n[k]=to[k]-ax[k];l2+=n[k]*n[k];}
 float l=ry_root(l2);
 for(unsigned k=0;k<3;k++)out[k]=l>1.0f?ax[k]+n[k]/l*(o[8]+FX_LIFT):ax[k];
 return l2;
}
/* part == 0xffffffff: any part. hint: the preferred row (a part's last hit), else the row nearest to `to`. */
static int part_point(uint32_t mon,unsigned part,unsigned hint,const float *to,float out[3]){
 if(member(mon)<0)return 0; /* only a live manager member */
 typedef uint8_t *(*body_fn)(void *);uint8_t *m=(void *)(uintptr_t)mon;uint8_t *body=FN(body_fn,0x710b0)(m);
 if(!pointer((uint32_t)(uintptr_t)body))return 0;
 float best=1e30f;int found=0;
 for(unsigned n=0;n<256;n++){
  uint8_t *r=body+44*n;if(FIELD(uint16_t,r,0)==0xffffu)break;
  if(FIELD(uint16_t,r,0xa)&0x100u)continue; /* push-only record */
  if(part!=0xffffffffu&&r[8]!=part)continue;
  float o[12],p[3];int ty=row_shape(m,r,o);if(!ty)continue;
  float d=surface_point(o,ty,to,p);
  if(n==hint||d<best){if(n!=hint)best=d;for(unsigned k=0;k<3;k++)out[k]=p[k];found=1;}
  if(n==hint)break; /* the hinted row wins outright */
 }
 return found;
}
/* The local Tonfa hunter standing in `area`. */
static struct tf_state *fx_hunter(unsigned area){
 for(unsigned i=0;i<4;i++)if(owners[i].hunter&&pointer(owners[i].hunter)){
  uint8_t *p=(void *)(uintptr_t)owners[i].hunter;if(!MS_IS_LOCAL(p)||FIELD(uint8_t,p,0x1054)!=area)continue;
  struct tf_state *h=wp_tf_find(p);if(h&&h->owner==p)return h;}
 return 0;
}
static int fx_post(uint32_t mon,unsigned area,unsigned part,unsigned hint,unsigned kind){
 struct tf_state *h=fx_hunter(area);if(!h){counters[70]++;return 0;}
 uint8_t *hp=(void *)h->owner;float to[3]={FIELD(float,hp,0x40),FIELD(float,hp,0x44)+90.0f,FIELD(float,hp,0x48)},at[3];
 if(!part_point(mon,part,hint,to,at)){counters[71]++;return 0;}
 void *x=tf_fx_post_ryuki(h,kind,at);counters[72]++;if(x)counters[73]++;
#ifndef WP_TF_RELEASE
 if(counters[72]<=600u)logf("tonfa-ryuki-fx: f=%u kind=%u part=%u at=%d %d %d posted=%u",frame,kind,part,(int)at[0],(int)at[1],(int)at[2],x?1u:0u);
#endif
 return 1;
}
static int effect(const TfRyEnemy *s,const TfRyBucket *b,unsigned id){
 counters[42]=id;counters[43]=b->part;unsigned kind;
 switch(id){
 case TF_RY_GREEN:kind=TF_FXR_HIT_GREEN;break;
 case TF_RY_YELLOW:kind=TF_FXR_HIT_YELLOW;break;
 case TF_RY_RED:kind=TF_FXR_HIT_RED;break;
 case TF_RY_READY:kind=TF_FXR_READY;break;
 case TF_RY_LOCK_FX:kind=TF_FXR_LOCKON;break;
 case TF_RY_PULSE:kind=TF_FXR_COUNTDOWN;break;
 case TF_RY_DETONATE:kind=TF_FXR_DETONATE;break;
 default:return 0;}
 if(kind==TF_FXR_COUNT)return 1; /* nothing to show */
 int slot=member(s->key.enemy);unsigned hint=slot>=0&&b->part<8&&last_row[slot][b->part]?last_row[slot][b->part]-1u:0xffffffffu;
 return fx_post(s->key.enemy,s->area,b->part,hint,kind);
}
static int hud(const TfRyEnemy *s,const TfRyBucket *b){(void)s;(void)b;return 0;}
static int release_fx(const TfRyEnemy *s){(void)s;return 1;} /* No FX allocated. */
void tf_ryuki_observe_init(void){if(initialized)return;initialized=1;
#ifdef WP_TF_RYUKI_DELIVERY
 tf_ryuki_delivery_init();
 tf_kaihou_delivery_init();
#endif
 TfRyAdapters a={allocate,release,diagnostic,authority,journal,checkpoint,preview,kyomei,effect,hud,release_fx};
 tf_enemy_bind(&a,sample);tf_enemy_quest(quest);publish(0);
#ifdef WP_TF_RYUKI_OBSERVE
#ifdef WP_TF_RYUKI_DELIVERY
 logf("tonfa-ryuki-delivery: prototype queue ON; whole native path not closed offline");
#else
 logf("tonfa-ryuki-observe: INTERNAL SOLO shadow; candidate anatomy; delivery=OFF");
#endif
#endif
}
static Owner *owner(struct tf_state *s,int create){for(unsigned i=0;i<4;i++)if(owners[i].hunter==(uint32_t)(uintptr_t)s->owner)return owners+i;
 if(create)for(unsigned i=0;i<4;i++)if(!owners[i].hunter&&token!=0xffffffffu){owners[i].hunter=(uint32_t)(uintptr_t)s->owner;owners[i].token=++token;return owners+i;}return 0;
}
void tf_ryuki_observe_clock(struct tf_state *s,float gu){if(!s||!s->owner||!MS_IS_LOCAL(s->owner))return;
 tf_ryuki_observe_init();uint8_t area=FIELD(uint8_t,s->owner,0x1054);counters[8]++;
 if(area==255u){if(!town){town=1;
#ifdef WP_TF_RYUKI_DELIVERY
 /* Quest incarnation ends here: no delayed hit, clone or nonce survives it. */
 tf_kaihou_delivery_init();tf_ryuki_delivery_init();
#endif
 if(quest!=0xffffffffu)quest++;tf_enemy_quest(quest);zero(lives,sizeof lives);zero(owners,sizeof owners);zero(accepted,sizeof accepted);zero(last_row,sizeof last_row);zero(fin_fx_key,sizeof fin_fx_key);}publish(0);return;}
 town=0;if(!(gu>=0.0f&&gu<=60.0f)){counters[61]++;return;}
 if(frame==0xffffffffu)return;frame++;dt=(uint32_t)(gu*65536.0f+0.5f);uint32_t sum=remainder+dt;tick+=sum/131072u;remainder=sum%131072u;
 owner(s,1);for(unsigned i=0;i<10;i++)if(lives[i].key.enemy)tf_enemy_tick(lives[i].key.enemy);
#ifdef WP_TF_RYUKI_DELIVERY
 tf_kaihou_delivery_tick(s,tick,area);
#endif
 publish(last_mon);
}
void tf_ryuki_observe_arm(struct tf_state *s,unsigned slot,unsigned hit,const TfEvent *ev){if(!s||!s->owner||slot>=2||hit>=117||!MS_IS_LOCAL(s->owner))return;
 tf_ryuki_observe_init();Owner *o=owner(s,1);if(!o||serial==0xffffffffu)return;
 o->arm[slot]=++serial;o->action_gen[slot]=s->generation;o->hit[slot]=hit;o->event[slot]=ev?ev->index:0;o->stamped[slot]=0;counters[15]++;
}
void tf_ryuki_observe_destroy(uint32_t mon){
#ifdef WP_TF_RYUKI_DELIVERY
 tf_kaihou_delivery_cancel_mon(mon);
#endif
#ifdef WP_TF_RYUKI_TEST_READY
    if (g_test_ready_mon == mon)
        g_test_ready_mon = 0;
#endif
    for (unsigned i = 0; i < 10; i++)
        if (lives[i].key.enemy == mon) {
            zero(lives + i, sizeof lives[i]);
            zero(last_row[i], sizeof last_row[i]);
            counters[56]++;
        }
}
static int derive(uint32_t mon,uint32_t bdd,unsigned attack_flags,TfRyEnemy *s,unsigned *selected){
 uint32_t hp=0xffffffffu,tp=0xffffffffu;for(unsigned i=0;i<sizeof anatomy/sizeof anatomy[0];i++)if(anatomy[i][0]==s->key.species){hp=anatomy[i][1];tp=anatomy[i][2];break;}
 counters[54]=hp;counters[55]=tp;counters[53]=0;probe[9]=attack_flags;
 if(hp==0xffffffffu)return reject(1);
 uint8_t *m=(void *)(uintptr_t)mon,*rec=(void *)(uintptr_t)s->key.record;
 typedef uint8_t *(*body_fn)(void *);uint8_t *body=FN(body_fn,0x710b0)(m);
 counters[52]=(uint32_t)(uintptr_t)body;
 if(!pointer((uint32_t)(uintptr_t)body))return reject(2);
 unsigned n=0,found=0,heads=0;uint32_t selected_probe[15];const uint32_t *vt=*(const uint32_t *const *)m;typedef int (*state_fn)(void *,unsigned);
 if(!vt||!vt[0x370/4])return reject(3);
 for(;n<256;n++){
  uint8_t *b=body+44*n;if(FIELD(uint16_t,b,0)==0xffffu)break;
  unsigned flags=FIELD(uint16_t,b,0xa),hz=b[6],part=b[8],arg=FIELD(uint16_t,b,0xc);
  probe[2]=n;probe[3]=(uint32_t)(uintptr_t)b;probe[4]=flags;probe[5]=arg;probe[7]=FIELD(uint16_t,rec,0x3b4);probe[8]=0xffffffffu;probe[10]=0;probe[11]=hz;probe[12]=part;
  probe[13]=probe[14]=probe[15]=probe[16]=0;
  if(hz>=8||part>=8)return reject(4);
  unsigned state=((state_fn)(uintptr_t)vt[0x370/4])(m,arg);probe[6]=state;
  unsigned excluded=(flags&0x152u?1u:0u)|(state?2u:0u);
  /* C: native16c4f4 tests attack+30 mask4; c03b8 tests rec+5dec>0.
   * Read the conditional state only when native control can reach that gate. */
  if((flags&0x8000u)&&!excluded){
   probe[8]=FIELD(uint32_t,rec,0x5dec);
   typedef int (*extra_fn)(void *);if(FN(extra_fn,0xc03b8)(m)!=1)excluded|=4u;
   if(!(attack_flags&4u))excluded|=8u;
  }
  int active=!excluded;
  if(excluded&&probe[20]==0xffffffffu){probe[20]=n;probe[21]=excluded;probe[22]=flags;probe[23]=arg;probe[24]=state;probe[25]=probe[7];probe[26]=(uint32_t)(uintptr_t)b;}
  typedef uint8_t *(*hz_fn)(void *,unsigned);uint8_t *zone=FN(hz_fn,0xbab60)(m,hz);
  probe[10]=(uint32_t)(uintptr_t)zone;
  if(!pointer((uint32_t)(uintptr_t)zone)||!pointer((uint32_t)(uintptr_t)zone+9u))return reject(5);
  for(unsigned j=0;j<10;j++)probe[13+j/4]|=(uint32_t)zone[j]<<(8*(j%4));
  probe[16]=zone[8];
  /* W8 Head proc needs at least one active KO-positive row on the candidate
   * Head ACTUAL part (reason8 if none). Body/Tail HZ KO is normal stagger and
   * must not veto unrelated body contacts (Volvidon belly during dummy play). */
  if(active&&zone[8]&&part==hp)heads++;
  if(active&&part==hp&&!zone[8]&&probe[27]==0xffffffffu){probe[27]=n;probe[28]=(uint32_t)(uintptr_t)b;}
  volumes[n]=(TfRyVolume){n,part,hz,(unsigned)active,part==hp?1u:part==tp?2u:3u,zone[8],part==tp,1};
  if((uint32_t)(uintptr_t)b==bdd){*selected=n;found=1;probe[18]=n;probe[19]=active;for(unsigned j=0;j<15;j++)selected_probe[j]=probe[2+j];}
 }
 counters[53]=n;probe[17]=heads;
 if(n==256)return reject(7);
 if(!heads)return reject(8);
 if(!found)return reject(9);
 if(!probe[19]){for(unsigned j=0;j<15;j++)probe[2+j]=selected_probe[j];return reject(10);}
 /* C: Ryuki owns ACTUAL-PART buckets. Volvidon part1 contains HZ1(KO0)
  * and HZ0(KO100). After proving an active KO-positive row on that SAME
  * candidate part, pass its proven boolean capability to core classification.
  * Keep each volume's real part/HZ/active state and native HZ bytes unchanged.
  * This does not add KO to native hits or infer any new anatomical label. */
 for(unsigned i=0;i<n;i++)if(volumes[i].active&&volumes[i].part==hp)volumes[i].ko=1;
 unsigned misses=tf_enemy_world()->missed[TF_RY_ALLOC];
 if(!tf_ry_derive(tf_enemy_world(),s,volumes,n))return reject(tf_enemy_world()->missed[TF_RY_ALLOC]!=misses?16u:11u);
 return 1;
}
void tf_ryuki_observe_native(unsigned route,const uint32_t *r,const uint32_t *sp){
 if(!initialized){native_skip(0,route,0);return;}
 if(town){native_skip(1,route,0);return;}
 if(!r||!sp){native_skip(2,route,0);return;}
 if(route!=2&&route!=4){native_skip(3,route,0);return;}
 uint32_t mon=route==0||route==1?r[4]:route==2?r[9]:route==3?r[5]:sp[0x48/4];
 uint32_t bdd=route==0||route==2?r[11]:route==1?r[9]:route==3?r[10]:r[5],attack=r[6];
 if(!pointer(attack)){native_skip(4,route,0);return;}
 uint8_t *a=(void *)(uintptr_t)attack,*p=FIELD(uint8_t *,a,0xc);
 if(!pointer((uint32_t)(uintptr_t)p)){native_skip(5,route,attack);return;}
 if(FIELD(uint8_t,a,0x6d)!=1u){native_skip(6,route,attack);return;}
 if(!MS_IS_LOCAL(p)){native_skip(7,route,attack);return;}
 struct tf_state *hunter=wp_tf_find(p);
 if(!hunter||!hunter->enabled||hunter->owner!=p){native_skip(8,route,attack);return;}
 unsigned slot=a==p+0x3020?0:a==p+0x30d8?1:2;owned_slot_hint=slot;
 if(slot>=2u){native_skip(9,route,attack);return;}
 struct tf_owned *owned=hunter->owned+slot;Owner *o=owner(hunter,0);
 if(!o){native_skip(10,route,attack);return;}
 unsigned bind=slot;
 if(!o->arm[slot]){
  unsigned alt=slot^1u;
  if(alt<2u&&o->arm[alt]&&o->action_gen[alt]==hunter->generation&&finisher_row(hunter->owned[alt].hit))bind=alt;
  else{native_skip(11,route,attack);return;}
 }
 owned=hunter->owned+bind;
 if(o->action_gen[bind]!=hunter->generation){counters[10]++;native_skip(12,route,attack);return;}
 if(!owned->active||owned->generation!=hunter->generation){counters[10]++;native_skip(13,route,attack);return;}
 if(FIELD(uint8_t *,a,0x70)!=p){counters[10]++;native_skip(14,route,attack);return;}
 if(FIELD(const uint8_t *,a,0x84)!=owned->resource){counters[10]++;native_skip(15,route,attack);return;}
 if(FIELD(uint32_t,a,0x88)!=owned->shape){counters[10]++;native_skip(15,route,attack);return;}
 begin_probe(route,bdd);counters[58]=a[0x3a];counters[59]=mon;counters[63]=bdd;counters[50]=(uint32_t)(uintptr_t)p;
 unsigned hit=owned->hit;
 /* C: ordinary rows are native type1 (168960). W5 finisher source rows use attack+0x3a
  * category3 (friendly upswing launch) on 12/14/27/28; still owned Tonfa contacts. */
 if(a[0x3a]!=1u&&!(finisher_row(hit)&&(a[0x3a]==1u||a[0x3a]==3u))){counters[60]++;reject(12);publish(last_mon);return;}
 TfRyNativeSample live;if(!sample(mon,&live)){native_skip(16,route,attack);return;}
 if(!live.alive){native_skip(17,route,attack);return;}
 TfRyEnemy *enemy=tf_ry_spawn(tf_enemy_world(),&live.key,live.area);if(!enemy){native_skip(18,route,attack);return;}
 /* Attach a new sidecar to the current fractional GLOBAL source phase. A
  * contact at an odd60Hz frame must not create a permanent half-tick skew. */
 if(!enemy->frame_valid&&!enemy->phase_valid){enemy->frame=frame;enemy->frame_valid=1;enemy->source_tick=tick;enemy->remainder=remainder;enemy->phase_valid=1;}
 last_mon=mon;
 unsigned volume=0;if(!derive(mon,bdd,FIELD(uint32_t,a,0x30),enemy,&volume)){counters[12]++;counters[60]++;tf_ry_missing(tf_enemy_world(),TF_RY_ANATOMY);publish(mon);return;}
 uint16_t stamp=FIELD(uint16_t,a,0x34);
 if(!o->stamped[slot]||stamp!=o->stamp[slot]){
  if(o->stamped[slot]&&(uint16_t)(stamp-o->stamp[slot])>=0x8000u){counters[10]++;native_skip(19,route,attack);return;}
  o->stamp[slot]=stamp;o->stamped[slot]=1;
 }
 int mon_slot=member(mon);if(mon_slot<0){native_skip(20,route,attack);return;}
 last_row[mon_slot][volumes[volume].part&7u]=(uint16_t)(volume+1u);
 Accepted *seen=&accepted[o-owners][slot][mon_slot][volumes[volume].part];
 if(seen->arm!=o->arm[bind]||seen->stamp!=stamp){if(serial==0xffffffffu){native_skip(21,route,attack);return;}*seen=(Accepted){o->arm[bind],stamp,++serial};}
 o->emission[slot]=seen->emission;
 TfRyContact c={0};c.key=live.key;c.id=(TfRyHitId){o->token,o->token,o->arm[bind],hit,o->event[bind],o->emission[slot]};
 c.hunter=(uint32_t)(uintptr_t)p;c.attack=attack;c.resource=(uint32_t)(uintptr_t)owned->resource;c.shape=owned->shape;c.slot=slot;c.source_action=hunter->action;c.source_step=hunter->sample.step;
 c.flags=7u|(tf_hits[hit].finisher?TF_RY_FINISHER:0u);c.part=volumes[volume].part;c.hz=volumes[volume].hz;c.volume=volume;c.source_hit=hit;
 c.combo_bars=owned->packed/3;c.focus=(uint32_t)(int32_t)owned->focus;c.ex_buff=owned->buff;c.weight=tf_hits[hit].weight;c.area=live.area;c.epoch=1;
#ifdef WP_TF_RYUKI_TEST_READY
 tf_ryuki_test_ready_apply(enemy);
#endif
 unsigned before=enemy->revision;int result=tf_enemy_on_hit(&c);counters[9]++;if(enemy->revision==before)counters[11]++;
 counters[22]=volume;counters[23]=c.part;counters[24]=c.hz;counters[25]=hit;counters[26]=o->token;counters[27]=o->token;
 counters[28]=o->arm[slot];counters[29]=o->emission[slot];counters[30]=stamp;counters[31]=(uint32_t)result;counters[50]=(uint32_t)(uintptr_t)p;
 last_mon=mon;publish(mon);
#ifdef WP_TF_RYUKI_OBSERVE
 if(enemy->revision!=before)logf("tonfa-ryuki-observe: contact mon=%x part=%u hit=%u add/lock=%d countdown=%u tick=%u frame=%u",mon,c.part,hit,result,enemy->countdown,enemy->source_tick,frame);
#endif
}
#define FINISHER_BASE 230u
static void finisher_note(unsigned code,uint32_t mon,unsigned hit){
#ifdef WP_TF_RYUKI_OBSERVE
 if(code>=FINISHER_BASE&&code<FINISHER_BASE+6u)counters[65u+code-FINISHER_BASE]++;
 counters[47]=code;probe[0]=code;probe[1]=0xffffffffu;probe[3]=mon;probe[6]=hit;probe[30]=reject_context[30]+1u;
 for(unsigned i=0;i<31;i++)reject_context[i]=probe[i];
#else
 (void)code;(void)mon;(void)hit;
#endif
}
void tf_ryuki_observe_finisher_contact(struct tf_state *s,unsigned slot,unsigned hit,uint32_t mon,uint32_t attack,uint16_t stamp){
 if(!s||!s->owner||!MS_IS_LOCAL(s->owner))return;
 tf_ryuki_observe_init();
 if(town||!finisher_row(hit)||!tf_hits[hit].finisher)return;
 finisher_note(FINISHER_BASE,mon,hit);
 struct tf_owned *owned=s->owned+slot;Owner *o=owner(s,0);
 if(!o){finisher_note(FINISHER_BASE+1u,mon,hit);publish(last_mon);return;}
 unsigned bind=slot;
 if(!o->arm[slot]){
  unsigned alt=slot^1u;
  if(alt<2u&&o->arm[alt]&&o->action_gen[alt]==s->generation&&finisher_row(s->owned[alt].hit))bind=alt;
  else{finisher_note(FINISHER_BASE+1u,mon,hit);publish(last_mon);return;}
 }
 owned=s->owned+bind;
 if(o->action_gen[bind]!=s->generation||!owned->active||owned->generation!=s->generation){finisher_note(FINISHER_BASE+1u,mon,hit);publish(last_mon);return;}
 TfRyNativeSample live;if(!sample(mon,&live)||!live.alive){finisher_note(FINISHER_BASE+1u,mon,hit);publish(last_mon);return;}
 TfRyEnemy *enemy=tf_ry_find(tf_enemy_world(),&live.key);
 if(!enemy)enemy=tf_ry_spawn(tf_enemy_world(),&live.key,live.area);
 if(!enemy){finisher_note(FINISHER_BASE+1u,mon,hit);publish(last_mon);return;}
 if(!enemy->frame_valid&&!enemy->phase_valid){enemy->frame=frame;enemy->frame_valid=1;enemy->source_tick=tick;enemy->remainder=remainder;enemy->phase_valid=1;}
 unsigned ready=0,part=0,hz=0,vol=0;
 for(TfRyBucket *b=enemy->buckets;b;b=b->next)
  if(b->active&&b->buildup>=b->threshold)ready++;
 for(TfRyBucket *b=enemy->buckets;b&&!vol;b=b->next){
  if(!b->active||b->buildup<b->threshold)continue;
  for(TfRyVolumeNode *v=enemy->volumes;v;v=v->next){
   if(v->value.active&&v->value.part==b->part){part=b->part;vol=v->value.volume;hz=v->value.hz;break;}
  }
 }
 /* VFX3: the finisher's own contact flash, once per contact (arm, stamp), on the first ready part or else the volume nearest the hunter. */
 {uint32_t key=(o->arm[bind]<<16)^stamp^0x80000000u;unsigned oi=(unsigned)(o-owners);
  if(oi<4u&&fin_fx_key[oi][bind]!=key){fin_fx_key[oi][bind]=key;
   int pslot=member(mon);fx_post(mon,live.area,ready?part:0xffffffffu,ready&&pslot>=0&&part<8u&&last_row[pslot][part]?last_row[pslot][part]-1u:0xffffffffu,TF_FXR_FINISHER);}}
 if(!ready||!vol){finisher_note(FINISHER_BASE+2u,mon,hit);publish(mon);return;}
 if(!o->stamped[bind]||stamp!=o->stamp[bind]){
  if(o->stamped[bind]&&(uint16_t)(stamp-o->stamp[bind])>=0x8000u){publish(mon);return;}
  o->stamp[bind]=stamp;o->stamped[bind]=1;
 }
 if(serial==0xffffffffu){publish(mon);return;}
 int mon_slot=member(mon);Accepted *seen=mon_slot<0?0:&accepted[o-owners][bind][mon_slot][part];
 if(seen&&(seen->arm!=o->arm[bind]||seen->stamp!=stamp))*seen=(Accepted){o->arm[bind],stamp,++serial};
 if(seen)o->emission[bind]=seen->emission;
 else o->emission[bind]=++serial;
 TfRyContact c={0};c.key=live.key;
 c.id=(TfRyHitId){o->token,o->token,o->arm[bind],owned->hit,o->event[bind],o->emission[bind]};
 c.hunter=(uint32_t)(uintptr_t)s->owner;c.attack=attack;
 c.resource=(uint32_t)(uintptr_t)owned->resource;c.shape=owned->shape;c.slot=bind;
 c.source_action=s->action;c.source_step=s->sample.step;
 c.flags=7u|TF_RY_FINISHER;c.part=part;c.hz=hz;c.volume=vol;c.source_hit=owned->hit;
 c.combo_bars=owned->packed/3;c.focus=(uint32_t)(int32_t)owned->focus;c.ex_buff=owned->buff;
 c.weight=tf_hits[owned->hit].weight;c.area=live.area;c.epoch=1;
 int slot_ix=member(mon);
 if(slot_ix>=0){Life *l=&lives[slot_ix];l->revision=enemy->revision;}
 unsigned before=enemy->revision;int result=tf_ry_hit(tf_enemy_world(),&c);
 counters[9]++;counters[25]=hit;counters[31]=(uint32_t)result;
 last_mon=mon;publish(mon);
 if(result>0)finisher_note(FINISHER_BASE+3u,mon,hit);
 else if(!enemy->countdown&&!enemy->locked_count){
  unsigned wm=seen?seen->emission:0;
  finisher_note(FINISHER_BASE+5u,mon,hit);
  probe[2]=part;probe[4]=vol;probe[11]=hz;probe[16]=c.id.contact;probe[17]=wm;probe[18]=c.part;probe[19]=c.volume;
  probe[30]=reject_context[30]+1u;
  for(unsigned i=0;i<31;i++)reject_context[i]=probe[i];
#ifdef WP_TF_RYUKI_OBSERVE
  logf("tonfa-ryuki-observe: finisher-hit-reject mon=%x part=%u vol=%u contact=%u wm=%u result=%d",mon,part,vol,c.id.contact,wm,result);
#endif
 }
 if(enemy->revision!=before){
#ifdef WP_TF_RYUKI_DELIVERY
  tf_ryuki_delivery_capture_lock(enemy,&c,s);
#endif
#ifdef WP_TF_RYUKI_OBSERVE
  logf("tonfa-ryuki-observe: finisher-combat lock mon=%x hit=%u locks=%d countdown=%u tick=%u",mon,hit,result,enemy->countdown,enemy->source_tick);
#endif
 }
}
#endif
