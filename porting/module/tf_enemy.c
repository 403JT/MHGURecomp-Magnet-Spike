#include "tf_enemy.h"
#include "tf_procs.h"

static void zero(void *p,uint32_t n){uint8_t *b=p;while(n--)*b++=0;}
static void copy(void *p,const void *q,uint32_t n){uint8_t *a=p;const uint8_t *b=q;while(n--)*a++=*b++;}
static int equal(const void *p,const void *q,uint32_t n){const uint8_t *a=p,*b=q;while(n--)if(*a++!=*b++)return 0;return 1;}
void tf_ry_missing(TfRyWorld *w,unsigned k){if(k<TF_RY_MISS_COUNT){
 if(w->missed[k]!=0xffffffffu)w->missed[k]++;
 if(w->io.diagnostic)w->io.diagnostic(k,w->missed[k]);}}
static void *allocate(TfRyWorld *w,uint32_t n){void *p=0;
 if(w->io.alloc&&w->io.free)p=w->io.alloc(n);
 if(!p)tf_ry_missing(w,TF_RY_ALLOC);else zero(p,n);return p;}
void tf_ry_init(TfRyWorld *w,const TfRyAdapters *a){zero(w,sizeof *w);if(a)w->io=*a;}
TfRyEnemy *tf_ry_find(TfRyWorld *w,const TfEnemyKey *k){
 for(TfRyEnemy *s=w->enemies;s;s=s->next)if(equal(&s->key,k,sizeof *k))return s;return 0;}
static void release(TfRyWorld *w,TfRyEnemy *s,unsigned fx){
 if(fx)tf_procs_enemy_clear(w,&s->key);
 if(fx&&(!w->io.release_fx||!w->io.release_fx(s)))tf_ry_missing(w,TF_RY_RELEASE_FX);
 while(s->buckets){TfRyBucket *b=s->buckets;s->buckets=b->next;w->io.free(b);}
 while(s->seen){TfRySeen *a=s->seen;s->seen=a->next;w->io.free(a);}
 while(s->recipients){TfRyRecipient *r=s->recipients;s->recipients=r->next;w->io.free(r);}
 while(s->volumes){TfRyVolumeNode *v=s->volumes;s->volumes=v->next;w->io.free(v);}
 w->io.free(s);
}
void tf_ry_destroy(TfRyWorld *w,uint32_t enemy){TfRyEnemy **p=&w->enemies;
 while(*p){TfRyEnemy *s=*p;if(s->key.enemy==enemy){*p=s->next;release(w,s,1);}else p=&s->next;}}
void tf_ry_quest(TfRyWorld *w,uint32_t q){if(q==w->quest)return;
 while(w->enemies)tf_ry_destroy(w,w->enemies->key.enemy);tf_procs_clear(w);w->quest=q;}
void tf_ry_reset(TfRyWorld *w,const TfEnemyKey *k){tf_ry_destroy(w,k->enemy);}
TfRyEnemy *tf_ry_spawn(TfRyWorld *w,const TfEnemyKey *k,unsigned area){
 if(!k||!k->enemy||!k->record||!k->quest||!k->spawn||k->quest!=w->quest){tf_ry_missing(w,TF_RY_LIFETIME);return 0;}
 TfRyEnemy *s=tf_ry_find(w,k);if(s)return s;
 /* Same pointer with different record/serial/species/spawn cannot inherit. */
 tf_ry_destroy(w,k->enemy);s=allocate(w,sizeof *s);if(!s)return 0;
 s->key=*k;s->area=area;s->alive=1;s->next=w->enemies;w->enemies=s;return s;
}
uint32_t tf_ry_threshold(unsigned base,unsigned step,unsigned n){
 if(!n||!step)return base;unsigned extra;
 if(n>=15||step>9999u>>(n-1))extra=9999;else extra=step<<(n-1);
 return base>0xffffffffu-extra?0xffffffffu:base+extra;
}
/* Volatile single precision boundaries reproduce source cvttss2si stores.
 * Base source ext[1] is an int. No integer rational approximation replaces
 * the original f32 arithmetic; three separate truncations are intentional. */
int32_t tf_ry_weight(int32_t value,unsigned bars,int focus,unsigned ex){
 if(value<0||value>1000000||bars>5||focus<-1||focus>1)return 0;
 if(bars){volatile float factor=(float)(100+5*bars)*0.01f;
  volatile float v=(float)value*factor;value=(int32_t)v;}
 if(focus){volatile float v=(float)value*(focus>0?1.15f:0.80f);value=(int32_t)v;}
 volatile float factor=ex?1050.0f*0.001f:1.0f;
 volatile float v=(float)value*factor;
 if(v<=0.0f)v=1.0f;return (int32_t)v;
}
static TfRyBucket *bucket(TfRyEnemy *s,unsigned part){
 for(TfRyBucket *b=s->buckets;b;b=b->next)if(b->part==part)return b;return 0;}
static unsigned proc(const TfRyVolume *v){
 if(v->anatomy==1&&v->ko)return 1;
 if(v->anatomy==2&&v->cut)return 5;
 return v->anatomy==3?4:0;
}
int tf_ry_derive(TfRyWorld *w,TfRyEnemy *s,const TfRyVolume *v,unsigned n){
 if(!s||(!v&&n)||n>65535)return 0;
 /* Validate the COMPLETE mode sample before mutating any old map. */
 for(unsigned i=0;i<n;i++)if(v[i].active){
  if(!proc(v+i)||v[i].part>65535||v[i].hz>65535){tf_ry_missing(w,TF_RY_ANATOMY);return 0;}
  for(unsigned j=0;j<i;j++)if(v[j].active&&v[j].part==v[i].part&&
   (proc(v+j)!=proc(v+i)||v[j].revision!=v[i].revision)){tf_ry_missing(w,TF_RY_ANATOMY);return 0;}
 }
 /* Preallocate additions so allocation failure leaves old state intact. */
 TfRyVolumeNode *volumes=0;
 for(unsigned i=0;i<n;i++){
  for(unsigned j=0;j<i;j++)if(v[j].volume==v[i].volume){tf_ry_missing(w,TF_RY_ANATOMY);goto bad_volume;}
  TfRyVolumeNode *p=allocate(w,sizeof *p);if(!p)goto bad_volume;
  p->value=v[i];p->next=volumes;volumes=p;
 }
 TfRyBucket *add=0;unsigned count=0;
 for(unsigned i=0;i<n;i++)if(v[i].active&&!bucket(s,v[i].part)){
  int exists=0;for(TfRyBucket *b=add;b;b=b->next)if(b->part==v[i].part)exists=1;
  if(exists)continue;
  TfRyBucket *b=allocate(w,sizeof *b);if(!b){while(add){b=add;add=b->next;w->io.free(b);}goto bad_volume;}
  b->part=v[i].part;b->ordinal=s->bucket_count+count++;b->next=add;add=b;
 }
 while(add){TfRyBucket *b=add;add=b->next;b->next=s->buckets;s->buckets=b;s->bucket_count++;}
 for(TfRyBucket *b=s->buckets;b;b=b->next)b->active=0;
 for(unsigned i=0;i<n;i++)if(v[i].active){TfRyBucket *b=bucket(s,v[i].part);unsigned p=proc(v+i);
  /* Preserve an immutable pending intent across break/transform. If its part
   * disappears it is not delivered against a guessed replacement; Phase 2
   * receives inactive state and must resolve or fail explicitly. */
  b->active=1;
  if(!b->locked){
   b->proc=p;b->revision=v[i].revision;b->base=p==1?300:p==5?200:400;b->step=b->base;
   b->threshold=tf_ry_threshold(b->base,b->step,b->detonations);
   if(b->buildup>b->threshold)b->buildup=b->threshold;
  }
 }
 while(s->volumes){TfRyVolumeNode *p=s->volumes;s->volumes=p->next;w->io.free(p);}s->volumes=volumes;
 return 1;
bad_volume:while(volumes){TfRyVolumeNode *p=volumes;volumes=p->next;w->io.free(p);}return 0;
}
static int authority(TfRyWorld *w,TfRyEnemy *s,TfRyAuthority *a){
 if(!w->io.authority||!w->io.authority(&s->key,a)||!a->synchronized||!a->epoch||a->peer!=a->owner){
  tf_ry_missing(w,TF_RY_AUTHORITY);return 0;}
 if(s->epoch&&a->epoch<s->epoch){tf_ry_missing(w,TF_RY_AUTHORITY);return 0;}
 if(s->epoch==a->epoch&&s->authority_owner!=a->owner){tf_ry_missing(w,TF_RY_AUTHORITY);return 0;}
 /* A higher epoch requires restore of a synchronized complete checkpoint;
  * accepting a fresh native owner bit would forget consumed nonces. */
 if(s->epoch&&a->epoch!=s->epoch){tf_ry_missing(w,TF_RY_TRANSPORT);return 0;}
 s->epoch=a->epoch;s->authority_owner=a->owner;return 1;
}
static int journal(TfRyWorld *w,TfRyEnemy *s,unsigned op,const void *data){
 if(s->in_doubt)return 0;
 int r=w->io.journal?w->io.journal(s,op,data):0;
 if(r!=1){tf_ry_missing(w,TF_RY_JOURNAL);if(r<0)s->in_doubt=1;return 0;}
 s->revision++;return 1;
}
static void effect(TfRyWorld *w,TfRyEnemy *s,TfRyBucket *b,unsigned id){
 if(!w->io.effect||!w->io.effect(s,b,id))tf_ry_missing(w,TF_RY_FX);
}
static void hud(TfRyWorld *w,TfRyEnemy *s,TfRyBucket *b){
 if(!w->io.hud||!w->io.hud(s,b))tf_ry_missing(w,TF_RY_HUD);
}
static TfRySeen *watermark(TfRyEnemy *s,const TfRyContact *c){
 for(TfRySeen *a=s->seen;a;a=a->next)if(a->part==c->part&&a->id.owner==c->id.owner)return a;return 0;
}
static void remember(TfRyEnemy *s,TfRySeen *hit,const TfRyContact *c,unsigned fresh){
 hit->id=c->id;hit->part=c->part;if(fresh){hit->next=s->seen;s->seen=hit;}
}
static void discard(TfRyWorld *w,TfRySeen *hit,unsigned fresh){if(fresh)w->io.free(hit);}
int tf_ry_hit(TfRyWorld *w,const TfRyContact *c){
 if(!c||((c->flags&7)!=7)||(c->flags&(TF_RY_FRIENDLY|TF_RY_TERRAIN|TF_RY_IMMUNE))||
  !c->id.owner||!c->id.generation||!c->id.arm||!c->id.contact||!c->hunter||!c->attack||!c->resource||
  c->source_hit>=117||c->id.hit!=c->source_hit||c->source_action>=153){
  tf_ry_missing(w,TF_RY_CONTACT);return 0;}
 TfRyEnemy *s=tf_ry_find(w,&c->key);TfRyAuthority a;
 if(!s){tf_ry_missing(w,TF_RY_LIFETIME);return 0;}
 if(!s->alive||!authority(w,s,&a)||c->epoch!=a.epoch||s->in_doubt)return 0;
 TfRyBucket *b=bucket(s,c->part);if(!b||!b->active)return 0;
 TfRySeen *hit=watermark(s,c);unsigned fresh=hit==0;
 if(hit&&c->id.contact<=hit->id.contact)return 0;
 int volume_match=0;
 for(TfRyVolumeNode *v=s->volumes;v;v=v->next)if(v->value.volume==c->volume&&v->value.active&&
  v->value.part==c->part&&v->value.hz==c->hz)volume_match=1;
 if(!volume_match){tf_ry_missing(w,TF_RY_CONTACT);return 0;}
 /* Finisher row provenance must agree with W5's four actual source rows. */
 int fin=c->source_hit==12||c->source_hit==14||c->source_hit==27||c->source_hit==28;
 if(fin!=!!(c->flags&TF_RY_FINISHER)){tf_ry_missing(w,TF_RY_CONTACT);return 0;}
 if(fresh)hit=allocate(w,sizeof *hit);if(!hit)return 0;
 if(fin){
  unsigned count=0;for(TfRyBucket *p=s->buckets;p;p=p->next)if(p->active&&p->buildup>=p->threshold)count++;
  if(s->countdown||s->locked_count||s->submitted||!count||s->sequence==0xffffffffu){
   if(journal(w,s,TF_RY_OBSERVE,c))remember(s,hit,c,fresh);else discard(w,hit,fresh);return 0;
  }
  if(!journal(w,s,TF_RY_LOCK,c)){discard(w,hit,fresh);return 0;}
  s->nonce=(TfRyNonce){s->key.quest,s->key.spawn,s->key.serial,s->key.species,++s->sequence};
  s->locked_count=count;s->countdown=50;s->source_owner=c->id.owner;s->source_generation=c->id.generation;
  remember(s,hit,c,fresh);
  for(TfRyBucket *p=s->buckets;p;p=p->next)if(p->active&&p->buildup>=p->threshold){p->locked=p->pending=1;effect(w,s,p,TF_RY_LOCK_FX);}
  unsigned ticks=count==1?300:count==2?600:1200;
  if(!w->io.kyomei||!w->io.kyomei(s,&s->nonce,ticks))tf_ry_missing(w,TF_RY_KYOMEI);
  return (int)count;
 }
 int32_t amount=tf_ry_weight(c->weight,c->combo_bars,(int)c->focus,c->ex_buff);
 if(!amount){discard(w,hit,fresh);tf_ry_missing(w,TF_RY_CONTACT);return 0;}
 if(c->flags&TF_RY_BONUS)amount*=3; /* MATCHED already required; never a GU skill guess. */
 if(!journal(w,s,TF_RY_ACCUMULATE,c)){discard(w,hit,fresh);return 0;}
 remember(s,hit,c,fresh);
 unsigned room=b->threshold-b->buildup;b->buildup+=((unsigned)amount>room?room:(unsigned)amount);
 effect(w,s,b,b->buildup*100u/b->threshold<50?TF_RY_GREEN:b->buildup<b->threshold?TF_RY_YELLOW:TF_RY_RED);
 hud(w,s,b);return amount;
}
static void submit(TfRyWorld *w,TfRyEnemy *s){
 if(s->submitted||s->in_doubt||!s->locked_count)return;
 TfRyAuthority a;if(!authority(w,s,&a))return;
 if(!journal(w,s,TF_RY_SUBMIT,&s->nonce))return;
 /* Mark BEFORE external callback. A lost/unknown callback never permits an
  * untagged retry after ownership changes; external token query is required. */
 s->submitted=1;
 int r=w->io.burst?w->io.burst(s,&s->nonce):0;
 if(r!=1){tf_ry_missing(w,TF_RY_BURST);s->in_doubt=1;return;}
 tf_procs_begin(w,s);
 for(TfRyBucket *b=s->buckets;b;b=b->next)if(b->locked){
  b->buildup=0;if(b->detonations!=0xffffffffu)b->detonations++;
  b->threshold=tf_ry_threshold(b->base,b->step,b->detonations);b->locked=b->pending=0;
  /* Proc timers/delivery belong to Phase 2. Do not start phantom procs. */
  effect(w,s,b,TF_RY_DETONATE);hud(w,s,b);
 }
 s->locked_count=0;s->submitted=0;
}
int tf_ry_tick(TfRyWorld *w,const TfEnemyKey *k,uint32_t frame,uint32_t dt,uint32_t global_tick,unsigned area,unsigned alive){
 TfRyEnemy *s=tf_ry_find(w,k);if(!s)return 0;
 if(!alive){tf_ry_destroy(w,k->enemy);return 0;}
 if(s->frame_valid&&(int32_t)(frame-s->frame)<=0)return 0;
 /* Bound dt to 1s: a pause/resume or huge clock jump requires explicit catchup
  * from the authoritative scheduler, never an unbounded callback loop. */
 if(dt>60u*65536u){tf_ry_missing(w,TF_RY_LIFETIME);return 0;}
 TfRyAuthority a;if(!authority(w,s,&a)||s->in_doubt)return 0;
 uint32_t sum=s->remainder+dt,ticks=sum/131072u;s->remainder=sum%131072u;
 if(s->phase_valid&&s->source_tick+ticks!=global_tick){s->remainder=sum-dt;tf_ry_missing(w,TF_RY_LIFETIME);return 0;}
 TfRyTickRequest request={frame,dt,global_tick,area};
 if(!journal(w,s,TF_RY_CLOCK,&request)){s->remainder=sum-dt;return 0;}
 if(area!=s->area){if(!w->io.release_fx||!w->io.release_fx(s))tf_ry_missing(w,TF_RY_RELEASE_FX);s->fx_generation++;s->area=area;}
 s->frame=frame;s->frame_valid=1;
 if(!s->phase_valid){s->source_tick=global_tick-ticks;s->phase_valid=1;}
 for(unsigned i=0;i<ticks;i++){
  s->source_tick++;
  for(TfRyBucket *b=s->buckets;b;b=b->next)if(b->proc_ticks)b->proc_ticks--;
  if(s->countdown&&!--s->countdown)submit(w,s);
  tf_procs_poll(w,s,s->source_tick);
  for(TfRyBucket *b=s->buckets;b;b=b->next)if(b->active){
   unsigned phase=(s->source_tick&0xffffu)+b->ordinal;
   if(b->buildup&&b->buildup==b->threshold&&phase%60u==0)effect(w,s,b,TF_RY_READY);
   if(b->locked&&phase%15u==0)effect(w,s,b,TF_RY_PULSE);
  }
 }
 if(!s->countdown&&s->locked_count&&!s->submitted)submit(w,s);
 return (int)ticks;
}
void tf_ry_interrupt(TfRyWorld *w,unsigned owner,unsigned generation){
 /* Monster locks are committed. Hunter task cancellation belongs to W6;
  * this notification deliberately cannot cancel an accepted pending burst. */
 (void)w;(void)owner;(void)generation;
}

/* Versioned bounded checkpoint. Fixed-width words only. No pointer or native
 * packet layouts. Hash/authentication/lease fencing supplied by transport. */
#define MAGIC 0x31525954u
typedef struct { uint32_t magic,size,nb,ns,nr,nv; TfRyEnemy state; } Header;
typedef struct { uint32_t part,ordinal,proc,base,step,threshold,buildup,detonations,active,locked,pending,revision,proc_ticks,bleed_remainder,fx_owner; } BucketWire;
uint32_t tf_ry_save(const TfRyEnemy *s,void *dest,uint32_t cap){
 if(!s)return 0;
 uint32_t nb=0,ns=0,nr=0,nv=0;for(const TfRyBucket *b=s->buckets;b;b=b->next)nb++;
 for(const TfRySeen *a=s->seen;a;a=a->next)ns++;for(const TfRyRecipient *r=s->recipients;r;r=r->next)nr++;
 for(const TfRyVolumeNode *v=s->volumes;v;v=v->next)nv++;
 if(nb>65535||ns>65535||nr>65535||nv>65535)return 0;
 uint32_t size=sizeof(Header)+nb*sizeof(BucketWire)+ns*(sizeof(TfRyHitId)+4)+nr*12+nv*sizeof(TfRyVolume);
 if(!dest)return size;if(cap<size)return 0;
 Header h={MAGIC,size,nb,ns,nr,nv,*s};h.state.next=0;h.state.buckets=0;h.state.seen=0;h.state.recipients=0;h.state.volumes=0;
 h.state.key.enemy=h.state.key.record=0;copy(dest,&h,sizeof h);uint8_t *p=(uint8_t *)dest+sizeof h;
 for(const TfRyBucket *b=s->buckets;b;b=b->next){copy(p,&b->part,sizeof(BucketWire));p+=sizeof(BucketWire);}
 for(const TfRySeen *a=s->seen;a;a=a->next){copy(p,&a->id,sizeof a->id);p+=sizeof a->id;copy(p,&a->part,4);p+=4;}
 for(const TfRyRecipient *r=s->recipients;r;r=r->next){copy(p,&r->owner,12);p+=12;}
 for(const TfRyVolumeNode *v=s->volumes;v;v=v->next){copy(p,&v->value,sizeof v->value);p+=sizeof v->value;}
 return size;
}
int tf_ry_restore(TfRyWorld *w,const TfEnemyKey *k,const void *src,uint32_t size,unsigned epoch,unsigned owner){
 if(!k||!k->enemy||!k->record||!k->quest||!k->spawn||!src||size<sizeof(Header)||!epoch||k->quest!=w->quest)return 0;
 if(!w->io.checkpoint||!w->io.checkpoint(k,src,size,epoch,owner)){tf_ry_missing(w,TF_RY_TRANSPORT);return 0;}
 Header h;copy(&h,src,sizeof h);
 if(h.magic!=MAGIC||h.size!=size||h.nb>65535||h.ns>65535||h.nr>65535||h.nv>65535||
  sizeof(Header)+h.nb*sizeof(BucketWire)+h.ns*(sizeof(TfRyHitId)+4)+h.nr*12+h.nv*sizeof(TfRyVolume)!=size||
  h.state.next||h.state.buckets||h.state.seen||h.state.recipients||h.state.volumes||h.state.key.enemy||h.state.key.record||
  h.state.key.quest!=k->quest||h.state.key.spawn!=k->spawn||h.state.key.serial!=k->serial||h.state.key.species!=k->species||
  h.state.epoch>epoch||h.state.countdown>50||h.state.bucket_count!=h.nb||h.state.remainder>=131072||
  h.state.alive!=1||h.state.submitted>1||h.state.in_doubt>1||h.state.phase_valid>1||h.state.locked_count>h.nb||
  (h.state.locked_count&&(!h.state.sequence||h.state.nonce.sequence!=h.state.sequence||
  h.state.nonce.quest!=k->quest||h.state.nonce.spawn!=k->spawn||h.state.nonce.serial!=k->serial||h.state.nonce.species!=k->species)))return 0;
 TfRyEnemy *old=tf_ry_find(w,k);
 if(old&&(epoch<old->epoch||h.state.revision<old->revision||h.state.sequence<old->sequence))return 0;
 TfRyEnemy *s=allocate(w,sizeof *s);if(!s)return 0;*s=h.state;s->key=*k;s->epoch=epoch;s->authority_owner=owner;
 /* Local GU callback serials differ across peers. Preserve source phase and
  * fractional time but establish a fresh local frame on the next tick. */
 s->frame_valid=0;const uint8_t *p=(const uint8_t *)src+sizeof h;unsigned locked=0;
 for(unsigned i=0;i<h.nb;i++,p+=sizeof(BucketWire)){
  TfRyBucket *b=allocate(w,sizeof *b);if(!b)goto bad;copy(&b->part,p,sizeof(BucketWire));
  if(bucket(s,b->part)||(b->proc!=1&&b->proc!=4&&b->proc!=5)||b->part>65535||b->ordinal>=h.nb||
   b->base!=(b->proc==1?300u:b->proc==5?200u:400u)||b->step!=b->base||b->buildup>b->threshold||
   b->threshold!=tf_ry_threshold(b->base,b->step,b->detonations)||b->active>1||b->locked>1||b->pending!=b->locked){w->io.free(b);goto bad;}
  for(TfRyBucket *q=s->buckets;q;q=q->next)if(q->ordinal==b->ordinal){w->io.free(b);goto bad;}
  locked+=b->locked;b->next=s->buckets;s->buckets=b;
 }
 if(locked!=s->locked_count||(s->countdown&&!locked))goto bad;
 for(unsigned i=0;i<h.ns;i++){
  TfRySeen *a=allocate(w,sizeof *a);if(!a)goto bad;copy(&a->id,p,sizeof a->id);p+=sizeof a->id;copy(&a->part,p,4);p+=4;
  if(!a->id.owner||!a->id.generation||!a->id.arm||!a->id.contact||a->id.hit>=117||!bucket(s,a->part)){w->io.free(a);goto bad;}
  for(TfRySeen *q=s->seen;q;q=q->next)if(q->part==a->part&&q->id.owner==a->id.owner){w->io.free(a);goto bad;}
  a->next=s->seen;s->seen=a;
 }
 for(unsigned i=0;i<h.nr;i++,p+=12){TfRyRecipient *r=allocate(w,sizeof *r);if(!r)goto bad;copy(&r->owner,p,12);r->next=s->recipients;s->recipients=r;}
 for(unsigned i=0;i<h.nv;i++,p+=sizeof(TfRyVolume)){
  TfRyVolumeNode *v=allocate(w,sizeof *v);if(!v)goto bad;copy(&v->value,p,sizeof v->value);
  for(TfRyVolumeNode *q=s->volumes;q;q=q->next)if(q->value.volume==v->value.volume){w->io.free(v);goto bad;}
  if(v->value.active>1||v->value.part>65535||v->value.hz>65535||
   (v->value.active&&(!proc(&v->value)||!bucket(s,v->value.part)))){w->io.free(v);goto bad;}
  v->next=s->volumes;s->volumes=v;
 }
 tf_ry_destroy(w,k->enemy);s->next=w->enemies;w->enemies=s;return 1;
bad:release(w,s,0);return 0;
}
