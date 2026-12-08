#include "ms.h"
#include "tf_enemy.h"
#if defined(WP_TF_RYUKI_OBSERVE) || defined(WP_TF_RYUKI_PRODUCTION)
#include "tf_ryuki_observe.h"
#endif
static TfRyWorld world;
static tf_ry_native_sample sample;
static void diagnostic(unsigned kind,uint32_t count){
#ifndef WP_TF_RYUKI_PRODUCTION
 if(count==1)logf("tonfa W8: unimplemented/rejected adapter %u count %u",kind,count);
#else
 (void)kind;(void)count;
#endif
}
static void initialize(void){if(!world.io.diagnostic)world.io.diagnostic=diagnostic;}
void tf_enemy_bind(const TfRyAdapters *a,tf_ry_native_sample fn){
 initialize();
 /* Rebinding a live allocator could release memory through a different heap. */
 if(world.enemies){tf_ry_missing(&world,TF_RY_LIFETIME);return;}
 if(a)world.io=*a;if(!world.io.diagnostic)world.io.diagnostic=diagnostic;sample=fn;
}
TfRyWorld *tf_enemy_world(void){initialize();return &world;}
int tf_enemy_sample(uint32_t monster,TfRyNativeSample *out){
 initialize();if(!sample||!sample(monster,out)){tf_ry_missing(&world,TF_RY_LIFETIME);return 0;}return 1;
}
int tf_enemy_on_hit(const TfRyContact *c){
 initialize();TfRyNativeSample s;
 if(!c||!sample||!sample(c->key.enemy,&s)||!s.alive||
  s.key.enemy!=c->key.enemy||s.key.record!=c->key.record||s.key.serial!=c->key.serial||
  s.key.species!=c->key.species||s.key.quest!=c->key.quest||s.key.spawn!=c->key.spawn){
  tf_ry_missing(&world,TF_RY_CONTACT);return 0;
 }
 return tf_ry_hit(&world,c);
}
void tf_enemy_tick(uint32_t monster){
 initialize();TfRyNativeSample s;
 if(!sample||!sample(monster,&s)){tf_ry_missing(&world,TF_RY_LIFETIME);return;}
 tf_ry_tick(&world,&s.key,s.frame,s.dt,s.tick,s.area,s.alive);
}
void tf_enemy_destroy(uint32_t monster){
#if defined(WP_TF_RYUKI_OBSERVE) || defined(WP_TF_RYUKI_PRODUCTION)
 tf_ryuki_observe_destroy(monster);
#endif
 initialize();tf_ry_destroy(&world,monster);}
void tf_enemy_quest(uint32_t quest){initialize();tf_ry_quest(&world,quest);}
void tf_enemy_reset(const TfEnemyKey *key){initialize();if(key)tf_ry_reset(&world,key);else tf_ry_missing(&world,TF_RY_RESET);}
