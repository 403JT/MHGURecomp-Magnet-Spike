#include "ms.h"
#include "tf_enemy_observers.h"
#if defined(WP_TF_RYUKI_OBSERVE) || defined(WP_TF_RYUKI_PRODUCTION)
#include "tf_ryuki_observe.h"
#endif
#ifdef WP_TF_ENGINE
#include "tf_engine.h"
#endif
static tf_head_source_observer source_observer;
void tf_enemy_head_bind(tf_head_source_observer observer){source_observer=observer;}
static int key_equal(const TfEnemyKey *a,const TfEnemyKey *b){return a->enemy==b->enemy&&a->record==b->record&&a->serial==b->serial&&a->species==b->species&&a->quest==b->quest&&a->spawn==b->spawn;}
int tf_head_native_submit(const TfHeadContact *c,unsigned part,unsigned hz){
 TfRyWorld *w=tf_enemy_world();TfRyNativeSample live;
 if(!c||part>=8||!tf_enemy_sample(c->key.enemy,&live)||!live.alive||!key_equal(&live.key,&c->key))return 0;
 uint8_t *monster=(uint8_t *)(uintptr_t)c->key.enemy,*record=(uint8_t *)(uintptr_t)c->key.record;
 typedef uint8_t *(*zone_fn)(void *,unsigned);
 uint8_t *zone=FN(zone_fn,0xbab60)(monster,hz);
 if(!zone||!zone[8]||FIELD(uint16_t,record,0x4d2)>=32767u){tf_ry_missing(w,TF_RY_HEAD);return 0;}
 typedef void (*status_fn)(void *,unsigned,unsigned,unsigned);
 FN(status_fn,0x9db54)(monster,part,hz,1);
 return 1; /* Native resistance/immunity/status consumer remains authoritative. */
}
void tf_enemy_head_observe(unsigned route,const uint32_t *r,const uint32_t *sp){
#if defined(WP_TF_RYUKI_OBSERVE) || defined(WP_TF_RYUKI_PRODUCTION)
 tf_ryuki_observe_native(route,r,sp);
#endif
 TfRyWorld *w=tf_enemy_world();if(!w->enemies||!r||!sp||route>TF_HEAD_NONHUNTER)return;
 TfHeadNativeContext ctx={route,0,r[6],0,0,0,r,sp};
 switch(route){
 case TF_HEAD_OTHER:ctx.monster=r[4];ctx.bdd=r[11];ctx.computed_ko=sp[0x24/4];break;
 case TF_HEAD_KIND2:ctx.monster=r[4];ctx.bdd=r[9];ctx.computed_ko=sp[0x34/4];break;
 case TF_HEAD_PLAYER:ctx.monster=r[9];ctx.bdd=r[11];ctx.computed_ko=sp[0x24/4];ctx.owner_hint=sp[0x38/4];break;
 case TF_HEAD_KIND4:ctx.monster=r[5];ctx.bdd=r[10];ctx.computed_ko=sp[0x20/4];break;
 default:ctx.monster=sp[0x48/4];ctx.bdd=r[5];ctx.computed_ko=r[7];break;
 }
 /* No native monster/attack pointer is dereferenced before validated lifetime
  * sampling. Non-Ryuki monsters take this pointer-only fast path. */
 TfRyEnemy *cached=0;
 for(TfRyEnemy *s=w->enemies;s;s=s->next)if(s->key.enemy==ctx.monster){cached=s;break;}
 if(!cached)return;
 unsigned head=0;for(TfRyBucket *b=cached->buckets;b;b=b->next)if(b->proc==1&&b->proc_ticks)head=1;
 if(!head)return;
 TfRyNativeSample live;
 if(!tf_enemy_sample(ctx.monster,&live)||!live.alive||!key_equal(&cached->key,&live.key))return;
 if(!source_observer||!ctx.bdd||!ctx.attack){tf_ry_missing(w,TF_RY_HEAD);return;}
 TfHeadContact contact={0};
 if(!source_observer(&ctx,&contact))return;
 /* The source adapter cannot redirect the target or replace native operands. */
 contact.key=live.key;contact.attack=ctx.attack;contact.computed_ko=ctx.computed_ko&255u;
 const uint8_t *bdd=(const uint8_t *)(uintptr_t)ctx.bdd;
 contact.part=bdd[8];contact.hz=bdd[6];contact.accepted=1;
 typedef const uint8_t *(*hz_fn)(void *,unsigned);
 const uint8_t *hz=FN(hz_fn,0xbab60)((void *)(uintptr_t)ctx.monster,contact.hz);
 if(!hz){tf_ry_missing(w,TF_RY_HEAD);return;}contact.hz_ko=hz[8];
 tf_head_contact(w,&contact);
}
int tf_enemy_launch_owned(uint32_t attack,uint32_t victim){
#ifdef WP_TF_ENGINE
 if(!attack||!victim)return 0;
 uint8_t *a=(uint8_t *)(uintptr_t)attack;
 uint8_t *owner=FIELD(uint8_t *,a,0xc);
 if(!owner||(uint32_t)(uintptr_t)owner==victim)return 0;
 struct tf_state *s=wp_tf_find(owner);
 if(!s||s->owner!=owner||!s->enabled||!s->generation)return 0;
 unsigned slot=a==owner+0x3020?0:a==owner+0x30d8?1:2;
 if(slot>=2||!s->owned[slot].active||s->owned[slot].generation!=s->generation||
  FIELD(uint8_t *,a,0x70)!=owner||FIELD(const uint8_t *,a,0x84)!=s->owned[slot].resource||
  FIELD(uint32_t,a,0x88)!=s->owned[slot].shape||FIELD(uint8_t,a,0x6d)!=1||
  FIELD(uint16_t,owner,0x2506)!=0x10||FIELD(uint16_t,owner,0x250a)!=s->action)return 0;
 unsigned hit=s->owned[slot].hit;
 /* Verified W5 source rows12/14/27/28 carry source attack type0x6f.
  * GU live+6e has a DIFFERENT owner-selector meaning; never write0x6f there. */
 return hit==12||hit==14||hit==27||hit==28;
#else
 (void)attack;(void)victim;return 0;
#endif
}
#define OBS(name,route) void wp_tf_head_##name##_c(const uint32_t *r,const uint32_t *sp){tf_enemy_head_observe(route,r,sp);}
OBS(other,TF_HEAD_OTHER) OBS(kind2,TF_HEAD_KIND2) OBS(player,TF_HEAD_PLAYER) OBS(kind4,TF_HEAD_KIND4) OBS(nonhunter,TF_HEAD_NONHUNTER)
#undef OBS
void wp_tf_teammate_launch_c(uint32_t *r,const uint32_t *sp){(void)sp;
 if(tf_enemy_launch_owned(r[4],r[11]))r[6]=3; /* W1b-D victim-only upswing. */
}
