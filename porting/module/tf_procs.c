#include "tf_procs.h"
typedef struct Buff { struct Buff *next; uint32_t owner,generation,deadline; } Buff;
typedef struct HeadSeen { struct HeadSeen *next; TfEnemyKey key; uint32_t owner,generation,part,emission; } HeadSeen;
typedef struct { TfProcAdapters io; Buff *buffs; HeadSeen *heads; } ProcState;
static void zero(void *p,unsigned n){unsigned char *b=p;while(n--)*b++=0;}
static int same_key(const TfEnemyKey *a,const TfEnemyKey *b){return a->enemy==b->enemy&&a->record==b->record&&a->serial==b->serial&&a->species==b->species&&a->quest==b->quest&&a->spawn==b->spawn;}
static void *alloc(TfRyWorld *w,unsigned size){void *p=w->io.alloc&&w->io.free?w->io.alloc(size):0;
 if(!p)tf_ry_missing(w,TF_RY_ALLOC);else zero(p,size);return p;}
static ProcState *state(TfRyWorld *w){return (ProcState *)w->procs;}
static int clock_(TfRyWorld *w,uint32_t *tick){ProcState *p=state(w);
 if(!p||!p->io.clock||!p->io.clock(tick)){tf_ry_missing(w,TF_RY_PROC);return 0;}return 1;}
int tf_procs_bind(TfRyWorld *w,const TfProcAdapters *io){
 if(!w||!io)return 0;
 if(w->procs){tf_ry_missing(w,TF_RY_PROC);return 0;}
 ProcState *p=alloc(w,sizeof *p);if(!p)return 0;p->io=*io;w->procs=p;return 1;
}
void tf_procs_clear(TfRyWorld *w){ProcState *p=state(w);if(!p)return;
 while(p->buffs){Buff *b=p->buffs;p->buffs=b->next;w->io.free(b);}
 while(p->heads){HeadSeen *h=p->heads;p->heads=h->next;w->io.free(h);}
 w->io.free(p);w->procs=0;
}
void tf_procs_enemy_clear(TfRyWorld *w,const TfEnemyKey *k){ProcState *p=state(w);if(!p)return;
 HeadSeen **link=&p->heads;while(*link){HeadSeen *h=*link;
  if(same_key(&h->key,k)){*link=h->next;w->io.free(h);}else link=&h->next;}
 /* Recipient raw buffs intentionally outlive a monster's death/despawn. */
}
static Buff *buff(ProcState *p,unsigned owner,unsigned generation){
 for(Buff *b=p->buffs;b;b=b->next){if(b->owner==owner&&b->generation==generation)return b;}
 return 0;
}
void tf_body_clear(TfRyWorld *w,uint32_t owner,uint32_t generation){ProcState *p=state(w);if(!p)return;
 Buff **link=&p->buffs;while(*link){Buff *b=*link;if(b->owner==owner&&b->generation==generation){*link=b->next;w->io.free(b);}else link=&b->next;}
}
int tf_body_bonus(TfRyWorld *w,uint32_t owner,uint32_t generation){
 ProcState *p=state(w);if(!p||!owner||!generation)return 0;
 Buff *b=buff(p,owner,generation);if(!b)return 0;uint32_t now;
 if(!clock_(w,&now))return 0;
 return (int32_t)(b->deadline-now)>0?25:0;
}
int tf_body_raw_bonus(uint32_t owner,uint32_t generation){return tf_body_bonus(tf_enemy_world(),owner,generation);}
unsigned tf_ry_burst_amount(unsigned maximum,unsigned proc){return proc==1?maximum/50u:proc==4?maximum/500u:proc==5?maximum/20u:0;}
unsigned tf_ry_bleed_amount(unsigned maximum){return maximum/25u;}
static int snapshot(TfRyWorld *w,TfRyEnemy *s,unsigned part,TfProcSnapshot *out){ProcState *p=state(w);
 if(!p||!p->io.snapshot||!p->io.snapshot(&s->key,part,out)||!out->alive){tf_ry_missing(w,TF_RY_PROC);return 0;}return 1;}
static TfRyRecipient *latch(TfRyWorld *w,TfRyEnemy *s,const TfProcRecipient *r){
 for(TfRyRecipient *v=s->recipients;v;v=v->next)if(v->owner==r->owner&&v->generation==r->generation)return v;
 TfRyRecipient *v=alloc(w,sizeof *v);if(!v)return 0;v->owner=r->owner;v->generation=r->generation;
 v->next=s->recipients;s->recipients=v;return v;
}
static void body(TfRyWorld *w,TfRyEnemy *s,TfRyBucket *bucket){
 ProcState *p=state(w);TfProcSnapshot snap;uint32_t now;
 if(!snapshot(w,s,bucket->part,&snap)||!clock_(w,&now))return;
 if(!(snap.aura_scale>0.0f)||snap.aura_scale>64.0f||!p->io.recipient||!p->io.sharpness){tf_ry_missing(w,TF_RY_BODY);return;}
 float radius=350.0f*snap.aura_scale;
 for(unsigned i=0;i<1024;i++){
  TfProcRecipient r;zero(&r,sizeof r);int got=p->io.recipient(&s->key,i,&r);
  if(!got)return;
  if(got<0){tf_ry_missing(w,TF_RY_BODY);return;}
  if(!r.alive||!r.eligible||r.area!=snap.area||!r.owner||!r.generation||!r.hunter||
   !(r.distance_squared>=0.0f)||!(r.distance_squared<radius*radius))continue;
  TfRyRecipient *v=latch(w,s,&r);if(!v)return;
  Buff *b=buff(p,r.owner,r.generation);
  int active=b&&(int32_t)(b->deadline-now)>0;
  int fresh=v->sharp_sequence!=s->sequence;
  if(active&&!fresh)continue; /* Source10870f60: no sliding35s refresh. */
  if(!b){b=alloc(w,sizeof *b);if(!b)return;b->owner=r.owner;b->generation=r.generation;b->next=p->buffs;p->buffs=b;}
  if(fresh){
   int result=p->io.sharpness(&s->key,&s->nonce,&r,15);
   if(result==0){tf_ry_missing(w,TF_RY_BODY);continue;}
   /* Unknown request is latched, never repeated without external nonce
    * resolution. No invented second sharpness restore after reconnect. */
   v->sharp_sequence=s->sequence;
   if(result<0)tf_ry_missing(w,TF_RY_BODY);
  }
  uint32_t deadline=now+900u;
  if(!active||(int32_t)(deadline-b->deadline)>0)b->deadline=deadline;
 }
 tf_ry_missing(w,TF_RY_BODY); /* Nonterminating/invalid roster enumerator. */
}
static void tail(TfRyWorld *w,TfRyEnemy *s,TfRyBucket *b,unsigned tick){
 if((tick&0xffffu)%30u||b->bleed_remainder==tick+1u)return;
 TfProcSnapshot snap;if(!snapshot(w,s,b->part,&snap))return;
 if(!snap.cut_active){b->proc_ticks=0;return;} /* Never guess a severed replacement. */
 ProcState *p=state(w);unsigned amount=tf_ry_bleed_amount(snap.part_max);
 b->bleed_remainder=tick+1u;
 if(!amount)return;
 if(!p->io.bleed||p->io.bleed(&s->key,&s->nonce,b->part,amount,tick)!=1)tf_ry_missing(w,TF_RY_TAIL);
}
int tf_procs_begin(TfRyWorld *w,TfRyEnemy *s){
 ProcState *p=state(w);if(!p){tf_ry_missing(w,TF_RY_PROC);return 0;}
 for(TfRyBucket *b=s->buckets;b;b=b->next)if(b->locked){
  if(b->proc!=1&&b->proc!=4&&b->proc!=5){tf_ry_missing(w,TF_RY_PROC);return 0;}
 }
 for(TfRyBucket *b=s->buckets;b;b=b->next)if(b->locked){
  b->proc_ticks=b->proc==1?600:b->proc==4?150:450;b->bleed_remainder=0;
 }
 return 1;
}
void tf_procs_poll(TfRyWorld *w,TfRyEnemy *s,unsigned tick){
 for(TfRyBucket *b=s->buckets;b;b=b->next)if(b->proc_ticks&&b->active){
  if(b->proc==4)body(w,s,b);else if(b->proc==5)tail(w,s,b,tick);
 }
}
int tf_head_contact(TfRyWorld *w,const TfHeadContact *c){
 if(!c||!c->accepted||!c->source_eligible||!c->id.owner||!c->id.generation||!c->id.arm||!c->id.contact||!c->hunter||!c->attack)return 0;
 ProcState *p=state(w);TfRyEnemy *s=tf_ry_find(w,&c->key);if(!p||!s)return 0;
 unsigned active=0;for(TfRyBucket *b=s->buckets;b;b=b->next)if(b->proc==1&&b->proc_ticks)active=1;
 if(!active||((c->computed_ko&255u)&&c->hz_ko&&c->part<8))return 0;
 TfRyAuthority a;
 if(!w->io.authority||!w->io.authority(&s->key,&a)||!a.synchronized||a.owner!=a.peer||a.epoch!=s->epoch){tf_ry_missing(w,TF_RY_AUTHORITY);return 0;}
 TfProcSnapshot snap;if(!snapshot(w,s,c->part,&snap)||!snap.head_valid||snap.head_part>=8){tf_ry_missing(w,TF_RY_HEAD);return 0;}
 HeadSeen *old=0;for(HeadSeen *h=p->heads;h;h=h->next)if(same_key(&h->key,&c->key)&&h->owner==c->id.owner&&h->generation==c->id.generation&&h->part==c->part){old=h;break;}
 if(old&&c->id.contact<=old->emission)return 0;
 HeadSeen *h=old?old:alloc(w,sizeof *h);if(!h)return 0;
 if(!p->io.head){if(!old)w->io.free(h);tf_ry_missing(w,TF_RY_HEAD);return 0;}
 int result=p->io.head(c,snap.head_part,snap.head_hz);
 if(result==0){if(!old)w->io.free(h);tf_ry_missing(w,TF_RY_HEAD);return 0;}
 h->key=c->key;h->owner=c->id.owner;h->generation=c->id.generation;h->part=c->part;h->emission=c->id.contact;
 if(!old){h->next=p->heads;p->heads=h;}
 if(result<0){tf_ry_missing(w,TF_RY_HEAD);return 0;}return 1;
}
