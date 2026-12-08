/* G1 transaction admission/journal. Native UI and schema exposure stay separate.
 * GPL-3.0-or-later. */
#include "ms.h"
#include "tf_catalog_guard.h"
#ifdef WP_TF_CATALOG
#include "tf_catalog.h"

#define STOCK_BYTES 0x2420u
#define POUCH_BYTES 0x100u
#define SET_BYTES (40u*0x88u)
#define SEEN_BYTES (94u*4u)
static struct {
    unsigned busy,token,slot,stock_slots,price,family,level;
    void *ctx,*owner,*save,*stock,*pouch,*seen,*entry;
    uint8_t row[44],sets[SET_BYTES],old_stock[STOCK_BYTES],new_stock[STOCK_BYTES];
    uint8_t old_pouch[POUCH_BYTES],new_pouch[POUCH_BYTES],old_seen[SEEN_BYTES];
    uint8_t canonical[48],token_row[44];
    uint8_t quote_view[0x4000];
    unsigned money,old_result,old_points,old_state,old_color;
} tx;
extern unsigned tf_g1_upgrade_native(void *);
extern unsigned tf_g1_forge_ui(void *);
static void copy(void *d,const void *s,unsigned n)
{uint8_t *a=d;const uint8_t *b=s;for(unsigned i=0;i<n;i++)a[i]=b[i];}
static int equal(const void *a,const void *b,unsigned n)
{const uint8_t *x=a,*y=b;for(unsigned i=0;i<n;i++)if(x[i]!=y[i])return 0;return 1;}
static void *global(unsigned off){return *(void **)MAIN(off);}
static unsigned take(void *a,unsigned slots,unsigned id,unsigned qty)
{
    for(unsigned i=0;i<slots && qty;i++)if(FIELD(uint16_t,a,0x1a+4*i)==id){
        unsigned old=FIELD(uint16_t,a,0x1c+4*i),n=old<qty?old:qty;
        FIELD(uint16_t,a,0x1c+4*i)=(uint16_t)(old-n);qty-=n;
        if(old==n)FIELD(uint16_t,a,0x1a+4*i)=0;
    }
    return qty;
}
static unsigned room(unsigned id)
{
    unsigned sum=0;
    for(unsigned i=0;i<tx.stock_slots;i++){
        unsigned ident=FIELD(uint16_t,tx.new_stock,0x1a+4*i);
        if(!ident)return 99;
        if(ident==id){unsigned q=FIELD(uint16_t,tx.new_stock,0x1c+4*i);if(q>99)return 0;sum+=99-q;}
    }
    return sum>99?99:sum;
}
static int give(unsigned id,unsigned qty)
{
    if(!id || !qty)return 1;
    if(room(id)<qty)return 0;
    for(unsigned i=0;i<tx.stock_slots && qty;i++)if(FIELD(uint16_t,tx.new_stock,0x1a+4*i)==id){
        unsigned old=FIELD(uint16_t,tx.new_stock,0x1c+4*i);
        if(old>99)return 0;
        unsigned n=99-old;if(n>qty)n=qty;
        FIELD(uint16_t,tx.new_stock,0x1c+4*i)=(uint16_t)(old+n);qty-=n;
    }
    if(qty)for(unsigned i=0;i<tx.stock_slots;i++)if(!FIELD(uint16_t,tx.new_stock,0x1a+4*i)){
        FIELD(uint16_t,tx.new_stock,0x1a+4*i)=(uint16_t)id;
        FIELD(uint16_t,tx.new_stock,0x1c+4*i)=(uint16_t)qty;return 1;
    }
    return qty==0;
}
static int consume(unsigned id,unsigned qty)
{
    if(!qty)return 1;if(!id || id>0xbae)return 0;
    /* GU pouch has one active stack per ID; the ordinary item box may have
     * multiple stacks. Use the native debit order, pouch before item box. */
    unsigned matches=0;
    for(unsigned i=0;i<50;i++)if(FIELD(uint16_t,tx.new_pouch,0x1a+4*i)==id)matches++;
    if(matches>1)return 0;
    unsigned left=take(tx.new_pouch,50,id,qty);
    return take(tx.new_stock,tx.stock_slots,id,left)==0;
}
static const uint8_t *recipe(unsigned kind,unsigned family,unsigned level,unsigned *index)
{
    const struct wp_equipment_provider *p=tf_catalog_provider(WP_NS_TONFA_FINAL);
    for(unsigned i=0;i<p->count[kind];i++){
        const uint8_t *r=p->get[kind](0,i);
        if(FIELD(uint16_t,r,kind==WP_ROW_CREATE?6:4)==family &&
           FIELD(uint16_t,r,kind==WP_ROW_CREATE?4:6)==level+1){if(index)*index=i;return r;}
    }
    return 0;
}
static int current_process_quote(void *ctx,unsigned source_family,unsigned source_level,unsigned operation)
{
    /* Re-run the native availability/material/category reader, without its UI
     * update tail. Branch descriptors come from current immutable derives and
     * native target-price readers, not the controller's cached descriptors. */
    uint8_t *view=tx.quote_view;
    for(unsigned i=0;i<sizeof tx.quote_view;i++)view[i]=0;
    FIELD(uint16_t,view,0x5c)=25;FIELD(uint16_t,view,0x5e)=(uint16_t)source_family;
    FIELD(uint16_t,view,0x60)=(uint16_t)source_level;
    copy(view+0x20bc,(uint8_t *)ctx+0x20bc,6);
    view[0x2e20]=FIELD(uint8_t,ctx,0x2e20)&3u;
    const uint8_t *base=0,*level=0;
    if(!tf_catalog_rows(source_family,source_level,&base,&level))return 0;
    for(unsigned j=0;j<5;j++){
        unsigned child=base[33+j],threshold=base[28+j],index=0;
        if(!child || !threshold || source_level+1<threshold || !recipe(WP_ROW_PROCESS,child,0,&index))continue;
        const uint8_t *child_base=0,*child_level=0;
        if(!tf_catalog_rows(child,0,&child_base,&child_level))continue;
        typedef unsigned (*price_t)(const void *,unsigned,unsigned,unsigned);
        price_t price=(*(const price_t **)child_base)[0x158/4];
        unsigned at=0x2eb0+24*j;
        FIELD(uint16_t,view,at+4)=122;FIELD(uint16_t,view,at+6)=1;
        FIELD(uint16_t,view,at+12)=(uint16_t)child;
        FIELD(uint16_t,view,at+14)=(uint16_t)index;
        FIELD(unsigned,view,at+16)=price(child_base,0,0,0);
    }
    typedef void (*build_t)(void *,unsigned,unsigned);
    FN(build_t,0x6ffd40)(view,0,0);
    unsigned n=FIELD(uint16_t,view,0x64);if(n>8)return 0;
    for(unsigned i=0;i<n;i++){
        const uint8_t *q=view+0x28d4+48*i;
        if(FIELD(uint16_t,q,2)==tx.family && q[9]==tx.level && FIELD(uint16_t,q,12)==operation)
            return !FIELD(uint16_t,q,0) && equal(q+2,tx.canonical+2,46);
    }
    return 0;
}
static int category(void *ctx,const uint8_t *quote)
{
    unsigned cat=FIELD(uint16_t,quote,6),n=FIELD(uint32_t,ctx,0x84),points=0;
    if(!cat)return n==0;
    if(cat>0x151 || !n || n>32 || !quote[10])return 0;
    uint8_t *mgr=global(0x18583a8);if(!mgr)return 0;
    const uint16_t *members=FIELD(const uint16_t *,mgr,0x414+cat*8);
    unsigned members_n=FIELD(unsigned,mgr,0x418+cat*8);
    if(!members || !members_n || members_n>0xbae)return 0;
    for(unsigned i=0;i<n;i++){
        unsigned id=FIELD(uint16_t,ctx,0x2a54+4*i);
        int qty=FIELD(int16_t,ctx,0x2a56+4*i);
        unsigned found=0;
        for(unsigned j=0;j<members_n;j++)if(members[j]==id){found=1;break;}
        if(!found || qty<=0 || !consume(id,(unsigned)qty))return 0;
        typedef const uint8_t *(*item_t)(void *,unsigned);
        const uint8_t *meta=FN(item_t,0x194228)(mgr,id);
        if(!meta || !meta[0x24])return 0;
        points+=(unsigned)qty*meta[0x24];
    }
    return points>=quote[10] && points==FIELD(unsigned,ctx,0x8c);
}
static void restore(void)
{
    copy(tx.entry,tx.row,44);copy((uint8_t *)tx.owner+0x3e04c,tx.sets,SET_BYTES);
    copy(tx.stock,tx.old_stock,0x1a+4*tx.stock_slots);copy(tx.pouch,tx.old_pouch,0x1a+4*50);
    copy((uint8_t *)tx.seen+0x9c,tx.old_seen,SEEN_BYTES);
    FIELD(unsigned,tx.save,0x24)=tx.money;
    FIELD(uint16_t,tx.ctx,0x66)=(uint16_t)tx.old_result;
    FIELD(unsigned,tx.ctx,0x8c)=tx.old_points;
    FIELD(uint16_t,tx.ctx,0x2e6a)=(uint16_t)tx.old_state;
    FIELD(unsigned,tx.ctx,0x2e6c)=tx.old_color;
    tx.token=0;
}
static int snapshot(void *ctx,unsigned slot)
{
    tx.ctx=ctx;tx.owner=global(0x1856fe8);tx.save=global(0x1897f78);
    tx.stock=global(0x1858438);tx.pouch=global(0x18584b8);tx.seen=global(0x18583a8);
    if(!tx.owner || !tx.save || !tx.stock || !tx.pouch || !tx.seen)return 0;
    typedef unsigned (*pages_t)(void *);
    unsigned pages=FN(pages_t,0x525878)(tx.save),flags=FIELD(unsigned,tx.save,0x958);
    if(pages>3)return 0;
    tx.stock_slots=1000+pages*300+(((flags>>21)&1)+((flags>>22)&1))*200;
    typedef void *(*entry_t)(void *,unsigned,unsigned);
    tx.entry=FN(entry_t,0x143894)(tx.owner,0,slot);if(!tx.entry)return 0;
    tx.slot=slot;tx.money=FIELD(unsigned,tx.save,0x24);
    copy(tx.row,tx.entry,44);copy(tx.sets,(uint8_t *)tx.owner+0x3e04c,SET_BYTES);
    copy(tx.old_stock,tx.stock,0x1a+4*tx.stock_slots);copy(tx.new_stock,tx.old_stock,0x1a+4*tx.stock_slots);
    copy(tx.old_pouch,tx.pouch,0x1a+4*50);copy(tx.new_pouch,tx.old_pouch,0x1a+4*50);
    copy(tx.old_seen,(uint8_t *)tx.seen+0x9c,SEEN_BYTES);
    tx.old_result=FIELD(uint16_t,ctx,0x66);tx.old_points=FIELD(unsigned,ctx,0x8c);
    tx.old_state=FIELD(uint16_t,ctx,0x2e6a);tx.old_color=FIELD(unsigned,ctx,0x2e6c);
    return 1;
}
static int admit(void *ctx,unsigned kind)
{
    unsigned selected=FIELD(uint8_t,ctx,0x44);
    unsigned quoted=FIELD(uint16_t,ctx,0x64);
    if(!quoted || quoted>8 || selected>=quoted || selected!=FIELD(uint8_t,ctx,0x1f71))return 0;
    const uint8_t *cache=(const uint8_t *)ctx+0x28d4+48*selected;
    if(FIELD(uint16_t,cache,0))return 0;
    tx.family=FIELD(uint16_t,cache,2);tx.level=cache[9];
    if(!tf_g1_build_quote(kind,tx.family,tx.level,tx.canonical) ||
       !wp_equippable(wp_resolve(25,tx.family)))return 0;
    unsigned slot,source_level=0,source_family=0;
    if(kind==WP_ROW_CREATE){
        if((FIELD(unsigned,ctx,4)&255)!=3)return 0;
        typedef unsigned (*free_t)(void *,unsigned);
        void *owner=global(0x1856fe8);if(!owner)return 0;
        slot=FN(free_t,0x142938)(owner,0);if(slot==65535)return 0;
    }else{
        if((FIELD(unsigned,ctx,4)&255)!=7)return 0;
        unsigned a=FIELD(uint8_t,ctx,0x20bc),b=FIELD(uint8_t,ctx,0x20bd);
        unsigned c=FIELD(uint8_t,ctx,0x20be),d=FIELD(uint8_t,ctx,0x20bf);
        slot=(((a+b*c)&255u)+FIELD(uint16_t,ctx,0x20c0)*c*d)&65535u;
    }
    if(!snapshot(ctx,slot))return 0;
    if(kind==WP_ROW_PROCESS){
        if(!tf_g1_entry_ready(tx.entry))return 0;
        source_family=FIELD(uint16_t,tx.entry,6);source_level=(FIELD(uint16_t,tx.entry,4)>>5)&31;
        unsigned operation=FIELD(uint16_t,cache,12);
        /* Native702d9c..702de8 normalizes5e to the selected child before
         * calling this entry in branch mode. Identity comes from the bounded
         * actual box row; accept that caller form only for an approved branch. */
        unsigned quoted_source=FIELD(uint16_t,ctx,0x5e);
        if((quoted_source!=source_family && !(operation==2u &&
            FIELD(uint8_t,ctx,0x4a)!=1u && quoted_source==tx.family)) ||
           FIELD(uint16_t,ctx,0x60)!=source_level)return 0;
        if(!(FIELD(uint8_t,ctx,0x2e20)&operation))return 0;
        if(source_family==tx.family){if(operation!=1 || tx.level!=source_level+1)return 0;}
        else{
            if(operation!=2 || tx.level)return 0;
            const uint8_t *base=0,*level=0;if(!tf_catalog_rows(source_family,source_level,&base,&level))return 0;
            unsigned found=0;for(unsigned j=0;j<5;j++)if(base[33+j]==tx.family && base[28+j] && source_level+1>=base[28+j])found=1;
            if(!found)return 0;
        }
        FIELD(uint16_t,tx.canonical,12)=(uint16_t)operation;
    }
    if(!equal(cache+2,tx.canonical+2,46))return 0;
    tx.price=FIELD(unsigned,tx.canonical,16);if(tx.price>tx.money)return 0;
    if(kind==WP_ROW_PROCESS && !current_process_quote(ctx,source_family,source_level,FIELD(uint16_t,cache,12)))return 0;
    unsigned recipe_index=0;const uint8_t *row=recipe(kind,tx.family,tx.level,&recipe_index);if(!row)return 0;
    if(kind==WP_ROW_CREATE){
        typedef unsigned (*eligible_t)(void *,const void *,unsigned,unsigned,unsigned,unsigned);
        if(FN(eligible_t,0x6f9798)(ctx,row,recipe_index,0,0,tx.level))return 0;
    }
    if(kind==WP_ROW_PROCESS){
        uint8_t after[44];copy(after,tx.entry,44);
        FIELD(uint16_t,after,4)=(FIELD(uint16_t,after,4)&0xfc1f)|(uint16_t)(tx.level<<5);
        FIELD(uint16_t,after,6)=(uint16_t)tx.family;
        typedef unsigned (*slots_t)(const void *);
        if(FN(slots_t,0xdb5c4)(tx.entry)>FN(slots_t,0xdb5c4)(after)){
            unsigned n=FN(slots_t,0xdb568)(tx.entry);if(n>3)return 0;
            for(unsigned i=0;i<n;i++){
                unsigned id=FIELD(uint16_t,tx.entry,10+2*i);
                if(id>0xbae || !give(id,1))return 0;
            }
        }
    }
    for(unsigned i=0;i<4;i++)if(!consume(FIELD(uint16_t,cache,20+4*i),cache[22+4*i]))return 0;
    if(!category(ctx,cache))return 0;
    for(unsigned i=0;i<3;i++){
        unsigned id=FIELD(uint16_t,cache,36+4*i),n=FIELD(uint16_t,cache,38+4*i);
        if(id && n){unsigned cap=room(id);if(n>cap)n=cap;if(!give(id,n))return 0;}
    }
    return 1;
}
static int post(void)
{
    if(!tf_g1_entry_ready(tx.entry) || FIELD(uint16_t,tx.entry,6)!=tx.family ||
       ((FIELD(uint16_t,tx.entry,4)>>5)&31)!=tx.level ||
       FIELD(unsigned,tx.save,0x24)!=tx.money-tx.price)return 0;
    return equal((uint8_t *)tx.stock+0x1a,tx.new_stock+0x1a,4*tx.stock_slots) &&
           equal((uint8_t *)tx.pouch+0x1a,tx.new_pouch+0x1a,4*50);
}
#endif

int tf_g1_transact(uint32_t *r,unsigned kind)
{
#ifdef WP_TF_CATALOG
    void *ctx=(void *)r[0];if(tx.busy){r[0]=0;return 1;}
    tx.token=0;tx.busy=1;
    if(!admit(ctx,kind)){tx.busy=0;r[0]=0;return 1;}
    /* Noncatalog modes and unarmed test fixtures cannot commit. */
    if(!tf_g1_transaction_commit_ready()){tx.busy=0;r[0]=0;return 1;}
    unsigned result;
    if(kind==WP_ROW_CREATE){
        /* Mirror6fb248..6fb2b4's weapon-entry insertion for ALL recipe levels.
         * The native type25 generic1421b4 branch discards nonzero create Lv. */
        uint32_t entry[11];
        typedef void (*init_t)(void *);
        FN(init_t,0xdaba4)(entry);FN(init_t,0xdac14)(entry);
        FIELD(uint16_t,entry,4)=(FIELD(uint16_t,entry,4)&0xfc00u)|25u|(uint16_t)(tx.level<<5);
        FIELD(uint16_t,entry,6)=(uint16_t)tx.family;
        typedef unsigned (*insert_t)(void *,unsigned,const void *);
        unsigned inserted=FN(insert_t,0x143160)(tx.owner,0,entry);
        FN(init_t,0xdad24)(entry);
        FIELD(uint16_t,ctx,0x66)=(uint16_t)inserted;
        if(inserted!=tx.slot){restore();tx.busy=0;r[0]=0;return 1;}
        FN(init_t,0x6fbcfc)(ctx);
        if(FIELD(uint16_t,ctx,0x66)!=tx.slot || !post()){restore();tx.busy=0;r[0]=0;return 1;}
        copy(tx.token_row,tx.entry,44);tx.token=1;tx.busy=0;
        result=tf_g1_forge_ui(ctx);
    }else{
        result=tf_g1_upgrade_native(ctx);
        if(!post()){restore();tx.busy=0;r[0]=0;return 1;}
        tx.busy=0;
    }
    r[0]=result;return 1;
#else
    (void)kind;r[0]=0;return 1;
#endif
}
int tf_g1_consume_success_token(const void *ctx)
{
#ifdef WP_TF_CATALOG
    if(!tx.token || ctx!=tx.ctx)return 0;
    tx.token=0;
    return FIELD(uint16_t,ctx,0x66)==tx.slot && tf_g1_entry_ready(tx.entry) && equal(tx.entry,tx.token_row,44);
#else
    (void)ctx;return 0;
#endif
}
