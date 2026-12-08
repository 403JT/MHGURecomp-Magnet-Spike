/* W8 Phase 1. C: tested ARM implementation. S: adapter contracts below.
 * No damage/status/proc delivery occurs in this module. GPL-3.0-or-later. */
#pragma once
#include <stdint.h>
#include <stddef.h>

enum tf_ry_miss { TF_RY_ALLOC,TF_RY_LIFETIME,TF_RY_CONTACT,TF_RY_ANATOMY,
 TF_RY_AUTHORITY,TF_RY_JOURNAL,TF_RY_BURST,TF_RY_KYOMEI,TF_RY_FX,
 TF_RY_HUD,TF_RY_RELEASE_FX,TF_RY_RESET,TF_RY_TRANSPORT,
 TF_RY_PROC,TF_RY_HEAD,TF_RY_BODY,TF_RY_TAIL,TF_RY_MISS_COUNT };
enum tf_ry_event { TF_RY_ACCUMULATE=1,TF_RY_LOCK,TF_RY_SUBMIT,TF_RY_CLOCK,TF_RY_OBSERVE };
enum tf_ry_effect { TF_RY_GREEN=0x14,TF_RY_YELLOW=0x13,TF_RY_RED=0x12,
 TF_RY_READY=0x11,TF_RY_PULSE=0x15,TF_RY_LOCK_FX=0x0e,TF_RY_DETONATE=0x10 };
enum tf_ry_flags { TF_RY_ACCEPTED=1,TF_RY_MATCHED=2,TF_RY_TONFA=4,
 TF_RY_FRIENDLY=8,TF_RY_TERRAIN=16,TF_RY_FINISHER=32,TF_RY_BONUS=64,
 TF_RY_IMMUNE=128 };
/* Pointer values are local lookup fields, NEVER network IDs. The transport
 * joins quest/spawn/species/serial to authenticated local pointers. */
typedef struct { uint32_t enemy,record,serial,species,quest,spawn; } TfEnemyKey;
/* owner is a nonzero stable hunter-incarnation token, not a local pointer.
 * contact is a monotonically increasing semantic source emission number
 * (shared by duplicate volumes of one hit), never reset within this owner
 * incarnation/quest. The authenticated transport sequences each owner's
 * stream before delivery; it must buffer reordered NEW contacts, not discard
 * them using W8's replay watermark. Not GU's collision stamp or BDD index. */
typedef struct { uint32_t owner,generation,arm,hit,event,contact; } TfRyHitId;
typedef struct { uint32_t quest,spawn,serial,species,sequence; } TfRyNonce;
typedef struct { uint32_t peer,owner,epoch,synchronized; } TfRyAuthority;
/* Current active-volume sample supplied by a proved BDD/current-HZ adapter.
 * anatomy: 1=proved anatomical head; 2=proved anatomical tail; 3=other;
 * 0=unresolved (blocks this sample; never guesses a body/head/tail).
 * validity: active=1 includes real attack-specific flags/state predicate.
 * mode changes refresh these samples, not just the accepted volume. */
typedef struct { uint32_t volume,part,hz,active,anatomy,ko,cut,revision; } TfRyVolume;
typedef struct TfRyVolumeNode { struct TfRyVolumeNode *next; TfRyVolume value; } TfRyVolumeNode;
typedef struct {
 TfEnemyKey key; TfRyHitId id;
 /* Local immutable observer snapshots: never serialized as remote pointers. */
 uint32_t hunter,attack,resource,shape,slot,source_action,source_step;
 uint32_t flags,part,hz,volume,source_hit,combo_bars,focus,ex_buff;
 int32_t weight; uint32_t area,epoch;
} TfRyContact;
typedef struct TfRyBucket {
 struct TfRyBucket *next;
 uint32_t part,ordinal,proc,base,step,threshold,buildup,detonations;
 uint32_t active,locked,pending,revision,proc_ticks,bleed_remainder,fx_owner;
} TfRyBucket;
typedef struct TfRySeen { struct TfRySeen *next; TfRyHitId id; uint32_t part; } TfRySeen;
typedef struct TfRyRecipient {
 struct TfRyRecipient *next; uint32_t owner,generation,sharp_sequence;
} TfRyRecipient;
typedef struct TfRyEnemy {
 struct TfRyEnemy *next; TfEnemyKey key;
 TfRyBucket *buckets; TfRySeen *seen; TfRyRecipient *recipients; TfRyVolumeNode *volumes;
 uint32_t bucket_count,sequence,revision,area,alive,epoch,authority_owner;
 uint32_t countdown,locked_count,source_owner,source_generation;
 uint32_t frame,frame_valid,remainder,source_tick,phase_valid;
 uint32_t submitted,in_doubt,fx_generation;
 TfRyNonce nonce;
} TfRyEnemy;
struct TfRyWorld;
typedef struct {
 void *(*alloc)(uint32_t); void (*free)(void *);
 void (*diagnostic)(unsigned,uint32_t);
 int (*authority)(const TfEnemyKey *,TfRyAuthority *);
 /* journal is an atomic durable CAS on (key,revision,epoch). It MUST also
  * validate a non-revoked owner lease and deduplicate immutable hit/nonce.
  * 1 = durably committed; 0 = definitely not committed; -1 = unknown.
  * Its authenticated checkpoint contains ALL buckets/seen/timers/nonce,
  * not just native b161c's selected owner. Callback must not reenter W8. */
 int (*journal)(const TfRyEnemy *,unsigned,const void *);
 /* Authenticated freshest durable checkpoint + exclusive new epoch lease.
  * Required even on an empty receiving peer; no trust in a sender integer. */
 int (*checkpoint)(const TfEnemyKey *,const void *,uint32_t,unsigned,unsigned);
 /* One idempotent durable outbox delivery per nonce. For Phase 1 this only
  * schedules: no GU damage path exists yet. Same 1/0/-1 result contract.
  * Native transaction+outbox atomicity is an explicit Phase 2/connected gate. */
 int (*burst)(const TfRyEnemy *,const TfRyNonce *);
 /* Idempotent by nonce; enumerates every same-area Tonfa hunter, then W7
  * adds/saturates 300/600/1200 ticks and sets its max/pause. */
 int (*kyomei)(const TfRyEnemy *,const TfRyNonce *,unsigned);
 int (*effect)(const TfRyEnemy *,const TfRyBucket *,unsigned);
 int (*hud)(const TfRyEnemy *,const TfRyBucket *);
 int (*release_fx)(const TfRyEnemy *);
} TfRyAdapters;
typedef struct TfRyWorld { TfRyEnemy *enemies; TfRyAdapters io; uint32_t quest,missed[TF_RY_MISS_COUNT]; void *procs; } TfRyWorld;
typedef struct { uint32_t frame,dt,tick,area; } TfRyTickRequest;

void tf_ry_init(TfRyWorld *,const TfRyAdapters *);
void tf_ry_missing(TfRyWorld *,unsigned);
TfRyEnemy *tf_ry_find(TfRyWorld *,const TfEnemyKey *);
TfRyEnemy *tf_ry_spawn(TfRyWorld *,const TfEnemyKey *,unsigned);
void tf_ry_destroy(TfRyWorld *,uint32_t);
void tf_ry_quest(TfRyWorld *,uint32_t);
void tf_ry_reset(TfRyWorld *,const TfEnemyKey *);
int tf_ry_derive(TfRyWorld *,TfRyEnemy *,const TfRyVolume *,unsigned);
int tf_ry_hit(TfRyWorld *,const TfRyContact *);
int tf_ry_tick(TfRyWorld *,const TfEnemyKey *,uint32_t,uint32_t,uint32_t,unsigned,unsigned);
uint32_t tf_ry_threshold(unsigned,unsigned,unsigned);
int32_t tf_ry_weight(int32_t,unsigned,int,unsigned);
void tf_ry_interrupt(TfRyWorld *,unsigned,unsigned);
/* Receiver must authenticate/fence epoch before invoking restore. No wire
 * packet casting; pointers excluded from snapshots. Max sizes validated. */
uint32_t tf_ry_save(const TfRyEnemy *,void *,uint32_t);
int tf_ry_restore(TfRyWorld *,const TfEnemyKey *,const void *,uint32_t,unsigned,unsigned);

/* Native glue. Missing lifetime sample is logged and has no side effects.
 * All old pointers must be validated through manager membership BEFORE reads.
 * frame is an absolute monotonic GU update serial; dt is unsigned Q16 GUf;
 * tick is absolute source30Hz phase, preserved across area moves. */
typedef struct { TfEnemyKey key; uint32_t frame,dt,tick,area,alive; } TfRyNativeSample;
typedef int (*tf_ry_native_sample)(uint32_t,TfRyNativeSample *);
void tf_enemy_bind(const TfRyAdapters *,tf_ry_native_sample);
int tf_enemy_on_hit(const TfRyContact *);
void tf_enemy_tick(uint32_t);
void tf_enemy_destroy(uint32_t);
void tf_enemy_quest(uint32_t);
void tf_enemy_reset(const TfEnemyKey *);
TfRyWorld *tf_enemy_world(void);
int tf_enemy_sample(uint32_t,TfRyNativeSample *);
