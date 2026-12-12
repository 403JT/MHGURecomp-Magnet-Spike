/* Registry, authoritative equipment identity, and roster-safe sidecars.
 * No model ID or vtable pointer is an equipment identity. GPL-3.0-or-later. */
#include "ms.h"
/* L2-C1 BEGIN: schema-only catalog link; shipping modes unchanged. */
#ifdef WP_TF_CATALOG
#include "tf_catalog.h"
#endif
/* L2-C1 END */
#ifdef WP_TF_ENGINE
#include "tf_engine.h"
#endif
const struct wp_descriptor wp_kinds[WP_KIND_COUNT] = {
    {WP_NONE,0,0,"native"}, {WP_MS,5,136,"Magnet Spike"},
    {WP_TONFA,5,1,"Tonfa STUB"}
};

/* L1-A BEGIN: availability is independent of the declared final range.
 * WP_L1A_TEST_FINAL is used only by private offline fixture links; no builder
 * flag enables it. The production final namespace stays content-not-ready. */
#ifdef WP_L1A_TEST_FINAL
#define WP_FINAL_READY 1u
#else
#define WP_FINAL_READY 0u
#endif
const struct wp_namespace_descriptor wp_namespaces[WP_NS_COUNT] = {
    {WP_NS_NATIVE,WP_NONE,0,0,0,0},
    {WP_NS_MS,WP_MS,MS_TYPE,0,136,1},
    {WP_NS_TONFA_PROTOTYPE,WP_TONFA,MS_TYPE,136,1,1},
    {WP_NS_TONFA_FINAL,WP_TONFA,WP_TONFA_FINAL_TYPE,0,WP_TONFA_FINAL_FAMILIES,WP_FINAL_READY}
};
const struct wp_namespace_descriptor *wp_namespace(unsigned ns)
{return ns<WP_NS_COUNT ? wp_namespaces+ns:0;}
unsigned wp_custom_type(unsigned type)
{return type==MS_TYPE || type==WP_TONFA_FINAL_TYPE;}
unsigned wp_declared(struct wp_identity id)
{
    const struct wp_namespace_descriptor *d=wp_namespace(id.ns);
    return d && id.kind!=WP_NONE && id.kind==d->kind && id.local_id && id.local_id<=d->declared_count;
}
unsigned wp_equipment_type(struct wp_identity id)
{
    const struct wp_namespace_descriptor *d=wp_namespace(id.ns);
    return d && d->kind==id.kind ? d->stored_type:0;
}
unsigned wp_is_tonfa(struct wp_identity id)
{return id.kind==WP_TONFA && (id.ns==WP_NS_TONFA_PROTOTYPE || id.ns==WP_NS_TONFA_FINAL) && wp_declared(id);}

/* Preserve legacy unpopulated prototype tokens; only local 1 is populated. */
struct wp_identity wp_resolve(unsigned type,unsigned id)
{
    struct wp_identity r={WP_NONE,0,WP_NS_NATIVE};
    if (!id || id>0xffffu) return r;
    if (type==WP_TONFA_FINAL_TYPE) {
        if(id<=WP_TONFA_FINAL_FAMILIES){r.kind=WP_TONFA;r.local_id=id;r.ns=WP_NS_TONFA_FINAL;}
        return r;
    }
    if (type!=MS_TYPE) return r;
    if (id<=wp_kinds[WP_MS].populated) {
        r.kind=WP_MS;r.local_id=id;r.ns=WP_NS_MS;
    } else {
        r.kind=WP_TONFA;r.local_id=id-wp_namespaces[WP_NS_TONFA_PROTOTYPE].base_offset;
        r.ns=WP_NS_TONFA_PROTOTYPE;
    }
    return r;
}
unsigned wp_base_id(struct wp_identity id)
{
    const struct wp_namespace_descriptor *d=wp_namespace(id.ns);
    return id.local_id+(d && d->kind==id.kind ? d->base_offset:0);
}
unsigned wp_populated(struct wp_identity id)
{
    const struct wp_namespace_descriptor *d=wp_namespace(id.ns);
    /* L2-C1 BEGIN: schema/listability never imply an equippable family. */
#ifdef WP_TF_CATALOG
    if(id.ns==WP_NS_TONFA_FINAL)return wp_equippable(id);
#endif
    /* L2-C1 END */
    return wp_declared(id) && d->content_ready;
}
/* L1-A END */
/* L2-C1 BEGIN: final catalog states; other namespaces retain their contract. */
#ifdef WP_TF_CATALOG
unsigned wp_schema(struct wp_identity id)
{return wp_declared(id) && (id.ns!=WP_NS_TONFA_FINAL || (tf_catalog_readiness(id.local_id)&TF_CATALOG_SCHEMA));}
unsigned wp_listable(struct wp_identity id)
{return wp_declared(id) && (id.ns==WP_NS_TONFA_FINAL ? tf_catalog_listable(id.local_id):wp_populated(id));}
unsigned wp_equippable(struct wp_identity id)
{return wp_declared(id) && (id.ns==WP_NS_TONFA_FINAL ? tf_catalog_equippable(id.local_id):wp_namespace(id.ns)->content_ready);}
#endif
/* L2-C1 END */
struct wp_identity wp_info(const uint8_t *info)
{
    struct wp_identity none={WP_NONE,0,WP_NS_NATIVE};
    if (!info || info[0x4d4]!=MS_CLASS) return none;
    /* FIX2 (Bug 6): cPlayerInfo holds 7 equipment records (k=0..6, stride 0x2c). */
    for (unsigned k=0;k<7;k++) {
        unsigned type=FIELD(uint16_t,info,0x1c+0x2c*k)&31u;
        if (wp_custom_type(type)) {
            struct wp_identity id=wp_resolve(type,FIELD(uint16_t,info,0x1e + 0x2c*k));
            /* A declared final token must not claim/reset/install an unready
             * hunter. Query callers use wp_resolve for declaration metadata. */
            if(type==WP_TONFA_FINAL_TYPE && !wp_populated(id))return none;
#ifdef WP_TF_CATALOG
            /* L2-C1: native packed level occupies five bits, not four. */
            if(type==WP_TONFA_FINAL_TYPE && !tf_catalog_valid_level(id.local_id,(FIELD(uint16_t,info,0x1c+0x2c*k)>>5)&31u))return none;
#endif
            return id;
        }
    }
    return none;
}

#ifdef WP_MULTI
#define WP_SLOTS (MS_PLAYERS+1)
#define WP_VT_SLOTS 556
struct wp_tonfa_stub { uint32_t reserved; };
struct wp_record {
    uint8_t *p;
    struct wp_identity id;
    unsigned quest;
    union { struct ms_state ms;
#ifdef WP_TF_ENGINE
        struct tf_state tonfa;
#else
        struct wp_tonfa_stub tonfa;
#endif
    } sidecar;
};
static struct wp_record s_wp[WP_SLOTS];
static uint32_t *s_ms_vt;
static const uint32_t *s_gs_vt;
static uint32_t s_tonfa_vt[2+WP_VT_SLOTS];
static uint32_t s_ms_handlers[WP_VT_SLOTS];

static int same(struct wp_identity a,struct wp_identity b)
{ return a.kind==b.kind && a.local_id==b.local_id && a.ns==b.ns; }
static struct wp_record *find_owner(uint8_t *p)
{
    if (p) for (unsigned i=0;i<WP_SLOTS;i++) if (s_wp[i].p==p) return &s_wp[i];
    return 0;
}
static void clear(struct wp_record *r,int live)
{
#ifdef WP_TF_ENGINE
    if(r->p && r->id.kind==WP_TONFA)tf_native_release(&r->sidecar.tonfa,live);
#endif
    /* No departed hunter is dereferenced during reclamation. These helpers
     * compare ownership pointers, as in beta.4's pool. */
    if (r->p && r->id.kind==WP_MS) {
        /* Preserve beta.4's departed-owner reclamation behavior. Only a live
         * equipment-identity transition introduces ownership teardown. */
        if (live) ms_release_kind(r->p,&r->sidecar.ms,1);
        ms_world_hits_reset(r->p);ms_cancel_windows_reset(r->p);
    }
    for (unsigned i=0;i<sizeof r->sidecar;i++) ((uint8_t *)&r->sidecar)[i]=0;
}
static struct wp_record *claim(uint8_t *p,struct wp_identity id)
{
    struct wp_record *r=find_owner(p),*free_=0;
    if (!p) return 0;
    if (!r) {
        for (unsigned i=0;i<WP_SLOTS;i++) if (!s_wp[i].p) {free_=&s_wp[i];break;}
        if (!free_) {
            uint8_t *mgr=*(uint8_t **)MAIN(0x1885b58),*live[MS_PLAYERS];
            for (unsigned j=0;j<MS_PLAYERS;j++) live[j]=mgr?FIELD(uint8_t *,mgr,0x1c+4*j):0;
            for (unsigned i=0;i<WP_SLOTS;i++) {
                unsigned registered=0;
                for (unsigned j=0;j<MS_PLAYERS;j++) registered|=s_wp[i].p==live[j];
                if (!registered) {free_=&s_wp[i];break;}
            }
        }
        r=free_;clear(r,0);r->p=p;r->id=id;r->quest=0;
        if (id.kind==WP_MS) {r->sidecar.ms.p=p;ms_reset(&r->sidecar.ms);}
#ifdef WP_TF_ENGINE
        if(id.kind==WP_TONFA)tf_reset(&r->sidecar.tonfa,p);
#endif
    } else if (!same(r->id,id)) {
        clear(r,1);r->id=id;
        if (id.kind==WP_MS) {r->sidecar.ms.p=p;ms_reset(&r->sidecar.ms);}
#ifdef WP_TF_ENGINE
        if(id.kind==WP_TONFA)tf_reset(&r->sidecar.tonfa,p);
#endif
    }
    return r;
}
static void install(uint8_t *p,struct wp_identity id)
{
    if (!s_ms_vt) return;
    *(const uint32_t **)p=id.kind==WP_MS ? s_ms_vt :
        id.kind==WP_TONFA ? s_tonfa_vt+2 : s_gs_vt;
}
struct wp_identity wp_hunter_identity(uint8_t *p)
{
    struct wp_identity none={WP_NONE,0,WP_NS_NATIVE};
    if (!p) return none;
    struct wp_record *r=find_owner(p);
    /* Existing owner is required: generic/village objects must never receive
     * a quest vtable, nor be promoted by a late callback. */
    struct wp_identity id=wp_info(FIELD(uint8_t *,p,0x13c4));
    if (r && !same(r->id,id)) {claim(p,id);if(r->quest)install(p,id);}
    return id;
}
unsigned wp_hunter_kind(uint8_t *p) {return wp_hunter_identity(p).kind;}
unsigned wp_info_kind(const uint8_t *info) {return wp_info(info).kind;}
struct ms_state *wp_ms_find(uint8_t *p)
{
    struct wp_record *r=find_owner(p);
    if (!r) return 0;
    /* Ownership queries also inspect departed hunters (world-hit reclamation,
     * stale collision rejection). Re-resolve only roster-verified live objects;
     * otherwise the factory-cached kind is authoritative until safe reclamation. */
    uint8_t *mgr=*(uint8_t **)MAIN(0x1885b58);
    for (unsigned i=0;mgr && i<MS_PLAYERS;i++)
        if (FIELD(uint8_t *,mgr,0x1c+4*i)==p) {wp_hunter_kind(p);break;}
    if (r->id.kind!=WP_MS) return 0;
    return &r->sidecar.ms;
}
unsigned wp_motion_is_ms(uint8_t *unit)
{
    if (!find_owner(unit)) return 0;
    const uint32_t *vt=*(const uint32_t **)unit;
    /* Layout guard only: a freed address may have been reused for a small
     * generic unit. Vtable identity never decides its weapon kind. */
    if (vt!=s_ms_vt && vt!=s_tonfa_vt+2) return 0;
    return wp_hunter_kind(unit)==WP_MS;
}
struct ms_state *wp_ms_of(uint8_t *p)
{
    struct wp_identity id=wp_hunter_identity(p);
    if (id.kind!=WP_MS) return 0;
    return &claim(p,id)->sidecar.ms;
}
#ifdef WP_TF_ENGINE
struct tf_state *wp_tf_find(uint8_t *p)
{
    struct wp_record *r=find_owner(p);
    if(!r||r->id.kind!=WP_TONFA||!r->quest)return 0;
    return &r->sidecar.tonfa;
}
struct tf_state *wp_tf_of(uint8_t *p)
{
    struct wp_record *r=find_owner(p);
    if(!r||!r->quest)return 0;
    wp_hunter_kind(p);
    return r->id.kind==WP_TONFA?&r->sidecar.tonfa:0;
}
#endif
int wp_factory(uint8_t *info,uint8_t *obj,unsigned factory_kind)
{
    if (!info || !obj || factory_kind || info[0x4d4]!=MS_CLASS) return 0;
    struct wp_identity id=wp_info(info);
    if (!wp_populated(id)) return 0; /* unsupported prototype IDs retain native ctor */
    struct wp_record *r=claim(obj,id);
    r->quest=1;
#ifdef WP_TF_ENGINE
    /* W7a: a fresh quest factory may reuse the SAME hunter pointer/identity.
     * claim() alone only resets changed identities. No native stale dereference. */
    if(id.kind==WP_TONFA)tf_reset(&r->sidecar.tonfa,obj);
#endif
    install(obj,id);
    if (id.kind==WP_MS) {
        ms_reset(&r->sidecar.ms); /* beta.4 factory's explicit reset and diagnostic */
        logf("msport: class 5 object %x (Great Sword layout), vtable %x",(uint32_t)obj,(uint32_t)s_ms_vt);
    }
#if (defined(WP_TF_SMOKE_TEST) || defined(WP_TF_COMBAT_TEST)) && !defined(WP_TF_RELEASE)
    else if (id.kind==WP_TONFA) {
        logf("tonfa-smoke: factory object %x, vtable %x",(uint32_t)obj,(uint32_t)(s_tonfa_vt+2));
    }
#endif
    return 0;
}

/* Reconcile before every overridden slot. Tonfa STUB delegates to the native
 * GS-layout vtable; no MS input/action/effect callback is installed on it. */
static uint32_t target(uint8_t *p,unsigned slot)
{
    unsigned kind=wp_hunter_kind(p);
#ifdef WP_TF_ENGINE
    if(kind==WP_TONFA){uint32_t handler=tf_native_slot(slot);if(handler)return handler;}
#endif
    if (kind!=WP_MS && slot==45) ms_shared_fx_drain();
    return kind==WP_MS ? s_ms_handlers[slot] : s_gs_vt[slot];
}
#define SLOT0(s) static uint32_t slot##s(uint8_t *p) {return ((uint32_t (*)(uint8_t *))target(p,s))(p);}
#define SLOT1(s) static uint32_t slot##s(uint8_t *p,uint32_t a) {return ((uint32_t (*)(uint8_t *,uint32_t))target(p,s))(p,a);}
#define SLOT2(s) static uint32_t slot##s(uint8_t *p,uint32_t a,uint32_t b) {return ((uint32_t (*)(uint8_t *,uint32_t,uint32_t))target(p,s))(p,a,b);}
#define SLOT3(s) static uint32_t slot##s(uint8_t *p,uint32_t a,uint32_t b,uint32_t c) {return ((uint32_t (*)(uint8_t *,uint32_t,uint32_t,uint32_t))target(p,s))(p,a,b,c);}
SLOT0(139) SLOT0(201) SLOT1(187) SLOT0(215) SLOT1(386)
SLOT0(290) SLOT0(291) SLOT0(548) SLOT1(392) SLOT0(398) SLOT0(404)
SLOT3(405) SLOT1(406) SLOT1(407) SLOT1(408) SLOT0(412) SLOT1(413)
SLOT0(414) SLOT2(415) SLOT0(416) SLOT0(453) SLOT0(454)
SLOT3(37) SLOT3(356)
#ifdef WP_TF_COMBAT_TEST
SLOT0(357)
#endif
SLOT0(44) SLOT0(45) SLOT2(260) SLOT0(342)
void wp_init(uint32_t *ms,const uint32_t *gs)
{
#ifdef WP_TF_ENGINE
    tf_native_init();
#endif
    s_ms_vt=ms;s_gs_vt=gs;
    for (unsigned i=0;i<2+WP_VT_SLOTS;i++) s_tonfa_vt[i]=gs[(int)i-2];
#ifdef WP_TF_ENGINE
    /* W6: safe base-class implementations for GS-owned slots that otherwise
     * run native GS combat bookkeeping. These are native common functions,
     * never copied MS interpreter callbacks. Same proven host ABI as beta.4. */
    static const uint32_t common[][2]={
        {2,0x29a314},{4,0x29a310},{16,0x29cdc8},{102,0x2a28ec},{103,0x2a29a4},
        {128,0x268948},{166,0x2a1d90},{190,0x2ab670},{191,0x283208},{351,0x2f3314},
        {362,0x2f57e4},{421,0x2698d4},{445,0x2ab5b8},{447,0x2ab5f0},{478,0x2ded80},
        {497,0x2b7ed0},{498,0x2b7ed4},{511,0x2699d0},{554,0x269b04}};
    for(unsigned i=0;i<sizeof common/sizeof *common;i++)s_tonfa_vt[2+common[i][0]]=MAIN(common[i][1]);
#endif
    for (unsigned i=0;i<WP_VT_SLOTS;i++) s_ms_handlers[i]=ms[i];
#define WRAP(s) ms[s]=s_tonfa_vt[2+s]=(uint32_t)slot##s
    WRAP(139);WRAP(201);WRAP(187);WRAP(215);WRAP(386);WRAP(290);WRAP(291);WRAP(548);
    WRAP(392);WRAP(398);WRAP(404);WRAP(405);WRAP(406);WRAP(407);WRAP(408);WRAP(412);
    WRAP(413);WRAP(414);WRAP(415);WRAP(416);WRAP(453);WRAP(454);WRAP(37);WRAP(356);
    #ifdef WP_TF_COMBAT_TEST
    WRAP(357);
    #endif
    WRAP(44);WRAP(45);WRAP(260);WRAP(342);
#undef WRAP
}
#endif
