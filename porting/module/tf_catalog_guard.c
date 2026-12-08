/* G1: local identity, receive validation and destructive-operation guards.
 * D77: no listed/NEW hooks, no save extension, no discovery cache.
 * The catalog backend commits only after native unlock/quote/ledger admission.
 * Content readiness remains owned by the catalog exposure package.
 * GPL-3.0-or-later. */
#include "ms.h"
#include "tf_catalog_guard.h"
#ifdef WP_TF_CATALOG
#include "tf_catalog.h"
#endif

unsigned tf_g1_entry_ready(const void *entry)
{
    if(!entry)return 0;
    unsigned packed=FIELD(uint16_t,entry,4),id=FIELD(uint16_t,entry,6);
    if((packed&31u)!=WP_TONFA_FINAL_TYPE)return 0;
#ifdef WP_TF_CATALOG
    struct wp_identity identity=wp_resolve(WP_TONFA_FINAL_TYPE,id);
    if(!wp_is_tonfa(identity) || !wp_equippable(identity) ||
       !tf_catalog_valid_level(id,(packed>>5)&31u))return 0;
    /* Native price/skill readers dereference decoration item metadata. A
     * malformed final row must be rejected before sale, rebuild or upgrade. */
    for(unsigned i=0;i<3;i++){
        unsigned gem=FIELD(uint16_t,entry,10+2*i);
        if(!gem)continue;
        void *mgr=*(void **)MAIN(0x18583a8);
        typedef const void *(*item_t)(void *,unsigned);
        if(gem>0xbaeu || !mgr || !FN(item_t,0x194228)(mgr,gem))return 0;
    }
    return 1;
#else
    (void)id;return 0;
#endif
}

int wp_L2_G1_QUEST_COUNTER_c(uint32_t *r)
{
    /* Full frame: r0 is the actual df814 result at5271c4. Never reuse a
     * process-global last lookup, appearance/model number or class5 alone. */
    const void *entry=(const void *)r[0];
    if(!entry)return 0;
    unsigned type=FIELD(uint16_t,entry,4)&31u;
    struct wp_identity identity=wp_resolve(type,FIELD(uint16_t,entry,6));
    if(type!=WP_TONFA_FINAL_TYPE && !wp_is_tonfa(identity))return 0;
    r[5]=0;return 1; /* only527310, retaining generic quest accounting */
}

int wp_L2_G1_UPGRADE_MILESTONE_c(uint32_t *r)
{
    /* Accepted gen33 midpoint. r6 still points at the actual source entry;
     * skip only native weapon milestone bits, preserving replacement/debit.
     * Invalid final IDs also must never index native-owned bookkeeping. */
    const void *entry=(const void *)r[6];
    if(!entry)return 0;
    unsigned type=FIELD(uint16_t,entry,4)&31u;
    return type==WP_TONFA_FINAL_TYPE ||
           wp_is_tonfa(wp_resolve(type,FIELD(uint16_t,entry,6)));
}

static int receive(uint32_t *r,unsigned prowler)
{
    const uint8_t *packet=(const uint8_t *)r[1];
    if(!packet)return 0; /* native non-final behavior */
    const uint8_t *info=packet+8;unsigned found=0;
    for(unsigned slot=0;slot<8;slot++){
        const uint8_t *entry=info+0x18+44u*slot;
        if((FIELD(uint16_t,entry,4)&31u)!=WP_TONFA_FINAL_TYPE)continue;
        found=1;
        /* Both handlers carry complete info; Prowler can retain a dormant
         * hunter weapon. Its active class15 is normalized by native code. */
        if(slot || !tf_g1_entry_ready(entry) || (!prowler && info[0x4d4]!=MS_CLASS)){
            r[0]=0;return 1;
        }
    }
    if(found && r[2]>3u){r[0]=0;return 1;}
    return 0;
}
int wp_L2_G1_RECEIVE_HUNTER_c(uint32_t *r){return receive(r,0);}
int wp_L2_G1_RECEIVE_PROWLER_c(uint32_t *r){return receive(r,1);}

int wp_L2_G1_SELL_TRANSACTION_c(uint32_t *r)
{
    /* Resolve through the real capacity helper before dereferencing the row.
     * Inventory1 is otomo: a corrupt final-type row cannot become a Palico sale. */
    if(r[1]>1u)return 0;
    typedef void *(*entry_t)(void *,unsigned,unsigned);
    void *entry=FN(entry_t,0x143894)((void *)r[0],r[1],r[2]);
    if(!entry || (FIELD(uint16_t,entry,4)&31u)!=WP_TONFA_FINAL_TYPE)return 0;
    if(r[1] || !tf_g1_entry_ready(entry)){r[0]=0;return 1;}
    return 0; /* valid final row retains native price/clear/reference cleanup */
}

unsigned tf_g1_recipe_preflight(const void *row,unsigned kind,const struct tf_g1_quote *q)
{
    /* Memory objects only: native constructors/parsers supply their real vptr
     * and SoA layout. A file blob padded to44/36 bytes must fail this check. */
    if(!row || !q || (kind!=2u && kind!=3u))return TF_G1_BAD_ABI;
    unsigned create=kind==2u;
    if(FIELD(uint32_t,row,0)!=MAIN(create?0x1768234:0x17682e4))return TF_G1_BAD_ABI;
    unsigned id=FIELD(uint16_t,row,create?6:4),lv=FIELD(uint16_t,row,create?4:6);
    if(!id || id>WP_TONFA_FINAL_FAMILIES || id!=q->family)return TF_G1_BAD_ID;
    if(!lv || lv-1u!=q->level)return TF_G1_BAD_LEVEL;
#ifdef WP_TF_CATALOG
    if(!tf_catalog_valid_level(id,q->level))return TF_G1_BAD_LEVEL;
    if(!wp_equippable(wp_resolve(WP_TONFA_FINAL_TYPE,id)))return TF_G1_UNREADY;
#else
    return TF_G1_UNREADY;
#endif
    if(!q->unlocks_passed)return TF_G1_LOCKED;
    if(q->money<q->price)return TF_G1_NO_MONEY;
    for(unsigned i=0;i<4;i++){
        unsigned id=FIELD(uint16_t,row,(create?10u:8u)+2u*i);
        unsigned quantity=FIELD(uint8_t,row,(create?18u:16u)+i);
        if(quantity && !id)return TF_G1_BAD_ABI;
        unsigned total=0;
        for(unsigned j=0;j<4;j++)
            if(id && FIELD(uint16_t,row,(create?10u:8u)+2u*j)==id)
                total+=FIELD(uint8_t,row,(create?18u:16u)+j);
        if(total>q->item_owned[i])return TF_G1_NO_ITEMS;
    }
    return TF_G1_OK;
}

#ifdef WP_TF_CATALOG_TEST
static unsigned g1_fixture_commit;
void tf_g1_test_commit(unsigned enabled){g1_fixture_commit=enabled==1;}
#endif
unsigned tf_g1_transaction_commit_ready(void)
{
    /* Backend capability is separate from family readiness and eligibility. */
#ifdef WP_TF_CATALOG_TEST
    return g1_fixture_commit;
#elif defined(WP_TF_CATALOG)
    return 1;
#else
    return 0;
#endif
}

unsigned tf_g1_build_quote(unsigned kind,unsigned family,unsigned level,void *out48)
{
#ifdef WP_TF_CATALOG
    /* Native cache ABI6f53e4/6ffd40. Only immutable recipe/base readers supply
     * family, cost, materials, category and scraps; never trust cached prices.
     * Unlocks/source/branch binding and ledger admission are separate checks. */
    if(!out48 || (kind!=WP_ROW_CREATE && kind!=WP_ROW_PROCESS) ||
       !tf_catalog_valid_level(family,level))return 0;
    const struct wp_equipment_provider *p=tf_catalog_provider(WP_NS_TONFA_FINAL);
    const uint8_t *row=0,*base=0,*dummy=0;
    unsigned index;
    for(index=0;index<p->count[kind];index++){
        const uint8_t *candidate=p->get[kind](0,index);
        unsigned f=FIELD(uint16_t,candidate,kind==WP_ROW_CREATE?6:4);
        unsigned lv=FIELD(uint16_t,candidate,kind==WP_ROW_CREATE?4:6);
        if(f==family && lv==level+1){row=candidate;break;}
    }
    if(!row || !tf_catalog_rows(family,level,&base,&dummy))return 0;
    uint8_t *out=(uint8_t *)out48;
    for(unsigned i=0;i<48;i++)out[i]=0;
    FIELD(uint16_t,out,2)=(uint16_t)family;
    if(kind==WP_ROW_CREATE)FIELD(uint16_t,out,4)=(uint16_t)index;
    out[9]=(uint8_t)level;
    typedef unsigned (*read_t)(const void *,unsigned);
    const read_t *vt=*(const read_t **)row;
    for(unsigned slot=0;slot<4;slot++){
        FIELD(uint16_t,out,20+4*slot)=(uint16_t)vt[0x20/4](row,slot);
        out[22+4*slot]=(uint8_t)vt[0x24/4](row,slot);
    }
    unsigned off=kind==WP_ROW_CREATE?4:0;
    unsigned category=vt[(0x28+off)/4](row,0);
    FIELD(uint16_t,out,6)=(uint16_t)category;
    out[10]=(uint8_t)vt[(0x2c+off)/4](row,0);
    if(category){
        typedef const uint8_t *(*category_t)(void *,unsigned);
        void *manager=*(void **)MAIN(0x18583a8);
        const uint8_t *meta=manager?FN(category_t,0x194fbc)(manager,category):0;
        if(!meta)return 0;
        out[8]=meta[10];
    }
    for(unsigned slot=0;slot<3;slot++){
        FIELD(uint16_t,out,36+4*slot)=(uint16_t)vt[(0x30+off)/4](row,slot);
        FIELD(uint16_t,out,38+4*slot)=(uint16_t)vt[(0x34+off)/4](row,slot);
    }
    if(kind==WP_ROW_CREATE){
        read_t price=(*(const read_t **)base)[0x20/4];
        unsigned v=price(base,0);
        if(!level)FIELD(uint32_t,out,16)=v+(v>>1);
        else{
            typedef unsigned (*price_t)(const void *,unsigned,unsigned,unsigned);
            price_t price_level=(*(const price_t **)base)[0x158/4];
            FIELD(uint32_t,out,16)=2u*price_level(base,level,0,0);
        }
    }else{
        typedef unsigned (*price_t)(const void *,unsigned,unsigned,unsigned);
        price_t price=(*(const price_t **)base)[0x158/4];
        FIELD(uint32_t,out,16)=price(base,level,0,0);
    }
    return 1;
#else
    (void)kind;(void)family;(void)level;(void)out48;return 0;
#endif
}
int wp_L2_G1_FORGE_TRANSACTION_c(uint32_t *r)
{
    const void *ctx=(const void *)r[0];
    if(!ctx || FIELD(uint16_t,ctx,0x5c)!=WP_TONFA_FINAL_TYPE)return 0;
    return tf_g1_transact(r,2);
}
int wp_L2_G1_UPGRADE_TRANSACTION_c(uint32_t *r)
{
    const void *ctx=(const void *)r[0];
    if(!ctx)return 0;
    unsigned final=FIELD(uint16_t,ctx,0x5c)==WP_TONFA_FINAL_TYPE;
    if(!final){
        /* Source identity must also be checked: a stale/mismatched target
         * type cannot bypass the guard on an existing Tonfa. Exact native
         *703038..68 byte/product arithmetic, then bounded143894 lookup. */
        void *owner=*(void **)MAIN(0x1856fe8);
        if(owner){
            unsigned a=FIELD(uint8_t,ctx,0x20bc),b=FIELD(uint8_t,ctx,0x20bd);
            unsigned c=FIELD(uint8_t,ctx,0x20be),d=FIELD(uint8_t,ctx,0x20bf);
            unsigned index=(((a+b*c)&255u)+FIELD(uint16_t,ctx,0x20c0)*c*d)&65535u;
            typedef void *(*entry_t)(void *,unsigned,unsigned);
            const void *entry=FN(entry_t,0x143894)(owner,0,index);
            final=entry && (FIELD(uint16_t,entry,4)&31u)==WP_TONFA_FINAL_TYPE;
        }
    }
    if(!final)return 0;
    if(FIELD(uint16_t,ctx,0x5c)!=WP_TONFA_FINAL_TYPE){r[0]=0;return 1;}
    return tf_g1_transact(r,3);
}
int wp_L2_G1_FORGE_EQUIP_GATE_c(uint32_t *r)
{
    const void *ctx=(const void *)r[4];
    if(!ctx || FIELD(uint16_t,ctx,0x5c)!=WP_TONFA_FINAL_TYPE)return 0;
    if(!tf_g1_consume_success_token(ctx))return 2;
    r[0]=WP_TONFA_FINAL_TYPE; /* replay the skipped ldrh before6fbf70 bounds */
    return 1;
}
