/* One dispatcher per beta.4 hook. Tonfa STUB has no mechanics/resources.
 * Address-only resources (text/icons/file IDs) use the registered MS namespace;
 * they do not infer hunter identity from a class, model, or cursor. */
#include "ms.h"
#include "tf_resources.h"
#include "tf_hand.h"
/* W8 BEGIN */
#include "tf_enemy.h"
int wp_tf_enemy_destroy_c(uint32_t *r){tf_enemy_destroy(r[R0]);return 0;}
/* W8 END */
#ifdef WP_TF_ENGINE
#include "tf_engine.h"
#include "tf_hud.h"
#include "tf_combat.h"
#include "tf_guard_native.h"
/* W26 S3c: observer-only midpoint at 0x16b3c8 (sCollision::update player loop). */
void wp_tf_evade_contact_c(uint32_t *r,const uint32_t *orig_sp){tf_evade_contact_c(r,orig_sp);}
/* W22c: full-frame guard midpoints (0x2f2d54, 0x2f2d84, 0x2f0790). */
int wp_tf_guard_stamina_c(uint32_t *r,void *sp){return tf_guard_stamina_c(r,sp);}
int wp_tf_guard_angle_c(uint32_t *r,void *sp){return tf_guard_angle_c(r,sp);}
int wp_tf_guard_response_c(uint32_t *r,void *sp){return tf_guard_response_c(r,sp);}
#endif
#define DECL(n) extern int n##_c(uint32_t *)
#define SHARED(n) DECL(n); int wp_##n##_c(uint32_t *r) {return n##_c(r);}
#define HUNTER(n,reg) DECL(n); int wp_##n##_c(uint32_t *r) {return wp_hunter_kind((uint8_t *)r[reg])==WP_MS ? n##_c(r) : wp_tonfa_stub_fallthrough(r);}
int wp_tonfa_stub_fallthrough(uint32_t *r) {(void)r;return 0;}
static int wp_tonfa_stub_reject(uint32_t *r) {r[R0]=0;return 1;}

/* Equipment handlers dispatch namespace/local ID internally. */
SHARED(ms_base) SHARED(ms_base_find) SHARED(ms_level)
SHARED(ms_forge_create) SHARED(ms_forge_process) SHARED(ms_tree_forge_count)
SHARED(ms_box_ptr) SHARED(ms_box_loaded)
/* PWL signatures carry class/model, no equipment or hunter. Both descriptors
 * deliberately share GS donor-1 carry/display/gimmick values for this stub. */
#ifdef WP_TF_RESOURCES
#define PWL(n,field) DECL(n); int wp_##n##_c(uint32_t *r) { int h=tf_pwl_metadata_c(r,field); return h==1 ? 1:n##_c(r); }
PWL(ms_pwl_gmk,0) PWL(ms_pwl_disp,1) PWL(ms_pwl_carry,2) PWL(ms_pwl_sub,3)
#else
SHARED(ms_pwl_gmk) SHARED(ms_pwl_disp) SHARED(ms_pwl_carry) SHARED(ms_pwl_sub)
#endif
/* W6: existing motion dispatcher extension; no additional native hook. */
#ifdef WP_TF_ENGINE
DECL(ms_motion);
int wp_ms_motion_c(uint32_t *r){unsigned k=wp_hunter_kind((uint8_t *)r[R0]);return k==WP_TONFA?tf_motion_c(r):k==WP_MS?ms_motion_c(r):wp_tonfa_stub_fallthrough(r);}
#else
HUNTER(ms_motion,R0)
#endif
DECL(ms_attach);
int wp_ms_attach_c(uint32_t *r)
{
    unsigned k=wp_hunter_kind((uint8_t *)r[R1]);
    return k==WP_TONFA ? tf_attach_c(r) : k==WP_MS ? ms_attach_c(r) : wp_tonfa_stub_fallthrough(r);
}
DECL(ms_setmotion);
int wp_ms_setmotion_c(uint32_t *r)
{
    /* This is a generic UNIT hook, not a hunter-only hook. Look up ownership
     * before reading any hunter-layout fields of a possibly small object. */
    return wp_motion_is_ms((uint8_t *)r[R0]) ? ms_setmotion_c(r) : wp_tonfa_stub_fallthrough(r);
}
/* beta.6/beta.7.5 HUD hooks: 0x6463fc (r0 widget) and 0x56e1a8 (r0 widget, r1 file).
 * Under WP_MULTI, ms_hud.c gates both on wp_hunter_kind(local_hunter()) == WP_MS
 * and ms_find(p), so Tonfa and native hunters keep GU's layout and update. */
DECL(ms_hud);
int wp_ms_hud_c(uint32_t *r) {
#ifdef WP_TF_ENGINE
if(tf_hud_c(r))return 1;
#endif
return ms_hud_c(r);}
DECL(ms_hud_load);
int wp_ms_hud_load_c(uint32_t *r) {
#ifdef WP_TF_ENGINE
if(tf_hud_load_c(r))return 1;
#endif
return ms_hud_load_c(r);}
DECL(ms_wsync);
int wp_ms_wsync_c(uint32_t *r) {return wp_info_kind((const uint8_t *)r[R0])==WP_MS ? ms_wsync_c(r) : wp_tonfa_stub_fallthrough(r);}
int wp_ms_wsync2_c(uint32_t *r) {return wp_ms_wsync_c(r);}

DECL(ms_snd_file);
int wp_ms_snd_file_c(uint32_t *r)
{
    if (r[R1]!=MS_CLASS) return wp_tonfa_stub_fallthrough(r);
    const uint8_t *entry=(const uint8_t *)r[R2];
    struct wp_identity id=entry ? wp_resolve(FIELD(uint16_t,entry,4)&31u,FIELD(uint16_t,entry,6)) : wp_resolve(0,0);
    if (id.kind==WP_MS) return ms_snd_file_c(r);
    /* W12 BEGIN: existing registry class bank only; no wh750 model bank. */
    extern int tf_equipment_sound_file(uint32_t *,struct wp_identity);
    if (tf_equipment_sound_file(r,id)) return 1;
    /* W12 END */
    return wp_tonfa_stub_reject(r); /* no MS banks bound to Tonfa */
}
DECL(ms_tree_model_file);
int wp_ms_tree_model_file_c(uint32_t *r)
{
    if (r[R1]!=MS_CLASS) return wp_tonfa_stub_fallthrough(r);
    /* L2-F1M: reject raw unready/disabled final records before identity mutation. */
#ifdef WP_TF_RESOURCES
    if(tf_model_reject_unready_c(r))return 1;
#endif
    struct wp_identity id=wp_hunter_identity((uint8_t *)r[R0]);
    /* L1-A BEGIN: final model selection never aliases the wh750 prototype. */
    if(id.ns==WP_NS_TONFA_FINAL)return tf_equipment_final_model_file(r,id);
    /* L1-A END */
#ifdef WP_TF_RESOURCES
    if(tf_model_file_c(r))return 1;
#endif
    if (id.kind==WP_MS) return ms_tree_model_file_c(r);
    if (id.kind==WP_TONFA && wp_populated(id) && !r[R2]) {
        r[R1]=0;r[R3]=1;return 0; /* PLACEHOLDER: native GS donor model */
    }
    return wp_tonfa_stub_reject(r);
}
/* These hooks consume distinct registered synthetic IDs/icon IDs/message
 * names, so both kinds share the registry lookup; no Tonfa entries yet. */
SHARED(ms_icon_rect) SHARED(ms_local_text)
DECL(ms_local_file_id);
int wp_ms_local_file_id_c(uint32_t *r,uint32_t original_r10,const uint32_t *original_sp)
{
#ifdef WP_TF_RESOURCES
    if(tf_file_id_c(r,original_r10,original_sp))return 1;
#else
    (void)original_r10;(void)original_sp;
#endif
    return ms_local_file_id_c(r);
}
#ifdef WP_TF_COMBAT_TEST
DECL(ms_local_hit_sound);
extern int tf_local_hit_sound_c(uint32_t *);
int wp_ms_local_hit_sound_c(uint32_t *r) {return tf_local_hit_sound_c(r) ? 1 : ms_local_hit_sound_c(r);}
#else
SHARED(ms_local_hit_sound) /* attack owner at R2+0x70; kind-filtered ms_find */
#endif
/* Pin callbacks receive monsters/global update. Owner validity calls the
 * kind-filtered ms_find; no Tonfa owner can acquire a pin lock. */
SHARED(ms_local_pin_ai) SHARED(ms_local_pin_action)
/* W8 BEGIN: one existing adb3c dispatcher, always native continuation. */
DECL(ms_local_pin_update);
int wp_ms_local_pin_update_c(uint32_t *r)
{
    tf_enemy_tick(r[R0]);
    return ms_local_pin_update_c(r);
}
/* W8 END */
SHARED(ms_local_quick_message)
/* W6: same-pass rejection is confined to source-owned Tonfa attack slots. */
#ifdef WP_TF_ENGINE
DECL(ms_local_attack_live);
extern int tf_hits_live_c(uint32_t *);
int wp_ms_local_attack_live_c(uint32_t *r){if(tf_attack_live_c(r))return 1;tf_hits_live_c(r);return ms_local_attack_live_c(r);}
#else
SHARED(ms_local_attack_live)
#endif
extern int ms_local_world_shape_c(uint32_t *,const uint8_t *,float *,unsigned);
#ifdef WP_TF_ENGINE
extern int tf_hits_world_c(uint32_t *,const uint8_t *,float *,unsigned);
#endif
int wp_ms_local_world_shape_c(uint32_t *r,const uint8_t *record,float *shape,unsigned index)
{
#ifdef WP_TF_ENGINE
 tf_hits_world_c(r,record,shape,index);
#endif
 return ms_local_world_shape_c(r,record,shape,index);
} /* both consumers require exact owned resources/shape/generation */
extern int ms_local_cancel_range_c(uint32_t *,unsigned);
int wp_ms_local_cancel_range_c(uint32_t *r,unsigned row)
{
#ifdef WP_TF_ENGINE
 if(wp_hunter_kind((uint8_t *)r[R0])==WP_TONFA)return tf_cancel_c(r,row);
#endif
 return wp_hunter_kind((uint8_t *)r[R0])==WP_MS ? ms_local_cancel_range_c(r,row) : wp_tonfa_stub_fallthrough(r);
}
extern int ms_local_icon_tex_c(uint32_t *,uint32_t,const uint32_t *);
int wp_ms_local_icon_tex_c(uint32_t *r,uint32_t size,const uint32_t *hdr)
{return ms_local_icon_tex_c(r,size,hdr);}
