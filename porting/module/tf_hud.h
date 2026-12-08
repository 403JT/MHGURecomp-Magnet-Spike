/* Pure snapshot renderer and the existing native HUD dispatcher seam. */
#pragma once
#include <stdint.h>
struct tf_state;
typedef struct { int32_t combo,ex,timer,timer_max; uint16_t kyomei,kyomei_max,pulse,glow; uint8_t valid,mode,kenbu,hits; } TfHudView;
typedef struct { float x,y,w,h,u0,v0,u1,v1; uint32_t colour; uint8_t visible; } TfHudLayer;
#define TF_HUD_CAP 43
typedef struct { TfHudLayer layer[TF_HUD_CAP]; } TfHudPlan;
typedef struct { const void *owner; uint32_t quest; float remainder; uint16_t phase; } TfHudClock;
void tf_hud_clock(TfHudClock *,const void *,uint32_t,unsigned,float);
void tf_hud_plan(const TfHudView *,TfHudPlan *);
void tf_hud_after(struct tf_state *,float);
int tf_hud_load_c(uint32_t *);
int tf_hud_c(uint32_t *);
