/* W2: immutable resource registry; native reference/lifetime paths retained.
 * GU 1.4 image 24c208c3..., detailed caller evidence in w2/native*.md. */
#include "ms.h"
#include "tf_resources.h"
/* L2-F1M BEGIN */
#include "tf_catalog_models.h"
/* L2-F1M END */
#ifdef WP_TF_RESOURCES
#include "wp_resource_registry.inc"
#include "tf_resource_scopes.inc"
#define TF_TOKEN 0x54460001u
#ifdef WP_TF_SMOKE_TEST
struct tf_smoke_res_stats {
    uint32_t file_id_hits, model_hits, motion_hits, pwl_hits, arc_hits, seq_hits;
    uint32_t logged_mask;
};
struct tf_smoke_res_stats g_tf_smoke_res;
static void smoke_res_log(unsigned bit,const char *tag,unsigned a,unsigned b)
{
    if(!(g_tf_smoke_res.logged_mask&(1u<<bit))){
        g_tf_smoke_res.logged_mask|=1u<<bit;
        logf("tonfa-smoke: res %s a=%x b=%x",tag,a,b);
    }
}
#endif
struct resource {uint32_t id,hash,type,ready;};
#define ROW(key,id,hash,type,ready) {id,hash,type,ready},
static const struct resource resources[]={WP_RESOURCE_ROWS(ROW)};
#undef ROW
static int tonfa(uint8_t *p)
{
    if(!p)return 0;
    struct wp_identity id=wp_hunter_identity(p);
    return id.kind==WP_TONFA && wp_populated(id);
}
static unsigned rel(uint32_t lr) {return lr>=MAIN_BASE ? lr-MAIN_BASE : ~0u;}
static const struct resource *resource(unsigned id)
{for(unsigned i=0;i<sizeof resources/sizeof resources[0];i++)if(resources[i].id==id)return resources+i;return 0;}
static int reserved(unsigned id)
{return (id>=WP_RANGE_TF_SOUND_FIRST && id<=WP_RANGE_TF_MISC_LAST);}
static unsigned available(unsigned id)
{const struct resource *r=resource(id);return r && r->ready ? id:0;}
int tf_file_id_c(uint32_t *r,uint32_t r10,const uint32_t *sp)
{
    unsigned id=r[R1],lr=rel(r[LR]);
    /* Select context BEFORE touching any possible owner pointer. Unknown LRs
     * must be safe even when non-owner registers are unmapped garbage. */
    for(unsigned i=0;i<sizeof tf_scopes/sizeof tf_scopes[0];i++){
        const struct tf_scope *s=tf_scopes+i;
        if(lr!=s->lr || id<s->native_first || id>s->native_last)continue;
        uint8_t *p=(uint8_t *)(s->owner==10 ? r10:s->owner==13 ? (sp && sp[2]>=0x1360 ? sp[2]-0x1360:0):s->owner==9 ? (sp ? sp[9]:0):r[R4]);
        if(!tonfa(p))return 0;
        id=s->synthetic+(id-s->native_first);
#ifdef WP_TF_SMOKE_TEST
        if(id==WP_RES_TF_SOUND_SEQUENCE){g_tf_smoke_res.seq_hits++;smoke_res_log(5,"sound_seq",lr,id);}
#endif
        break;
    }
    const struct resource *v=resource(id);
    if(!v){if(!reserved(id))return 0;r[R0]=0;return 1;}
    if(!v->ready){r[R0]=0;return 1;}
    void *mgr=*(void **)MAIN(0x2126a64);
    if(!mgr){r[R0]=0;return 1;}
    typedef void *(*find_t)(void *,uint32_t,uint32_t,uint32_t);
    find_t find=(*(find_t **)mgr)[0x38/4];
    r[R0]=find ? (uint32_t)find(mgr,(uint32_t)find,v->hash,v->type):0;
#ifdef WP_TF_SMOKE_TEST
    if(reserved(id)){g_tf_smoke_res.file_id_hits++;smoke_res_log(0,"file_id",id,r[R0]);}
#endif
    return 1;
}
/* L2-F1M BEGIN: no fallback request or owner transition for unsafe finals. */
int tf_model_reject_unready_c(uint32_t *r)
{
    unsigned family;
    if(r[R1]==MS_CLASS && tf_catalog_model_owner((void *)r[R0],&family)<0){r[R0]=0;return 1;}
    return 0;
}
/* L2-F1M END */
int tf_model_file_c(uint32_t *r)
{
    if(r[R1]!=MS_CLASS || !tonfa((uint8_t *)r[R0]))return 0;
    /* W14a/C: part 0 (part_type 16, GU joint 8) = RIGHT; part 1 (part_type 17, GU joint 12) = LEFT. */
    r[R0]=r[R2]<2 && r[R3]==1 ? available(r[R2] ? WP_RES_TF_MODEL_001_LEFT:WP_RES_TF_MODEL_001_RIGHT):0;
#ifdef WP_TF_SMOKE_TEST
    g_tf_smoke_res.model_hits++;smoke_res_log(1,"model",r[R2],r[R0]);
#endif
    return 1;
}
static int motion_file(uint32_t *r,unsigned first)
{
    if(r[R1]!=MS_CLASS || !tonfa((uint8_t *)r[R0]))return 0;
    /* W14a/C + W3r/C: part 0 = RIGHT (first+1), part 1 = LEFT (first+0).
     * With W3r replacing native 0x308b3c for Tonfa, Bank 1 (LR 0x2894b4)
     * routes to TF_WEAPON_AUX_{RIGHT,LEFT} (w11t0), while Bank 0 (LR 0x28942c)
     * keeps primary TF_WEAPON_{RIGHT,LEFT} (w11w). */
    r[R0]=r[R3]<2 && r[R2]==0 ? available(first+(r[R3]^1)):0;
#ifdef WP_TF_SMOKE_TEST
    g_tf_smoke_res.motion_hits++;smoke_res_log(2,"motion",r[R3],r[R0]);
#endif
    return 1;
}
int wp_tf_weapon_motion_c(uint32_t *r)
{
    unsigned first=rel(r[LR])==0x2894b4u ? WP_RES_TF_WEAPON_AUX_LEFT:WP_RES_TF_WEAPON_LEFT;
    return motion_file(r,first);
}
int wp_tf_art_motion_c(uint32_t *r) {return motion_file(r,WP_RES_TF_WEAPON_ART_LEFT);}
int wp_tf_pwl_file_c(uint32_t *r)
{
    if(r[R1]!=MS_CLASS || !tonfa((uint8_t *)r[R0]))return 0;
    r[R0]=r[R2]<16 ? available(WP_RES_TF_PWL_FIRST+r[R2]):0;
#ifdef WP_TF_SMOKE_TEST
    g_tf_smoke_res.pwl_hits++;smoke_res_log(3,"pwl",r[R2],r[R0]);
#endif
    return 1;
}
int wp_tf_part_type_c(uint32_t *r,uint32_t r6)
{
    unsigned lr=rel(r[LR]);uint8_t *p;
    if(lr==0x288498 || lr==0x28850c)p=(uint8_t *)r[R4];
    else if(lr==0x307f50)p=(uint8_t *)r6;
    else return 0;
    if(r[R1]!=MS_CLASS || r[R2]>1 || !tonfa(p))return 0;
    r[R0]=16+r[R2];return 1; /* native DB part types, global table unchanged */
}
int tf_pwl_metadata_c(uint32_t *r,unsigned field)
{
    unsigned lr=rel(r[LR]);uint8_t *p=0;
    if((field==0 && lr==0x2893d8) || (field==1 && lr==0x28930c) || (field==2 && lr==0x28932c))p=(uint8_t *)r[R5];
    else if(field==0 && lr==0x2876e0)p=(uint8_t *)r[R4];
    if(r[R1]!=MS_CLASS || !p || !tonfa(p))return 0;
    if(field==0){r[R0]=0;return 1;} /* g00; no invented mechanism index */
    /* W14a/C: mem.bin 0x13c650 + resident.arc prove sEquip+0x184 slot 11 is DB (pl_w11),
     * whereas slot 3 is Lance (pl_w03). Model 1 has (disp=0, carry=0) in pl_w11. */
    r[R1]=11;r[R2]=1;return 2; /* decision 17: native DB model-1 carry metadata */
}
static const char *path(unsigned kind,unsigned n)
{
    static const char *styles[]={"player\\quest\\tf01_m0","player\\quest\\tf01_m1","player\\quest\\tf01_m2","player\\quest\\tf01_m3","player\\quest\\tf01_m4","player\\quest\\tf01_m5"};
    switch(kind){
    case 25:case 29:return n==0 ? "player\\quest\\tf01":0;
    case 26:return n==0 ? "player\\quest\\tf01_m":0;
    case 27:return n<6 ? styles[n]:0;
    case 34:return n==1 ? "weapon\\tf01\\001":0;
    case 35:return n==0 ? "weapon\\tf01\\g00":0;
    case 38:return n==1 ? "weapon\\tf01\\snd\\001":0;
    case 40:return n==0 ? "weapon\\tf01\\snd\\mat_b": n==1 ? "weapon\\tf01\\snd\\mat_i":0;
    default:return 0;
    }
}
int wp_tf_request_c(uint32_t *r,const uint32_t *sp)
{
    if(r[R3]!=MS_CLASS)return 0;
    /* Exact supported resource kinds; other requests keep native semantics. */
    unsigned k=r[R2];
    if(k!=25 && k!=26 && k!=27 && k!=29 && k!=34 && k!=35 && k!=38 && k!=40)return 0;
    /* L2-F1M BEGIN: token captures this request's family, never a global cursor. */
    unsigned family=0;int final=tf_catalog_model_owner((void *)r[R0],&family);
    if(final<0){r[R0]=0;return 1;}
    if(final){
        if(!sp || (k==34 && *sp!=tf_catalog_model_appearance(family))){r[R0]=0;return 1;}
        r[R3]=0x54460100u|family;
    } else {
        if(!tonfa((uint8_t *)r[R0]))return 0;
        r[R3]=TF_TOKEN;
    }
    /* L2-F1M END */
    return 0; /* native cancellation, request creation, handle store, unwind */
}
int wp_tf_arc_path_c(uint32_t *r,const uint32_t *sp)
{
    /* L2-F1M: private final request namespace; malformed tokens fail closed. */
    unsigned final=(r[R3]&0xffff0000u)==0x54460000u && r[R3]!=TF_TOKEN;
    if(r[R3]!=TF_TOKEN && !final)return 0;
    if(rel(r[LR])!=0x152a54 || !sp || !r[R1]){r[R0]=0;return 1;}
    /* L2-F1M BEGIN: explicit family/ordinal check; shared banks stay shared. */
    unsigned family=r[R3]&255u;
    if(final && (r[R3]!=(0x54460100u|family) || !tf_catalog_model_enabled(family))){r[R0]=0;return 1;}
    const char *p=final && r[R2]==34 ? tf_catalog_model_path(family,*sp):path(r[R2],*sp);
    /* L2-F1M END */
    if(!p){r[R0]=0;return 1;}
    /* Native string** formatter replaces/releases its previous string. It
     * returns the string** (not a boolean); validate its allocated output. */
    uint8_t **out=(uint8_t **)r[R1];
    FN(void (*)(void *,const char *,...),0x7c8ce0)(out,"arc\\%s",p);
    r[R0]=*out ? 1:0;
#ifdef WP_TF_SMOKE_TEST
    if(r[R0]){g_tf_smoke_res.arc_hits++;smoke_res_log(4,"arc",r[R2],*sp);}
#endif
    return 1;
}
int tf_attach_pose(uint8_t *p,uint8_t *w,unsigned part,const struct tf_attach_pose *pose)
{
    if(!pose || part>1 || !tonfa(p) || !w || FIELD(uint8_t *,p,0x23a0+4*part)!=w)return 0;
    FIELD(uint32_t,w,0x13c8)=FIELD(uint32_t,w,0x13cc);
    FIELD(uint32_t,w,0x13d4)=pose->state;FIELD(uint32_t,w,0x13cc)=pose->joint;
    FIELD(float,w,0x60)=FIELD(float,w,0x64)=FIELD(float,w,0x68)=pose->scale;
    FIELD(float,w,0x6c)=0;
    ((void (*)(void *,void *,int))MS_VT(w,0x48))(w,p,pose->joint);
    FIELD(const void *,w,0x1408)=0; /* explicit pose must not leave stale native record */
    for(unsigned i=0;i<3;i++)FIELD(float,w,0x40+4*i)=pose->pos[i];
    FIELD(float,w,0x4c)=0;
    FN(void (*)(void *,const float *),0x8a7dc4)(w,pose->rot);return 1;
}
#endif
